# Yoshi's Safari Recomp

[![GitHub stars](https://img.shields.io/github/stars/desmou/YoshisSafariRecomp?style=flat)](https://github.com/desmou/YoshisSafariRecomp)
[![Latest release](https://img.shields.io/github/v/release/desmou/YoshisSafariRecomp?label=release&color=blue)](https://github.com/desmou/YoshisSafariRecomp/releases/latest)
[![PolyForm Noncommercial 1.0.0](https://img.shields.io/badge/license-PolyForm--Noncommercial--1.0.0-blue)](LICENSE)

**Yoshi's Safari** for Super Nintendo runs natively on PC using a copy you build from your own ROM. The mouse takes the place of the Super Scope light gun, and widescreen is optional. Windows x64 and Linux x64 are supported. [Download the latest release](https://github.com/desmou/YoshisSafariRecomp/releases/latest) · [1.0.2 release notes](release/notes-1.0.2.md)

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

> **Yoshi's Safari (USA) ROM required.** Use `Yoshi's Safari (USA).sfc`, 1,048,576 bytes, CRC32 `59490ce8`. The downloads contain no game data and no code generated from it. Setup builds the game on your computer from your own copy.

## What you need

A 64-bit Intel or AMD PC running Windows 10 or later, or Linux, with a mouse, a writable folder and about 2 GB free. The download includes its own build tools.

## Set it up

### 1. Install the game

1. Extract the download for your system (a `.zip` on Windows, a `.tar.xz` on Linux) into a writable folder with a short path, such as `C:\Games`.
2. Open **YoshisSafariSNESRecomp** and choose your ROM when the launcher asks for it. The launcher checks that it is the USA release.
3. Choose **Generate & rebuild**. The launcher builds the game from your ROM, which takes a few minutes, and then starts it.

The playable game is written to the `build` folder. Start it from there afterwards.

**Using RecompLauncher.** Extract the download for your system to a library folder, keeping `recomplauncher.json` beside **YoshisSafariSNESRecomp**. In RecompLauncher, enable **Settings → Developers → Developer tools**, then choose **Add a build** and select that folder. In Easy Setup, choose your ROM and start the build. Play opens the game directly, and the game page offers Widescreen, Aspect ratio, Window mode and the crosshair settings. RecompLauncher can back up `build/saves`, `build/config.ini` and `build/keybinds.ini`.

### 2. Turn on widescreen (optional)

Widescreen is off when you first install. Open the launcher's **Mods** page, enable **Widescreen** and choose the **Aspect ratio**: Fit to screen, 16:9, 21:9 or 32:9. [What widescreen changes](#widescreen-experimental)

### 3. Play

Start the game from the launcher and aim with the mouse: see [Controls](#controls). The game has no save feature of its own. Save states and rewind are available.

### If something goes wrong

- If the ROM is rejected, check its region and CRC32 against the values above and choose your file again.
- If the build stops, open `build/snesrecomp_rebuild.log`. Move the folder nearer the drive root if the log names a path that is too long, then run setup again.
- If a level looks wrong in widescreen, turn **Widescreen** off on the **Mods** page. With it off, the picture is identical to the original game. Please report the level, the aspect ratio and a screenshot.

### Updating

Unzip the new release into a new folder and set it up with your ROM. To keep your settings and save states, copy `build/config.ini`, `build/keybinds.ini` and the `build/saves` folder from the old folder into the new one after setup.

## Saves and removal

Everything the game writes stays in its own folder.

| File | Contents |
| --- | --- |
| `build/saves/` | Save states |
| `build/config.ini` | Settings, including widescreen |
| `build/keybinds.ini` | Keyboard bindings |
| `build/snesrecomp_rebuild.log` | The last build's log |

To remove the game, back up those files if you want them and delete the folder. A release whose build tools were downloaded during setup keeps them in `.local/share/retcomm/toolchains` under your user folder, which you can delete too.

## The mouse as the Super Scope

The original game only plays with the Super Scope light gun. Here the game's own gun routine is answered from the mouse: the pointer, shown as a crosshair over the picture, is where the gun is aimed.

- The gun's **Turbo** switch starts on, as the game's title screen asks. Hold Fire to keep shooting.
- The aim-adjustment screen that follows the story is skipped, because the pointer is already exact. The aim adjustment in the pause menu is still there.
- Pointing outside the picture counts as aiming the gun away from the screen.
- When the controller or the arrow keys move the aim, the crosshair moves with it.

### Crosshair settings

Change the crosshair in the [menu](#menu) while playing, on the RecompLauncher game page, or in the `[YoshisSafari]` section of `build/config.ini` and restart the game.

| Setting | Values | Default |
| --- | --- | --- |
| `CrosshairStyle` | 0 off, 1 cross, 2 cross with a dot, 3 circle with a dot, 4 dot | 2 |
| `CrosshairSize` | Width in game pixels, 4 to 64 | 14 |
| `CrosshairThickness` | Line thickness in tenths of a game pixel, 2 to 60 | 10 |
| `CrosshairColor` | A colour as `RRGGBB`, such as `FF3030` red, `FFE030` yellow or `FFFFFF` white | `FF3030` |
| `CrosshairOutline` | 1 adds a dark edge, 0 leaves it off | 1 |
| `CrosshairOpacity` | 10 to 100 percent | 100 |

The crosshair grows and shrinks with the picture, so the same setting looks the same in a small window and in fullscreen. It is the mouse pointer, so it never appears in screenshots or save-state pictures.

## Widescreen (experimental)

- Levels show more to the left and right. The ground is drawn by the game's own perspective maths, so the extra view is what is really there.
- Enemies, items and shots are drawn across the full width, and you can aim and shoot anywhere in it.
- The title, story, menus and stage select stay 4:3 with black side bars. The life, power and score display stays in the middle of the screen.
- With widescreen off, the game is identical to the unmodified recompilation.

The first level was checked at 16:9, at an in-between Fit to screen width and at 32:9, firing into both margins.

### Troubleshooting switches

Each environment variable changes one behaviour. They are for testing and are not needed for normal play.

| Variable | Effect |
| --- | --- |
| `YS_WS_SPRITES=0` | Sprites are drawn, and enemies kept, only as far as the original game does |
| `YS_WS_SHOTS=0` | Shots fired left of the original 4:3 area are lost |
| `YS_SCOPE_CALIBRATION=1` | Shows the aim-adjustment screen after the story |
| `YS_SCOPE_POINTER=0` | Hides the crosshair pointer |
| `YS_SUPERSCOPE=0` | Turns the gun off: the game sees an empty controller port |
| `YS_MENU_TEST=<pass>:<steps>` | Presses menu keys from that host loop pass on, for testing; see `src/ys_menu.c` |
| `YS_MENU_SHOT_DIR=<folder>` | With `YS_MENU_TEST`, saves a picture of the menu at each `SHOT` step |

`SNESRECOMP_WS_EXTRA=<pixels>` fixes the width added to each side, whatever the window size: 43 is 16:9, 96 is 21:9 and 213 is 32:9.

## Controls

| Super Scope | Mouse | Keyboard | Controller |
| --- | --- | --- | --- |
| Aim | Move the pointer | Arrow keys | D-pad |
| Fire | Left button | Z or X | South or east face button |
| Cursor (jump) | Right button | A or S | West or north face button |
| Pause | Middle button | Enter | Start |
| Turbo switch | | Right Shift | Back |

**F1** or **Esc** opens the [menu](#menu); on a controller, press **Guide** or click the **left stick**. **Alt+Enter** switches fullscreen. **Shift+F1** to **Shift+F10** save a state, and **Ctrl+F1** and **F2** to **F10** load one; **F11** opens the save-state browser and **F12** rewinds. **Tab** fast-forwards, **P** pauses and **Ctrl+R** resets.

Loading slot 1 used to be F1. The first time a version with the menu starts, it moves to Ctrl+F1 in `build/config.ini`, unless you had already changed that key.

## Menu

F1 or Esc opens the menu, and so does Guide or a click of the left stick on a controller. The game waits while it is open, and every change applies at once and is kept in `build/config.ini`.

Along the top are **Save state**, **Load state** and **Slot**, then **Reset game** and **Quit game** (press either twice), and **Resume**. Below them are three tabs:

| Tab | Settings |
| --- | --- |
| Game | Crosshair, crosshair size, thickness, colour, outline and opacity, the Super Scope's Turbo switch, run-ahead, and Reset all options |
| Display | Full screen, window size, widescreen and its aspect ratio, VSync, smooth scaling, whole-pixel scaling, flicker blending and the FPS counter |
| Sound | Volume |

| In the menu | Keyboard | Controller | Mouse |
| --- | --- | --- | --- |
| Move | Arrow keys | D-pad or left stick | Point |
| Change a setting | Left and Right | Left and Right | Click (the left arrow goes back) |
| Choose | Enter or Space | South button | Click |
| Change tab | Q and E | LB and RB | Click the tab |
| Put back the default | Delete | West button | |
| Close | Esc, F1 or Backspace | East button, Start or Guide | Right-click |

While the menu is open, the pointer is the crosshair, so a change to it shows straight away. A dot beside a setting means it differs from the default.

Rebind the keyboard in `build/keybinds.ini` and the controller in the `[GamepadMap]` section of `build/config.ini`, then restart the game.

## Known limitations

- Only the first level has been played from start to finish in testing. Later levels, bosses, bonus stages and the ending have not been checked, in 4:3 or in widescreen.
- Two-player mode has not been tested. In the original, the second player steers Yoshi with a controller, and here the controller also moves the aim.
- Keeping enemies alive across a wider view changes how a level plays out slightly.
- The life, power and score display is not moved to the screen edges in widescreen.
- RecompLauncher setup has been tested by running its setup and start steps directly on Windows. It has not yet been tested inside RecompLauncher or on Linux.
- The Linux download has been built but not played. macOS downloads will follow once they have been tested on a Mac.
- Most game code currently runs through SNESRecomp's interpreter.

## Building from source

On Windows you need Git, Python 3.11 or newer, Rust (rustup), and MSYS2 with `mingw-w64-x86_64-gcc`, `mingw-w64-x86_64-cmake` and `mingw-w64-x86_64-ninja`. SNESRecomp requires MinGW GCC on Windows.

```sh
git clone --recurse-submodules https://github.com/desmou/YoshisSafariRecomp.git
cd YoshisSafariRecomp
bash tools/regen.sh --rom "/path/to/Yoshi's Safari (USA).sfc"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

`tools/regen.sh` verifies the ROM, generates `src/gen/*.c` and re-syncs `recomp/funcs.h`. Git ignores both, and they must never be committed. Run `build/YoshisSafariSNESRecomp` to open the launcher, or pass the ROM path to skip it.

| Path | What lives there |
| --- | --- |
| `recomp/` | Analysis input: `bank*.cfg`, `symbols.toml` |
| `rom_identity.txt` | ROM digests, read by the build, `tools/regen.sh` and CI |
| `src/` | Title host code: `main.c`, `game_rtl.c`, the Super Scope (`ys_superscope.c`), its crosshair (`ys_crosshair.c`), the in-game menu (`ys_menu.c`) and widescreen (`ys_widescreen.c`) |
| `src/gen/` | Generated C, never committed |
| `snesrecomp/`, `recomp-ui/` | Pinned framework submodules |
| `release/` | Release notes |
| `recomplauncher.json`, `scripts/launcher_*` | RecompLauncher profile, with its setup and start steps |
| `.github/workflows/release.yml` | Builds and publishes the downloads |

## Contributing

Report the release version, your system, the level, the aspect ratio and steps to reproduce the issue, with a screenshot if you can. Keep the ROM, generated game code and save states private. Remove personal paths from log excerpts.

Submit original or appropriately licensed source. Run the game at 4:3 and in widescreen before you send a change to `src/ys_widescreen.c` or `src/ys_superscope.c`, and give each new widescreen behaviour its own switch.

## License

Copyright © 2026 desmou. The project's own source and documentation are licensed under the PolyForm Noncommercial License 1.0.0. SNESRecomp uses the same license, with additional permissions that require the software and the games built with it to stay free to download and play. Third-party components retain their own licenses. [Project license](LICENSE) · [Credits and component licenses](THIRD_PARTY.md)

Yoshi's Safari, Yoshi, Mario and Super Scope are trademarks and copyrights of Nintendo. This is an independent project unaffiliated with Nintendo.
