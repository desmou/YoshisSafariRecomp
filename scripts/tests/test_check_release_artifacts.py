"""Tests for scripts/check_release_artifacts.py.

Run: python3 -m unittest discover -s scripts/tests -v
"""

from __future__ import annotations

import contextlib
import copy
import hashlib
import io
import json
import sys
import tarfile
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import check_release_artifacts as cra  # noqa: E402

VERSION = "1.2.3"
PREFIX = "Yoshis-Safari-Recomp"
MANIFEST = {
    "start": {"program": ["scripts/launcher_play.cmd", "scripts/launcher_play.sh"]},
    "prepare": {"program": ["scripts/launcher_prepare.cmd", "scripts/launcher_prepare.sh"]},
}
WIN = f"{PREFIX}-v{VERSION}-Windows-x64.zip"
LIN = f"{PREFIX}-v{VERSION}-Linux-x64.tar.xz"


def make_zip(path: Path, top: str, files: dict[str, bytes]) -> None:
    with zipfile.ZipFile(path, "w") as z:
        for rel, data in files.items():
            z.writestr(f"{top}/{rel}", data)


def make_tar(path: Path, top: str, files: dict[str, tuple[bytes, int]]) -> None:
    with tarfile.open(path, "w:xz") as t:
        d = tarfile.TarInfo(top)
        d.type, d.mode = tarfile.DIRTYPE, 0o755
        t.addfile(d)
        for rel, (data, mode) in files.items():
            i = tarfile.TarInfo(f"{top}/{rel}")
            i.size, i.mode = len(data), mode
            t.addfile(i, io.BytesIO(data))


def win_files(manifest=MANIFEST, exe=True) -> dict[str, bytes]:
    f = {
        "recomplauncher.json": json.dumps(manifest).encode(),
        "scripts/launcher_play.cmd": b"@echo off\n",
        "scripts/launcher_prepare.cmd": b"@echo off\n",
    }
    if exe:
        f["YoshisSafariSNESRecomp.exe"] = b"MZ"
    return f


def lin_files(manifest=MANIFEST, exe_mode=0o755, script_mode=0o755, drop=()) -> dict[str, tuple[bytes, int]]:
    f = {
        "YoshisSafariSNESRecomp": (b"\x7fELF", exe_mode),
        "recomplauncher.json": (json.dumps(manifest).encode(), 0o644),
        "scripts/launcher_play.sh": (b"#!/bin/sh\n", script_mode),
        "scripts/launcher_prepare.sh": (b"#!/bin/sh\n", script_mode),
    }
    for d in drop:
        f.pop(d)
    return f


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dist = Path(self.tmp.name) / "dist"
        self.dist.mkdir()
        self.cfg = cra.load_config(cra.DEFAULT_SELECTORS)
        self.sel = Path(self.tmp.name) / "selectors.json"
        self.write_cfg()

    def tearDown(self):
        self.tmp.cleanup()

    def write_cfg(self):
        self.sel.write_text(json.dumps(self.cfg), encoding="utf-8")

    def good_windows(self, **kw):
        make_zip(self.dist / WIN, f"{PREFIX}-{VERSION}-windows-x64", win_files(**kw))

    def good_linux(self, name=LIN, **kw):
        make_tar(self.dist / name, f"{PREFIX}-{VERSION}-linux-x64", lin_files(**kw))

    def check(self, *extra, live=None):
        argv = ["--dist", str(self.dist), "--version", VERSION, "--selectors", str(self.sel), *extra]
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code, rep = cra.run(argv, live_reader=(lambda cfg: live) if live is not None else cra.read_live)
        return code, rep, out.getvalue()

    def assertFailsWith(self, needle, *extra):
        code, rep, out = self.check(*extra)
        self.assertEqual(code, 1, out)
        self.assertTrue(any(needle in e for e in rep.errors), f"{needle!r} not in {rep.errors}")
        return rep


class GoodRelease(Base):
    def test_windows_zip_and_linux_tarball_pass(self):
        self.good_windows()
        self.good_linux()
        code, rep, out = self.check()
        self.assertEqual(code, 0, out)
        self.assertIn("LOCAL CHECK OK", out)
        self.assertEqual({r[5] for r in rep.rows}, {"ok"})

    def test_checksums_pass_when_they_agree(self):
        self.good_windows()
        self.good_linux()
        sums = self.dist / "SHA256SUMS"
        sums.write_text("".join(f"{hashlib.sha256((self.dist / n).read_bytes()).hexdigest()}  {n}\n" for n in (LIN, WIN)))
        code, _, out = self.check("--checksums", str(sums))
        self.assertEqual(code, 0, out)


class StaleSelector(Base):
    """The failure this guards against: CI ships Linux as .tar.xz while the
    launcher's catalog still looks for *-Linux-x64.zip."""

    def test_stale_linux_zip_selector_fails_but_windows_zip_passes(self):
        self.good_windows()
        self.good_linux()
        self.cfg["launchers"]["recomplauncher"]["selectors"]["linux-x64"] = f"{PREFIX}-*-Linux-x64.zip"
        self.write_cfg()
        code, rep, out = self.check()
        self.assertEqual(code, 1, out)
        rows = {(r[1], r[2]): r[5] for r in rep.rows}
        self.assertEqual(rows[("recomplauncher", "linux-x64")], "FAIL")
        self.assertEqual(rows[("recomplauncher", "windows-x64")], "ok")
        self.assertTrue(any("linux-x64" in e and "matches no file" in e for e in rep.errors), rep.errors)
        self.assertFalse(any("windows-x64" in e for e in rep.errors), rep.errors)

    def test_selector_matching_both_systems_is_ambiguous_or_wrong(self):
        self.good_windows()
        self.good_linux()
        self.cfg["launchers"]["recomplauncher"]["selectors"]["linux-x64"] = f"{PREFIX}-*"
        self.write_cfg()
        rep = self.assertFailsWith("linux-x64")
        self.assertFalse(any("windows-x64" in e for e in rep.errors), rep.errors)

    def test_quiver_filter_that_keeps_no_linux_file_fails(self):
        self.good_windows()
        self.good_linux()
        self.cfg["launchers"]["quiver"]["selectors"]["linux-x64"] = ".zip"
        self.write_cfg()
        self.assertFailsWith("Wine")


class Coverage(Base):
    def test_missing_linux_download(self):
        self.good_windows()
        self.assertFailsWith("linux-x64: no download")

    def test_two_linux_downloads(self):
        self.good_windows()
        self.good_linux()
        self.good_linux(name=f"{PREFIX}-v{VERSION}-Linux-x64.zip")
        self.assertFailsWith("2 downloads")

    def test_linux_zip_is_the_wrong_format(self):
        self.good_windows()
        make_zip(self.dist / f"{PREFIX}-v{VERSION}-Linux-x64.zip", "top", {"YoshisSafariSNESRecomp": b""})
        self.assertFailsWith("linux downloads are .tar.xz, not .zip")

    def test_windows_tarball_is_the_wrong_format(self):
        self.good_linux()
        make_tar(self.dist / f"{PREFIX}-v{VERSION}-Windows-x64.tar.xz", "top", {})
        self.assertFailsWith("windows downloads are .zip, not .tar.xz")

    def test_name_outside_the_scheme(self):
        self.good_windows()
        self.good_linux()
        (self.dist / f"{PREFIX}-{VERSION}-linux-x64.zip").write_bytes(b"")
        self.assertFailsWith("does not follow the naming scheme")

    def test_wrong_version(self):
        self.good_windows()
        self.good_linux(name=f"{PREFIX}-v9.9.9-Linux-x64.tar.xz")
        self.assertFailsWith("version 9.9.9")

    def test_planned_platform_is_not_shipped(self):
        self.good_windows()
        self.good_linux()
        make_zip(self.dist / f"{PREFIX}-v{VERSION}-macOS-arm64.zip", "top", {})
        self.assertFailsWith("planned, not shipped")


class Contents(Base):
    def test_corrupt_tarball(self):
        self.good_windows()
        (self.dist / LIN).write_bytes(b"not an xz stream")
        self.assertFailsWith("not a valid .tar.xz archive")

    def test_missing_executable(self):
        self.good_windows(exe=False)
        self.good_linux()
        self.assertFailsWith("no executable")

    def test_linux_executable_without_exec_bit(self):
        self.good_windows()
        self.good_linux(exe_mode=0o644)
        self.assertFailsWith("YoshisSafariSNESRecomp is not executable")

    def test_linux_launcher_script_without_exec_bit(self):
        self.good_windows()
        self.good_linux(script_mode=0o644)
        self.assertFailsWith("launcher_play.sh is not executable")

    def test_launcher_program_missing_after_extraction(self):
        self.good_windows()
        self.good_linux(drop=("scripts/launcher_prepare.sh",))
        self.assertFailsWith("prepare.program scripts/launcher_prepare.sh is not in the archive")

    def test_missing_manifest(self):
        self.good_windows()
        make_tar(self.dist / LIN, "top", {"YoshisSafariSNESRecomp": (b"", 0o755)})
        self.assertFailsWith("no readable top/recomplauncher.json")


class Checksums(Base):
    def setUp(self):
        super().setUp()
        self.good_windows()
        self.good_linux()
        self.sums = self.dist / "SHA256SUMS"

    def test_mismatch(self):
        self.sums.write_text(f"{'0' * 64}  {LIN}\n{hashlib.sha256((self.dist / WIN).read_bytes()).hexdigest()}  {WIN}\n")
        self.assertFailsWith(f"{LIN} hashes to", "--checksums", str(self.sums))

    def test_unlisted_download(self):
        self.sums.write_text(f"{hashlib.sha256((self.dist / WIN).read_bytes()).hexdigest()}  {WIN}\n")
        self.assertFailsWith(f"does not list {LIN}", "--checksums", str(self.sums))


class Live(Base):
    def live(self, linux_sel):
        return {
            "recomplauncher": {"selectors": {"windows-x64": f"{PREFIX}-*-Windows-x64.zip", "linux-x64": linux_sel},
                               "approved_tag": "v1.2.2"},
            "quiver": {"selectors": {"windows-x64": "", "linux-x64": ""}, "approved_tag": "v1.2.2"},
        }

    def test_live_mismatch_is_reported_apart_from_a_passing_local_check(self):
        self.good_windows()
        self.good_linux()
        code, rep, out = self.check("--live", live=self.live(f"{PREFIX}-*-Linux-x64.zip"))
        self.assertEqual(code, 3, out)
        self.assertEqual(rep.errors, [])
        self.assertIn("LOCAL CHECK OK", out)
        self.assertIn("LIVE CATALOG MISMATCH", out)
        self.assertTrue(any("linux-x64" in e and "matches no file" in e for e in rep.live_errors), rep.live_errors)

    def test_live_agreement(self):
        self.good_windows()
        self.good_linux()
        code, _, out = self.check("--live", live=self.live(f"{PREFIX}-*-Linux-x64.tar.xz"))
        self.assertEqual(code, 0, out)


class Matching(unittest.TestCase):
    def test_wild_follows_recomplauncher(self):
        self.assertTrue(cra.wild("Yoshis-Safari-Recomp-*-Linux-x64.tar.xz", LIN))
        self.assertFalse(cra.wild("Yoshis-Safari-Recomp-*-Linux-x64.zip", LIN))
        self.assertTrue(cra.wild("yoshis-safari-recomp-*-windows-x64.ZIP", WIN))

    def test_separators_count_alike(self):
        self.assertEqual(cra.recomplauncher_named("Yoshis.Safari.Recomp-*-Linux-x64.tar.xz", [LIN, WIN]), [LIN])


if __name__ == "__main__":
    unittest.main()
