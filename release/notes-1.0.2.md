# Yoshi's Safari Recomp v1.0.2: In-game menu and a better crosshair

A menu you can open while playing, and a crosshair you can see and adjust, which also follows a controller.

> You need your own Yoshi's Safari (USA) ROM: `Yoshi's Safari (USA).sfc`, CRC32 `59490ce8`. These downloads contain no game data. Setup checks your ROM, generates the native code on your computer and builds it, which takes a few minutes the first time.

## Downloads

| Platform | File |
| --- | --- |
| Windows x64 | `Yoshis-Safari-Recomp-v1.0.2-Windows-x64.zip` |
| Linux x64 | `Yoshis-Safari-Recomp-v1.0.2-Linux-x64.tar.xz` |

Checksums are in `SHA256SUMS`. Extract, run `YoshisSafariSNESRecomp` and follow the first-run steps, or add the folder to RecompLauncher.

## Changes

- **In-game menu.** Press **F1** or **Esc**, or **Guide** or a click of the **left stick** on a controller. The game waits while it is open.
  - Along the top: Save state, Load state, Slot, Reset game, Quit game and Resume.
  - **Game:** the crosshair settings, the Super Scope's Turbo switch, run-ahead, and Reset all options.
  - **Display:** full screen, window size, widescreen and its aspect ratio, VSync, smooth scaling, whole-pixel scaling, flicker blending and the FPS counter.
  - **Sound:** volume.
  - Changes apply at once and are kept in `build/config.ini`. It works with the keyboard, a controller or the mouse.
- **Loading save-state slot 1 is now Ctrl+F1**, so that F1 can open the menu. Your existing `config.ini` is updated once, the first time this version starts, unless you had already changed that key. Saving is still Shift+F1, and the other slots are unchanged.
- **A crosshair you can see.** The crosshair was the system's thin pointer. It is now a red cross with a dot and a dark outline, scaled with the picture. You can change its style, size, thickness, colour, outline and opacity in the menu, on the RecompLauncher game page, or in `build/config.ini`.
- **The crosshair follows a controller.** When the d-pad or arrow keys move the aim, the crosshair moves with it. Before, controller players had no aim marker.

To keep your settings and save states, copy `build/config.ini`, `build/keybinds.ini` and the `build/saves` folder into the new folder after setup.

## Known limitations

- The menu's text is in capitals.
- Only the first level has been played from start to finish in testing. Later levels, bosses and the ending have not been checked.
- Two-player mode has not been tested.
- The life, power and score display stays in the middle of the screen in widescreen.
- On Linux, only the opening and the start of the first level have been checked, without a graphics card driver (software rendering).

Please report problems on the issue tracker with your system, the level, the aspect ratio and a screenshot.

## Credits

SNESRecomp and recomp-ui by Matthew Stanley and RetroPortingToolKit. Yoshi's Safari is a trademark and copyright of Nintendo; this project is not affiliated with or endorsed by Nintendo. Free to download and play, under the PolyForm Noncommercial License 1.0.0.
