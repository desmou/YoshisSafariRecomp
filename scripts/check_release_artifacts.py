#!/usr/bin/env python3
"""Check a release's downloads before they are published.

It reads what is actually in the dist folder, not a list of names it expects,
and fails on:

  * a file with the project prefix whose name does not follow the naming scheme
    (release/launcher_selectors.json: naming.pattern), or has the wrong version;
  * the wrong archive format for its system (Windows .zip, Linux .tar.xz);
  * a supported platform with no download, or with more than one;
  * a download for a platform the release lane does not ship;
  * an archive that will not open, or that has no single top-level folder,
    no executable, no readable recomplauncher.json, or that lacks a program
    recomplauncher.json starts (start/prepare) on that system;
  * on Linux, an executable or launcher script without its executable bit;
  * a launcher selector that picks nothing, the wrong file, or more than one
    file (RecompLauncher's catalog glob, Quiver's release file filter);
  * a SHA256SUMS that is missing a download, lists one that is not there, or
    disagrees with a file's hash.

The selectors are copies of the live catalogs' values. --live re-reads the
catalogs and reports any difference separately: a live mismatch is something
to fix in the catalog, not in this release, so it has its own exit code.

Usage:
  scripts/check_release_artifacts.py --dist dist --version 1.0.1 [--lane stable]
      [--platform linux-x64 ...] [--checksums dist/SHA256SUMS]
      [--skip-archive-checks] [--live] [--live-only]

Exit codes: 0 ok, 1 local check failed, 2 bad arguments, 3 live catalog
mismatch (only the live check failed).
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import posixpath
import re
import stat
import sys
import tarfile
import urllib.request
import zipfile
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_SELECTORS = ROOT / "release" / "launcher_selectors.json"
EXE_NAME = "YoshisSafariSNESRecomp"
OS_WORD = {"Windows": "windows", "Linux": "linux", "macOS": "macos"}


# ── RecompLauncher's matching, as src-tauri/src/assets.rs has it ────────────
def wild(pattern: str, name: str) -> bool:
    """`*` any run of characters, `?` one, letter case ignored (assets.rs wild)."""
    p, n = pattern.lower(), name.lower()
    pi = ni = 0
    star, mark = -1, 0
    while ni < len(n):
        if pi < len(p) and (p[pi] == "?" or p[pi] == n[ni]):
            pi += 1
            ni += 1
        elif pi < len(p) and p[pi] == "*":
            star, mark = pi, ni
            pi += 1
        elif star >= 0:
            pi = star + 1
            mark += 1
            ni = mark
        else:
            return False
    while pi < len(p) and p[pi] == "*":
        pi += 1
    return pi == len(p)


def _seps(s: str) -> str:
    return "".join("-" if c in "._ " else c for c in s)


def recomplauncher_named(pattern: str, names: list[str]) -> list[str]:
    """The files a catalog pattern names (assets.rs matching): exact, else with
    dots, dashes, underscores and spaces counted alike."""
    exact = [n for n in names if wild(pattern, n)]
    if exact:
        return exact
    return [n for n in names if wild(_seps(pattern), _seps(n))]


def recomplauncher_usable(os_name: str, name: str) -> bool:
    n = name.lower()
    kinds = {
        "windows": (".zip", ".7z", ".rar", ".exe", ".msi"),
        "linux": (".appimage", ".tar.gz", ".tgz", ".tar.xz", ".txz", ".tar.zst", ".tzst", ".zip", ".7z", ".rar"),
        "macos": (".zip", ".dmg", ".rar", ".7z"),
    }
    return n.endswith(kinds.get(os_name, ()))


def quiver_named(filt: str, names: list[str]) -> list[str]:
    """Quiver's release file filter: a case-insensitive substring; empty keeps all."""
    f = filt.strip().lower()
    return [n for n in names if not f or f in n.lower()]


# ── results ─────────────────────────────────────────────────────────────────
@dataclass
class Report:
    errors: list[str] = field(default_factory=list)
    rows: list[tuple[str, ...]] = field(default_factory=list)
    live_errors: list[str] = field(default_factory=list)
    live_rows: list[tuple[str, ...]] = field(default_factory=list)

    def error(self, msg: str) -> None:
        self.errors.append(msg)


@dataclass
class Artifact:
    path: Path
    version: str
    os: str
    arch: str
    ext: str

    @property
    def platform(self) -> str:
        return f"{self.os}-{self.arch}"


def load_config(path: Path) -> dict:
    with open(path, encoding="utf-8") as f:
        return json.load(f)


# ── naming and coverage ─────────────────────────────────────────────────────
def classify(dist: Path, cfg: dict, version: str, rep: Report) -> list[Artifact]:
    naming = cfg["naming"]
    rx = re.compile(naming["pattern"])
    prefix = naming["prefix"]
    found: list[Artifact] = []
    if not dist.is_dir():
        rep.error(f"{dist}: no such folder")
        return found
    for p in sorted(dist.iterdir()):
        if not p.is_file() or not p.name.startswith(prefix):
            continue
        m = rx.match(p.name)
        if not m:
            rep.error(f"{p.name}: does not follow the naming scheme {naming['pattern']}")
            continue
        a = Artifact(p, m["version"], OS_WORD[m["os"]], m["arch"], m["ext"])
        if a.version != version:
            rep.error(f"{p.name}: version {a.version}, but this release is {version}")
        want_ext = naming["extension"][a.os]
        if a.ext != want_ext:
            rep.error(f"{p.name}: {a.os} downloads are .{want_ext}, not .{a.ext}")
        found.append(a)
    return found


def check_coverage(found: list[Artifact], platforms: list[str], planned: list[str], rep: Report) -> dict[str, Artifact]:
    by: dict[str, list[Artifact]] = {}
    for a in found:
        by.setdefault(a.platform, []).append(a)
    chosen: dict[str, Artifact] = {}
    for plat in platforms:
        got = by.get(plat, [])
        if not got:
            rep.error(f"{plat}: no download for this platform")
        elif len(got) > 1:
            rep.error(f"{plat}: {len(got)} downloads, want exactly one: " + ", ".join(a.path.name for a in got))
        else:
            chosen[plat] = got[0]
    for plat, got in by.items():
        if plat not in platforms:
            why = "planned, not shipped in this lane" if plat in planned else "not a platform this lane ships"
            rep.error(f"{plat}: unexpected download ({why}): " + ", ".join(a.path.name for a in got))
    return chosen


# ── archive contents ────────────────────────────────────────────────────────
@dataclass
class Member:
    name: str
    is_dir: bool
    mode: int | None  # None when the archive keeps no Unix mode


def list_archive(a: Artifact) -> tuple[list[Member], dict | None]:
    """Members, and the parsed recomplauncher.json from the top folder (None if absent)."""
    members: list[Member] = []
    manifest_bytes = None
    if a.ext == "zip":
        with zipfile.ZipFile(a.path) as z:
            bad = z.testzip()
            if bad is not None:
                raise ValueError(f"CRC error in {bad}")
            for i in z.infolist():
                mode = (i.external_attr >> 16) & 0o177777 if i.create_system == 3 else None
                members.append(Member(i.filename.rstrip("/"), i.is_dir(), mode or None))
                parts = i.filename.split("/")
                if len(parts) == 2 and parts[1] == "recomplauncher.json":
                    manifest_bytes = z.read(i)
    else:
        with tarfile.open(a.path, "r:xz") as t:
            for i in t:
                name = i.name[2:] if i.name.startswith("./") else i.name
                members.append(Member(name.rstrip("/"), i.isdir(), i.mode))
                parts = name.split("/")
                if len(parts) == 2 and parts[1] == "recomplauncher.json" and i.isfile():
                    f = t.extractfile(i)
                    manifest_bytes = f.read() if f else None
    manifest = json.loads(manifest_bytes.decode("utf-8")) if manifest_bytes is not None else None
    return members, manifest


def program_for(programs: list[str], os_name: str) -> str | None:
    """The program a launcher starts on this system (schema: the first made for
    it: .exe/.cmd/.bat on Windows, any other on Linux and Mac)."""
    win = (".exe", ".cmd", ".bat")
    for p in programs:
        if (os_name == "windows") == p.lower().endswith(win):
            return p
    return None


def check_archive(a: Artifact, rep: Report) -> None:
    try:
        members, manifest = list_archive(a)
    except Exception as e:  # noqa: BLE001 -- any failure to read is the finding
        rep.error(f"{a.path.name}: not a valid .{a.ext} archive ({e})")
        return
    tops = {m.name.split("/")[0] for m in members if m.name}
    if len(tops) != 1:
        rep.error(f"{a.path.name}: want one top-level folder, found {len(tops)}: {sorted(tops)[:5]}")
        return
    top = tops.pop()
    index = {m.name: m for m in members}

    def member(rel: str) -> Member | None:
        return index.get(posixpath.join(top, rel))

    exe_rel = EXE_NAME + (".exe" if a.os == "windows" else "")
    exe = member(exe_rel)
    if exe is None or exe.is_dir:
        rep.error(f"{a.path.name}: no executable {top}/{exe_rel}")
    must_exec = [exe_rel] if exe is not None else []

    if manifest is None:
        rep.error(f"{a.path.name}: no readable {top}/recomplauncher.json")
    else:
        for step in ("start", "prepare"):
            programs = (manifest.get(step) or {}).get("program") or []
            if isinstance(programs, str):
                programs = [programs]
            prog = program_for(programs, a.os)
            if prog is None:
                rep.error(f"{a.path.name}: recomplauncher.json {step}.program has nothing for {a.os}")
                continue
            m = member(prog)
            if m is None or m.is_dir:
                rep.error(f"{a.path.name}: recomplauncher.json {step}.program {prog} is not in the archive")
            else:
                must_exec.append(prog)
        # {install}/build/... paths (saves, folders, done) are made by the setup
        # step on the player's machine, so they cannot be in the download.

    if a.os == "linux":
        for rel in must_exec:
            m = member(rel)
            if m is None:
                continue
            if m.mode is None or not (m.mode & stat.S_IXUSR):
                rep.error(f"{a.path.name}: {top}/{rel} is not executable (mode {oct(m.mode) if m.mode is not None else 'none'})")


# ── launcher selectors ──────────────────────────────────────────────────────
def check_selectors(launchers: dict, chosen: dict[str, Artifact], all_names: list[str], rep: Report,
                    rows: list[tuple[str, ...]], errors: list[str], label: str) -> None:
    for lname, l in launchers.items():
        for plat, sel in l.get("selectors", {}).items():
            os_name = plat.split("-")[0]
            want = chosen.get(plat)
            if want is None:
                continue  # coverage already reported it
            if l["match"] == "glob":
                named = recomplauncher_named(sel, all_names)
                hits = [n for n in named if recomplauncher_usable(os_name, n)]
                if not named:
                    why = "matches no file: the launcher treats the release as having no build for this system"
                elif not hits:
                    why = f"matches only files {os_name} cannot use: {named}"
                elif len(hits) > 1:
                    why = f"is ambiguous, matches {hits}"
                elif hits[0] != want.path.name:
                    why = f"picks {hits[0]}, not {want.path.name}"
                else:
                    why = ""
            else:
                # Quiver's site labels each file's system; its filter then narrows by substring.
                same_os = [n for n in all_names if _quiver_os(n) == os_name]
                hits = quiver_named(sel, same_os)
                if not hits:
                    why = f"filter {sel!r} keeps no {os_name} file" + (
                        "; Quiver on Linux then falls back to the Windows build under Wine" if os_name == "linux" else "")
                elif len(hits) > 1:
                    why = f"filter {sel!r} keeps {len(hits)} {os_name} files: {hits}"
                elif hits[0] != want.path.name:
                    why = f"keeps {hits[0]}, not {want.path.name}"
                else:
                    why = ""
            rows.append((label, lname, plat, sel if sel else "(none)", want.path.name, "ok" if not why else "FAIL"))
            if why:
                errors.append(f"{label} {lname} {plat}: selector {sel!r} {why}")


def _quiver_os(name: str) -> str | None:
    # Quiver's site labels files by the system named in them. Mirror that for
    # the scheme's words only; it is not the site's full rule.
    for word, os_name in OS_WORD.items():
        if re.search(rf"(^|[^A-Za-z]){word}([^A-Za-z]|$)", name, re.I):
            return os_name
    return None


# ── checksums ───────────────────────────────────────────────────────────────
def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def check_checksums(sums: Path, found: list[Artifact], rep: Report) -> None:
    if not sums.is_file():
        rep.error(f"{sums}: missing")
        return
    listed: dict[str, str] = {}
    for line in sums.read_text(encoding="utf-8").splitlines():
        if not line.strip():
            continue
        m = re.match(r"^([0-9a-fA-F]{64}) [ *](.+)$", line.strip())
        if not m:
            rep.error(f"{sums.name}: unreadable line {line!r}")
            continue
        listed[m[2]] = m[1].lower()
    names = {a.path.name: a for a in found}
    for n in sorted(set(names) - set(listed)):
        rep.error(f"{sums.name}: does not list {n}")
    for n in sorted(set(listed) - set(names)):
        rep.error(f"{sums.name}: lists {n}, which is not in the release")
    for n in sorted(set(listed) & set(names)):
        got = sha256(names[n].path)
        if got != listed[n]:
            rep.error(f"{sums.name}: {n} hashes to {got}, listed {listed[n]}")


# ── live catalogs ───────────────────────────────────────────────────────────
def _get_json(url: str):
    req = urllib.request.Request(url, headers={"User-Agent": "release-artifact-check"})
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)


def read_live(cfg: dict) -> dict:
    """The launchers' selectors as their live catalogs have them, plus what each
    catalog says its approved release and files are."""
    live: dict = {}
    rl = cfg["launchers"]["recomplauncher"]
    cat = _get_json(rl["catalog"])
    entry = next((a for a in cat.get("apps", []) if a.get("id") == rl["entry"]), None)
    if entry is None:
        live["recomplauncher"] = {"error": f"no entry {rl['entry']} in {rl['catalog']}"}
    else:
        assets = entry.get("assets") or {}
        live["recomplauncher"] = {
            "selectors": {p: assets.get(p.split("-")[0], "") for p in rl["selectors"]},
            "approved_tag": entry.get("tag"),
            "linux_tag": entry.get("linux_tag"),
            "files": {k: v.get("name") for k, v in (entry.get("files") or {}).items()},
        }
    q = cfg["launchers"]["quiver"]
    d = _get_json(q["catalog"])
    e = d.get("entry", {})
    filt = (e.get("launcher") or {}).get("releaseAssetFilter") or ""
    ver = e.get("verified") or {}
    live["quiver"] = {
        "selectors": {p: filt for p in q["selectors"]},
        "approved_tag": ver.get("version"),
        "approved_prerelease": ver.get("prerelease"),
        "prerelease_tag": (e.get("verifiedPrerelease") or {}).get("version"),
        "upstream_tag": e.get("lastReleaseVersion"),
    }
    return live


def check_live(cfg: dict, live: dict, chosen: dict[str, Artifact], all_names: list[str], rep: Report) -> None:
    for lname, info in live.items():
        if "error" in info:
            rep.live_errors.append(f"live {lname}: {info['error']}")
            continue
        repo_sel = cfg["launchers"][lname]["selectors"]
        for plat, sel in info["selectors"].items():
            if sel != repo_sel.get(plat):
                rep.live_errors.append(
                    f"live {lname} {plat}: catalog has {sel!r}, release/launcher_selectors.json has {repo_sel.get(plat)!r}")
        tags = {k: v for k, v in info.items() if k != "selectors"}
        rep.live_rows.append(("live", lname, "release", json.dumps(tags, sort_keys=True), "", "info"))
    if chosen:
        launchers = {k: {**cfg["launchers"][k], "selectors": v["selectors"]} for k, v in live.items() if "error" not in v}
        check_selectors(launchers, chosen, all_names, rep, rep.live_rows, rep.live_errors, "live")


# ── main ────────────────────────────────────────────────────────────────────
def run(argv: list[str] | None = None, live_reader=read_live) -> tuple[int, Report]:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--dist", type=Path, default=ROOT / "dist")
    ap.add_argument("--version", required=True)
    ap.add_argument("--lane", default="stable")
    ap.add_argument("--platform", action="append", help="platforms to require (default: the lane's)")
    ap.add_argument("--selectors", type=Path, default=DEFAULT_SELECTORS)
    ap.add_argument("--checksums", type=Path, help="SHA256SUMS to verify against the downloads")
    ap.add_argument("--skip-archive-checks", action="store_true", help="names, coverage, selectors and checksums only")
    ap.add_argument("--live", action="store_true", help="also compare the live catalogs (reported separately)")
    ap.add_argument("--live-only", action="store_true", help="only the live catalog comparison")
    args = ap.parse_args(argv)

    rep = Report()
    cfg = load_config(args.selectors)
    lane = cfg["lanes"].get(args.lane)
    if lane is None:
        print(f"unknown lane {args.lane!r}; known: {sorted(cfg['lanes'])}", file=sys.stderr)
        return 2, rep
    platforms = args.platform or lane["platforms"]
    version = args.version.lstrip("v")

    found = classify(args.dist, cfg, version, rep)
    chosen = check_coverage(found, platforms, lane.get("planned", []), rep)
    names = [a.path.name for a in found]

    if not args.live_only:
        if not args.skip_archive_checks:
            for a in chosen.values():
                check_archive(a, rep)
        check_selectors(cfg["launchers"], chosen, names, rep, rep.rows, rep.errors, "repo")
        if args.checksums:
            check_checksums(args.checksums, found, rep)

    if args.live or args.live_only:
        try:
            live = live_reader(cfg)
        except Exception as e:  # noqa: BLE001
            rep.live_errors.append(f"live catalogs could not be read: {e}")
        else:
            check_live(cfg, live, chosen, names, rep)

    for a in found:
        size = a.path.stat().st_size
        print(f"download  {a.platform:<12} {a.path.name}  ({size:,} bytes)")
    for r in rep.rows + rep.live_rows:
        print("selector  " + "  ".join(r))
    if not args.live_only:
        if rep.errors:
            for e in rep.errors:
                print(f"::error::{e}")
            print(f"LOCAL CHECK FAILED: {len(rep.errors)} problem(s)")
        else:
            print(f"LOCAL CHECK OK: {len(chosen)} download(s) for lane {args.lane}: {', '.join(sorted(chosen))}")
    if args.live or args.live_only:
        if rep.live_errors:
            for e in rep.live_errors:
                print(f"::warning::{e}")
            print(f"LIVE CATALOG MISMATCH: {len(rep.live_errors)} problem(s), separate from the local result")
        else:
            print("LIVE CATALOGS AGREE with release/launcher_selectors.json")

    if rep.errors and not args.live_only:
        return 1, rep
    if rep.live_errors:
        return 3, rep
    return 0, rep


if __name__ == "__main__":
    sys.exit(run()[0])
