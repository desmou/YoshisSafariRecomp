# Yoshi's Safari Recomp v1.0.0 — play with the mouse, optional widescreen

The first release of Yoshi's Safari for PC. The original only plays with the Super Scope light gun; here the mouse is the gun.

> You need your own Yoshi's Safari (USA) ROM: `Yoshi's Safari (USA).sfc`, CRC32 `59490ce8`. These downloads contain no game data. Setup checks your ROM, generates the native code on your computer and builds it, which takes a few minutes the first time.

## Downloads

| Platform | File |
| --- | --- |
| Windows x64 | `Yoshis-Safari-Recomp-v1.0.0-Windows-x64.zip` |
| Linux x64 | `Yoshis-Safari-Recomp-v1.0.0-Linux-x64.tar.xz` |

macOS downloads will follow once they have been tested on a Mac. Checksums are in `SHA256SUMS`. Extract, run `YoshisSafariSNESRecomp` and follow the first-run steps, or add the folder to RecompLauncher.

## The mouse as the Super Scope

- Aim with the pointer, which is shown as a crosshair. Left button fires, right button is Cursor (jump) and middle button pauses.
- A controller or the keyboard works too: the d-pad or arrow keys move the aim.
- The gun's Turbo switch starts on, as the game asks. Hold Fire to keep shooting.
- The aim-adjustment screen after the story is skipped, because the pointer is already exact.

## Widescreen (experimental)

Widescreen is off by default. Enable **Widescreen** on the launcher's **Mods** page, then choose an aspect ratio: Fit to screen, 16:9, 21:9 or 32:9.

- Levels show more to the left and right, and enemies, items and shots are drawn across the full width. You can aim and shoot anywhere in it.
- The title, story, menus and stage select stay 4:3 with black side bars.
- With widescreen off, the picture is identical to the original game.

## Known limitations

- Only the first level has been played from start to finish in testing. Later levels, bosses and the ending have not been checked.
- Two-player mode has not been tested.
- The life, power and score display stays in the middle of the screen in widescreen.
- The Linux download needs glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36 or newer). It has been set up from a ROM and run from the title screen into the first level on Ubuntu 24.04, giving the same picture as the Windows download frame for frame.

Please report problems on the issue tracker with the level, the aspect ratio and a screenshot.

## Credits

SNESRecomp and recomp-ui by Matthew Stanley and RetroPortingToolKit. Yoshi's Safari is a trademark and copyright of Nintendo; this project is not affiliated with or endorsed by Nintendo. Free to download and play, under the PolyForm Noncommercial License 1.0.0.
