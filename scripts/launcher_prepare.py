#!/usr/bin/env python3
"""Build Yoshi's Safari from the player's ROM without the setup window.

RecompLauncher runs this as the release's `prepare` step (see
recomplauncher.json), through launcher_prepare.cmd / launcher_prepare.sh,
which put the pack's own build tools on PATH first. It does what the setup
window's "Generate & rebuild" does: verify the ROM, generate the C, configure
and build into build/. It never asks anything, prints `progress <0..1> <text>`
lines as it goes and exits 0 when the game is ready.

Nothing here contains or downloads game data. The generated code is written
to src/gen/ and recomp/funcs.h on the player's machine, as in every setup.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TARGET = "YoshisSafariSNESRecomp"
STAMP = ROOT / "build" / "launcher-build.json"


def say(text=""):
    print(text, flush=True)


def progress(fraction, text):
    say(f"progress {max(0.0, min(1.0, fraction)):.3f} {text}")


def fail(lines, code=1):
    for line in lines:
        say(line)
    sys.exit(code)


def identity():
    """rom_identity.txt as a dict: the digests the build itself uses."""
    values = {}
    for raw in (ROOT / "rom_identity.txt").read_text(encoding="utf-8").splitlines():
        line = raw.split("#", 1)[0]
        if "=" in line:
            key, value = line.split("=", 1)
            values[key.strip()] = value.strip()
    return values


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def run(command, on_line, env=None):
    """Run a tool, hand each output line to on_line, return (exit code, tail)."""
    tail = []
    process = subprocess.Popen(
        command, cwd=ROOT, env=env, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, encoding="utf-8", errors="replace")
    for line in process.stdout:
        line = line.rstrip()
        if not line:
            continue
        if on_line(line):
            continue
        tail.append(line)
        del tail[:-12]
    return process.wait(), tail


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--game", required=True, help="the player's Yoshi's Safari (USA) ROM")
    args = parser.parse_args()

    ident = identity()
    version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    exe = ROOT / "build" / (TARGET + (".exe" if os.name == "nt" else ""))

    progress(0.01, "Checking your ROM")
    rom = Path(args.game)
    if not rom.is_file():
        fail([f"wrong-input game That file could not be opened: {rom.name}"], 2)
    rom_sha256 = sha256_of(rom)
    if rom_sha256 != ident["expected_sha256"].lower():
        size = rom.stat().st_size
        hint = ("It has a 512-byte copier header. Use a copy without one."
                if size == int(ident["rom_size"]) + 512
                else "Choose the unmodified USA release.")
        fail([f"wrong-input game This is not {ident['rom_file']} "
              f"(CRC32 {ident['expected_crc32']}). {hint}"], 2)

    stamp = {"version": version, "rom_sha256": rom_sha256}
    if exe.is_file() and STAMP.is_file():
        try:
            if json.loads(STAMP.read_text(encoding="utf-8")) == stamp:
                progress(1, "Already built")
                return 0
        except ValueError:
            pass
    # A build that is cut short must never look finished.
    STAMP.unlink(missing_ok=True)

    python = os.environ.get("RETCOMM_PYTHON") or sys.executable
    cmake = os.environ.get("CMAKE") or "cmake"

    def generate_line(line):
        if line.startswith("{"):
            try:
                event = json.loads(line)
            except ValueError:
                return False
            if event.get("event") == "phase":
                pct = float(event.get("pct") or 0.0)
                progress(0.03 + 0.27 * pct, "Generating the game code from your ROM")
            return True          # machine-readable; the plain line follows it
        return False

    progress(0.03, "Generating the game code from your ROM")
    code, tail = run([
        python, str(ROOT / "snesrecomp" / "snesrecomp_cli.py"), "generate",
        "--project-root", str(ROOT), "--rom", str(rom),
        "--cfg-dir", str(ROOT / "recomp"), "--out-dir", str(ROOT / "src" / "gen"),
        "--funcs-h", str(ROOT / "recomp" / "funcs.h"), "--cfg-roots",
        "--expected-crc32", ident["expected_crc32"],
        "--expected-sha256", ident["expected_sha256"], "--json-progress",
    ], generate_line)
    if code:
        fail(tail + [f"The recompiler stopped with code {code}."])

    build_dir = ROOT / "build"
    # Both files, not only the cache: a configure that was cancelled part-way
    # leaves CMakeCache.txt without build.ninja, and the build cannot start.
    if not ((build_dir / "CMakeCache.txt").is_file() and (build_dir / "build.ninja").is_file()):
        progress(0.31, "Preparing the build")
        code, tail = run([cmake, "-S", str(ROOT), "-B", str(build_dir), "-G", "Ninja",
                          "-DCMAKE_BUILD_TYPE=Release"], lambda line: False)
        if code:
            fail(tail + [f"Preparing the build stopped with code {code}.",
                         "If the folder's path is long, move the game nearer the drive root and set it up again."])

    step = re.compile(r"^\[(\d+)/(\d+)\]")

    def build_line(line):
        match = step.match(line)
        if match:
            done, total = int(match.group(1)), max(1, int(match.group(2)))
            progress(0.35 + 0.63 * done / total, f"Building the game ({done} of {total})")
            return True
        return False

    progress(0.35, "Building the game")
    code, tail = run([cmake, "--build", str(build_dir), "--parallel", "--target", TARGET],
                     build_line)
    if code or not exe.is_file():
        fail(tail + [f"The build stopped with code {code}.",
                     "If the folder's path is long, move the game nearer the drive root and set it up again."])

    STAMP.write_text(json.dumps(stamp, indent=2) + "\n", encoding="utf-8")
    progress(1, "Ready to play")
    return 0


if __name__ == "__main__":
    sys.exit(main())
