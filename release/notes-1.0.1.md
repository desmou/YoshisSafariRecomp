# Yoshi's Safari Recomp v1.0.1: Linux checked

The game is the same as in 1.0.0. This release records what the Linux download needs and confirms that it plays.

> You need your own Yoshi's Safari (USA) ROM: `Yoshi's Safari (USA).sfc`, CRC32 `59490ce8`. These downloads contain no game data. Setup checks your ROM, generates the native code on your computer and builds it, which takes a few minutes the first time.

## Downloads

| Platform | File |
| --- | --- |
| Windows x64 | `Yoshis-Safari-Recomp-v1.0.1-Windows-x64.zip` |
| Linux x64 | `Yoshis-Safari-Recomp-v1.0.1-Linux-x64.tar.xz` |

Checksums are in `SHA256SUMS`. Extract, run `YoshisSafariSNESRecomp` and follow the first-run steps, or add the folder to RecompLauncher.

## Changes

- **Linux is checked.** The Linux download was set up from a ROM on Ubuntu 24.04 and run from the title screen into the first level. Every frame matched the Windows download exactly.
- **Linux requirement.** The Linux download needs glibc 2.35 or later: Ubuntu 22.04, Debian 12, Fedora 36 or newer. The RecompLauncher profile now declares this, so the launcher can tell you if your system is older.

Updating from 1.0.0 is optional. To keep your settings and save states, copy `build/config.ini`, `build/keybinds.ini` and the `build/saves` folder into the new folder after setup.

## Known limitations

- Only the first level has been played from start to finish in testing. Later levels, bosses and the ending have not been checked.
- Two-player mode has not been tested.
- The life, power and score display stays in the middle of the screen in widescreen.
- On Linux, only the opening and the start of the first level have been checked, without a graphics card driver (software rendering).

Please report problems on the issue tracker with your system, the level, the aspect ratio and a screenshot.

## Credits

SNESRecomp and recomp-ui by Matthew Stanley and RetroPortingToolKit. Yoshi's Safari is a trademark and copyright of Nintendo; this project is not affiliated with or endorsed by Nintendo. Free to download and play, under the PolyForm Noncommercial License 1.0.0.
