/* The in-game menu. See ys_menu.h.
 *
 * The menu is drawn by this file into its own picture, which the host shows
 * in place of the game's while the menu is open (the present_frame hook):
 * the frozen game, darkened and scaled up, with the menu over it at a whole
 * multiple of the game's resolution, so its text stays sharp. The game is
 * paused through the poll_pause hook, and the menu reads its keys, buttons
 * and the mouse through handle_event before the host's own hotkeys see them.
 *
 * Settings the host owns are changed through its live setters (host_api.h).
 * Load state, Reset game and Volume have no setter, so the menu presses the
 * host's own hotkey for them, as a player would: a key event marked as the
 * menu's own, which handle_event lets through. */
#include "ys_menu.h"
#include "ys_crosshair.h"
#include "ys_superscope.h"
#include "ys_widescreen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "display_aspect.h"
#include "host_api.h"
#include "host_main.h"
#include "snes_osd.h"
#include "snes_overlay_draw.h"
#include "snes_savestate_menu.h"
#include "widescreen_mod.h"

/* ── Settings rows ─────────────────────────────────────────────────────── */

enum { kTabGame, kTabDisplay, kTabSound, kTabCount };
static const char *const kTabNames[kTabCount] = {"Game", "Display", "Sound"};

typedef struct Row {
  int tab;
  const char *title;
  const char *help;
  int count;                 /* choices; 0 for a command */
  const char *const *labels;
  const int *values;
  int (*get)(void);
  void (*set)(int value);
  int def;
  int (*available)(void);    /* NULL: always */
  const char *unavailable;   /* shown in place of the value when not */
  void (*run)(void);         /* a command */
} Row;

static const char *const kOffOn[] = {"Off", "On"};
static const int kZeroOne[] = {0, 1};

#define CROSSHAIR_ACCESSORS(name, which) \
  static int Get##name(void) { return YsCrosshairSetting(which); } \
  static void Set##name(int v) { YsCrosshairSetSetting(which, v); }
CROSSHAIR_ACCESSORS(Style, kYsCrosshairStyleSetting)
CROSSHAIR_ACCESSORS(Size, kYsCrosshairSizeSetting)
CROSSHAIR_ACCESSORS(Thickness, kYsCrosshairThicknessSetting)
CROSSHAIR_ACCESSORS(Color, kYsCrosshairColorSetting)
CROSSHAIR_ACCESSORS(Outline, kYsCrosshairOutlineSetting)
CROSSHAIR_ACCESSORS(Opacity, kYsCrosshairOpacitySetting)

static const char *const kStyleLabels[] = {"Off", "Cross", "Cross with dot", "Circle with dot", "Dot"};
static const int kStyleValues[] = {0, 1, 2, 3, 4};
static const char *const kSizeLabels[] = {"Small", "Medium", "Large", "Extra large"};
static const int kSizeValues[] = {10, 14, 20, 28};
static const char *const kThicknessLabels[] = {"Thin", "Medium", "Thick", "Extra thick"};
static const int kThicknessValues[] = {6, 10, 16, 24};
static const char *const kColorLabels[] = {"Red", "Yellow", "Green", "Cyan", "Magenta", "White"};
static const int kColorValues[] = {0xFF3030, 0xFFE030, 0x40FF40, 0x30E0FF, 0xFF40FF, 0xFFFFFF};
static const char *const kOpacityLabels[] = {"50%", "75%", "Solid"};
static const int kOpacityValues[] = {50, 75, 100};

static int GetTurbo(void) { return YsSuperScopeTurbo(); }
static void SetTurbo(int v) { YsSuperScopeSetTurbo(v); }

static const char *const kRunAheadLabels[] = {"Off", "1 frame", "2 frames"};
static const int kRunAheadValues[] = {0, 1, 2};
static int GetRunAhead(void) { return snesrecomp_get_run_ahead(); }
static void SetRunAhead(int v) { snesrecomp_set_run_ahead(v); }

static int GetFullscreen(void) { return snesrecomp_get_fullscreen(); }
static void SetFullscreen(int v) { snesrecomp_set_fullscreen(v); }

static const char *const kScaleLabels[] = {"1x", "2x", "3x", "4x", "5x", "6x", "7x", "8x"};
static const int kScaleValues[] = {1, 2, 3, 4, 5, 6, 7, 8};
static int GetScale(void) { return snesrecomp_get_window_scale(); }
static void SetScale(int v) { snesrecomp_set_window_scale(v); }
static int Windowed(void) { return !snesrecomp_get_fullscreen(); }

static int GetWidescreen(void) { int on, aspect; YsWidescreenGetSettings(&on, &aspect); return on; }
static void SetWidescreen(int v) { int on, aspect; YsWidescreenGetSettings(&on, &aspect); YsWidescreenSetSettings(v, aspect); }
static const char *const kAspectLabels[] = {"Fit to screen", "16:9", "21:9", "32:9"};
static const int kAspectValues[] = {SNES_WIDESCREEN_FIT, SNES_WIDESCREEN_16_9, SNES_WIDESCREEN_21_9, SNES_WIDESCREEN_32_9};
static int GetAspect(void) { int on, aspect; YsWidescreenGetSettings(&on, &aspect); return aspect; }
static void SetAspect(int v) { int on, aspect; YsWidescreenGetSettings(&on, &aspect); YsWidescreenSetSettings(on, v); }
static int WidescreenOn(void) { return GetWidescreen(); }

static const char *const kVsyncLabels[] = {"Off", "On", "Adaptive"};
static const int kVsyncValues[] = {0, 1, 2};
static int GetVsync(void) { return snesrecomp_get_vsync(); }
static void SetVsync(int v) { snesrecomp_set_vsync(v); }

static int GetSmooth(void) { return g_config.linear_filtering ? 1 : 0; }
static void SetSmooth(int v) { g_config.linear_filtering = v != 0; g_config_dirty = true; }
static int GetWhole(void) { return g_config.integer_scaling ? 1 : 0; }
static void SetWhole(int v) { g_config.integer_scaling = v != 0; g_config_dirty = true; }
static int GetBlend(void) { return snesrecomp_get_frame_blend(); }
static void SetBlend(int v) { snesrecomp_set_frame_blend(v); }
static int GetFps(void) { return snes_osd_fps_visible() ? 1 : 0; }
static void SetFps(int v) {
  snes_osd_set_fps_visible(v);
  g_config.display_perf_title = v != 0;
  g_config_dirty = true;
}

static const char *const kVolumeLabels[] = {"Mute", "10%", "20%", "30%", "40%", "50%",
                                            "60%", "70%", "80%", "90%", "100%"};
static const int kVolumeValues[] = {0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
static int GetVolume(void);
static void SetVolume(int v);

static void ResetAllOptions(void);

#define CHOICES(labels, values) (int)(sizeof(values) / sizeof(values[0])), labels, values

static const Row kRows[] = {
  {kTabGame, "Crosshair", "The shape shown where the Super Scope is aimed, with the mouse or a controller.",
   CHOICES(kStyleLabels, kStyleValues), GetStyle, SetStyle, kYsCrosshairCrossDot, NULL, NULL, NULL},
  {kTabGame, "Crosshair size", "How wide the crosshair is. It grows and shrinks with the picture.",
   CHOICES(kSizeLabels, kSizeValues), GetSize, SetSize, 14, NULL, NULL, NULL},
  {kTabGame, "Crosshair thickness", "How thick its lines are.",
   CHOICES(kThicknessLabels, kThicknessValues), GetThickness, SetThickness, 10, NULL, NULL, NULL},
  {kTabGame, "Crosshair colour", "Its colour. Any other colour can be set in config.ini.",
   CHOICES(kColorLabels, kColorValues), GetColor, SetColor, 0xFF3030, NULL, NULL, NULL},
  {kTabGame, "Crosshair outline", "A dark edge that keeps the crosshair visible over bright scenery.",
   CHOICES(kOffOn, kZeroOne), GetOutline, SetOutline, 1, NULL, NULL, NULL},
  {kTabGame, "Crosshair opacity", "How solid the crosshair is.",
   CHOICES(kOpacityLabels, kOpacityValues), GetOpacity, SetOpacity, 100, NULL, NULL, NULL},
  {kTabGame, "Turbo switch", "The Super Scope's Turbo switch: on, holding Fire keeps shooting. Select on a controller flips it too.",
   CHOICES(kOffOn, kZeroOne), GetTurbo, SetTurbo, 1, NULL, NULL, NULL},
  {kTabGame, "Run-ahead", "Hides a frame or two of input delay. Uses more processor time.",
   CHOICES(kRunAheadLabels, kRunAheadValues), GetRunAhead, SetRunAhead, 0, NULL, NULL, NULL},
  {kTabGame, "Reset all options", "Puts every setting in this menu back to how it was when the game was installed.",
   0, NULL, NULL, NULL, NULL, 0, NULL, NULL, ResetAllOptions},

  {kTabDisplay, "Full screen", "Fills the screen. Alt+Enter also switches it.",
   CHOICES(kOffOn, kZeroOne), GetFullscreen, SetFullscreen, 0, NULL, NULL, NULL},
  {kTabDisplay, "Window size", "The window's size, in multiples of the game's picture.",
   CHOICES(kScaleLabels, kScaleValues), GetScale, SetScale, 3, Windowed, "Full screen", NULL},
  {kTabDisplay, "Widescreen", "Experimental. Shows more of each level to the left and right. Menus and the map stay 4:3.",
   CHOICES(kOffOn, kZeroOne), GetWidescreen, SetWidescreen, 0, NULL, NULL, NULL},
  {kTabDisplay, "Aspect ratio", "How wide the widescreen view is. Fit to screen follows the window or display.",
   CHOICES(kAspectLabels, kAspectValues), GetAspect, SetAspect, SNES_WIDESCREEN_FIT, WidescreenOn, "Widescreen off", NULL},
  {kTabDisplay, "VSync", "Waits for the display before showing each frame, which stops tearing.",
   CHOICES(kVsyncLabels, kVsyncValues), GetVsync, SetVsync, 1, NULL, NULL, NULL},
  {kTabDisplay, "Smooth scaling", "Blends neighbouring pixels when the picture is scaled up, instead of keeping them sharp.",
   CHOICES(kOffOn, kZeroOne), GetSmooth, SetSmooth, 0, NULL, NULL, NULL},
  {kTabDisplay, "Whole-pixel scaling", "Scales the picture only by whole numbers, so every game pixel is the same size.",
   CHOICES(kOffOn, kZeroOne), GetWhole, SetWhole, 0, NULL, NULL, NULL},
  {kTabDisplay, "Flicker blending", "Blends each frame with the one before, so things that flicker look see-through.",
   CHOICES(kOffOn, kZeroOne), GetBlend, SetBlend, 0, NULL, NULL, NULL},
  {kTabDisplay, "FPS counter", "Shows the frame rate in the corner. F also switches it.",
   CHOICES(kOffOn, kZeroOne), GetFps, SetFps, 0, NULL, NULL, NULL},

  {kTabSound, "Volume", "The game's volume. The keypad's + and - also change it.",
   CHOICES(kVolumeLabels, kVolumeValues), GetVolume, SetVolume, 100, NULL, NULL, NULL},
};
enum { kRowCount = (int)(sizeof(kRows) / sizeof(kRows[0])), kMaxTabRows = 12 };

/* ── Bar ───────────────────────────────────────────────────────────────── */

enum { kBarSave, kBarLoad, kBarSlot, kBarReset, kBarQuit, kBarResume, kBarCount };
static const char *const kBarHelp[kBarCount] = {
  "Saves the game as it is now to the slot shown. Shift+F1 to Shift+F10 also save.",
  "Goes back to the game saved in the slot shown. Ctrl+F1, and F2 to F10, also load.",
  "The slot that Save state and Load state use. Press to choose the next one.",
  "Starts the game again from the beginning. Press twice.",
  "Closes the game. Press twice.",
  "Closes the menu and carries on playing. F1 and Esc also close it.",
};

/* ── State ─────────────────────────────────────────────────────────────── */

enum { kAreaBar, kAreaTabs, kAreaRows };
enum { kRepeatDelayMs = 350, kRepeatRateMs = 90, kStickThreshold = 16000, kNoteMs = 2500 };
enum { kDirUp = 1, kDirDown = 2, kDirLeft = 4, kDirRight = 8 };
static const uint32_t kMenuKeyMarker = 0x59534D4Eu;   /* "YSMN": the menu's own presses */

static int s_open, s_paused_by_menu;
static int s_tab = kTabGame, s_area = kAreaRows, s_bar = kBarResume, s_row[kTabCount];
static int s_armed = -1;            /* bar item or 100 + row waiting for a second press */
static int s_slot;                  /* 0..9: slot 1..10 */
static int s_changed;
static int s_pad_hints;
static char s_note[96];
static uint64_t s_note_until;
static unsigned s_pad_dirs, s_stick_dirs, s_held_dirs;
static uint32_t s_pad_prev, s_pad_pressed_open;   /* buttons, by SDL_GamepadButton bit */
static uint32_t s_test_pad;                        /* YS_MENU_TEST's controller presses */
static uint64_t s_next_repeat;
static int s_volume_shadow = -1;

/* Where the last picture put things, in menu units, for the mouse. */
typedef struct Rect { int x, y, w, h; } Rect;
static Rect s_bar_rect[kBarCount], s_tab_rect[kTabCount], s_row_rect[kMaxTabRows], s_value_rect[kMaxTabRows];
static int s_row_rects;
static int s_grid_w = 512, s_grid_h = 448, s_field_w = 256, s_field_h = 224;

static void Note(const char *text) {
  snprintf(s_note, sizeof(s_note), "%s", text);
  s_note_until = SDL_GetTicks() + kNoteMs;
}

/* ── The host's own hotkeys ────────────────────────────────────────────── */

/* The key and modifier the player's [KeyMap] gives a host command, looked up
 * among the keys a binding is likely to use. */
static int FindKeyForCommand(int cmd, SDL_Keycode *key, SDL_Keymod *mod) {
  static const SDL_Keymod kMods[] = {0, SDL_KMOD_LSHIFT, SDL_KMOD_LCTRL, SDL_KMOD_LALT};
  SDL_Keycode keys[80];
  int n = 0;
  for (int i = 0; i < 12; i++) keys[n++] = SDLK_F1 + i;
  for (int i = 0; i < 26; i++) keys[n++] = SDLK_A + i;
  for (int i = 0; i < 10; i++) keys[n++] = SDLK_0 + i;
  const SDL_Keycode extra[] = {SDLK_KP_PLUS, SDLK_KP_MINUS, SDLK_EQUALS, SDLK_MINUS,
      SDLK_PAGEUP, SDLK_PAGEDOWN, SDLK_HOME, SDLK_END, SDLK_INSERT, SDLK_BACKSPACE,
      SDLK_RETURN, SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT};
  for (size_t i = 0; i < sizeof(extra) / sizeof(extra[0]); i++) keys[n++] = extra[i];
  for (size_t m = 0; m < sizeof(kMods) / sizeof(kMods[0]); m++)
    for (int i = 0; i < n; i++)
      if (FindCmdForSdlKey(keys[i], kMods[m]) == cmd) { *key = keys[i]; *mod = kMods[m]; return 1; }
  return 0;
}

static void PushKey(SDL_Keycode key, SDL_Keymod mod, int down) {
  SDL_Event e;
  memset(&e, 0, sizeof(e));
  e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
  e.key.windowID = g_window ? SDL_GetWindowID(g_window) : 0;
  e.key.which = kMenuKeyMarker;
  e.key.key = key;
  e.key.mod = mod;
  e.key.scancode = SDL_GetScancodeFromKey(key, NULL);
  e.key.down = down != 0;
  SDL_PushEvent(&e);
}

static int PressHostCommand(int cmd, int times) {
  SDL_Keycode key;
  SDL_Keymod mod;
  if (!FindKeyForCommand(cmd, &key, &mod)) return 0;
  for (int i = 0; i < times; i++) { PushKey(key, mod, 1); PushKey(key, mod, 0); }
  return 1;
}

static int GetVolume(void) { return s_volume_shadow >= 0 ? s_volume_shadow : g_config.volume; }

static void SetVolume(int v) {
  const int now = GetVolume();
  const int steps = (v - now) / 5;
  if (!steps) return;
  if (PressHostCommand(steps > 0 ? kKeys_VolumeUp : kKeys_VolumeDown, abs(steps))) {
    s_volume_shadow = now + steps * 5;
  } else {
    /* No key for it: the setting is kept, and takes effect next start. */
    g_config.volume = v;
    g_config_dirty = true;
    s_volume_shadow = v;
    Note("Volume changes when the game next starts.");
  }
}

/* ── Rows ──────────────────────────────────────────────────────────────── */

static int TabRows(int tab, int *rows) {
  int n = 0;
  for (int i = 0; i < kRowCount && n < kMaxTabRows; i++)
    if (kRows[i].tab == tab) rows[n++] = i;
  return n;
}

static int RowAvailable(const Row *r) { return !r->available || r->available(); }

static int ChoiceIndex(const Row *r) {
  const int v = r->get();
  for (int i = 0; i < r->count; i++)
    if (r->values[i] == v) return i;
  return -1;
}

static const char *ValueText(const Row *r) {
  if (!r->count) return "";
  if (!RowAvailable(r)) return r->unavailable;
  const int i = ChoiceIndex(r);
  return i >= 0 ? r->labels[i] : "Custom";
}

static void SetRow(const Row *r, int value) {
  if (!r->count || !RowAvailable(r) || r->get() == value) return;
  r->set(value);
  s_changed = 1;
}

/* Left/Right stop at the ends; Confirm goes round. */
static void StepRow(const Row *r, int delta, int wrap) {
  if (!r->count || !RowAvailable(r)) return;
  int i = ChoiceIndex(r);
  if (i < 0) i = delta > 0 ? 0 : r->count - 1;
  else {
    i += delta;
    if (i < 0) i = wrap ? r->count - 1 : 0;
    if (i >= r->count) i = wrap ? 0 : r->count - 1;
  }
  SetRow(r, r->values[i]);
}

static void ResetAllOptions(void) {
  for (int i = 0; i < kRowCount; i++)
    if (kRows[i].count) SetRow(&kRows[i], kRows[i].def);
  Note("Every option is back to its default.");
}

/* ── Opening, closing, actions ─────────────────────────────────────────── */

static void OpenMenu(void) {
  s_open = 1;
  s_armed = -1;
  s_note[0] = 0;
  s_held_dirs = s_pad_dirs | s_stick_dirs;   /* what is already held is not a press */
  s_pad_pressed_open = 0;
  s_volume_shadow = g_config.volume;
  if (g_window) SDL_ShowCursor();
}

static void CloseMenu(void) {
  if (getenv("YS_MENU_TEST")) { fprintf(stderr, "[ys-menu] test: menu closed\n"); fflush(stderr); }
  s_open = 0;
  s_armed = -1;
  s_volume_shadow = -1;
  if (s_changed) {
    WriteConfigFile(snesrecomp_desktop_config_path());
    s_changed = 0;
  }
  if (g_window && !YsCrosshairEnabled()) SDL_HideCursor();
}

static int Arm(int id) {
  if (s_armed == id) { s_armed = -1; return 1; }
  s_armed = id;
  return 0;
}

static void ActivateBar(int item) {
  char text[64];
  switch (item) {
    case kBarSave:
      if (snes_savestate_menu_write_slot(s_slot)) snprintf(text, sizeof(text), "Saved to slot %d.", s_slot + 1);
      else snprintf(text, sizeof(text), "Could not save to slot %d.", s_slot + 1);
      Note(text);
      break;
    case kBarLoad:
      if (PressHostCommand(kKeys_Load + s_slot, 1)) CloseMenu();
      else Note("Loading this slot has no key in config.ini [KeyMap].");
      break;
    case kBarSlot:
      s_slot = (s_slot + 1) % 10;
      break;
    case kBarReset:
      if (Arm(kBarReset)) {
        if (PressHostCommand(kKeys_Reset, 1)) CloseMenu();
        else Note("Reset has no key in config.ini [KeyMap].");
      }
      break;
    case kBarQuit:
      if (Arm(kBarQuit)) { CloseMenu(); snesrecomp_request_exit(); }
      break;
    case kBarResume:
      CloseMenu();
      break;
  }
}

static int FocusedRow(void) {
  int rows[kMaxTabRows];
  const int n = TabRows(s_tab, rows);
  if (!n) return -1;
  if (s_row[s_tab] >= n) s_row[s_tab] = n - 1;
  return rows[s_row[s_tab]];
}

static void Confirm(void) {
  if (s_area == kAreaBar) { ActivateBar(s_bar); return; }
  if (s_area == kAreaTabs) { s_area = kAreaRows; return; }
  const int ri = FocusedRow();
  if (ri < 0) return;
  const Row *r = &kRows[ri];
  if (r->count) StepRow(r, 1, 1);
  else if (r->run && Arm(100 + ri)) r->run();
}

static void PutBackDefault(void) {
  if (s_area != kAreaRows) return;
  const int ri = FocusedRow();
  if (ri >= 0 && kRows[ri].count) SetRow(&kRows[ri], kRows[ri].def);
}

static void ChangeTab(int delta) {
  s_tab = (s_tab + delta + kTabCount) % kTabCount;
  s_armed = -1;
}

static void Move(unsigned dir) {
  int rows[kMaxTabRows];
  const int n = TabRows(s_tab, rows);
  if (dir & (kDirUp | kDirDown)) s_armed = -1;
  if (dir & kDirUp) {
    if (s_area == kAreaRows && s_row[s_tab] > 0) s_row[s_tab]--;
    else if (s_area == kAreaRows) s_area = kAreaTabs;
    else if (s_area == kAreaTabs) s_area = kAreaBar;
  } else if (dir & kDirDown) {
    if (s_area == kAreaBar) s_area = kAreaTabs;
    else if (s_area == kAreaTabs) { if (n) s_area = kAreaRows; }
    else if (s_row[s_tab] < n - 1) s_row[s_tab]++;
  } else if (dir & (kDirLeft | kDirRight)) {
    const int delta = (dir & kDirLeft) ? -1 : 1;
    if (s_area == kAreaBar) {
      s_bar = (s_bar + delta + kBarCount) % kBarCount;
      s_armed = -1;
    } else if (s_area == kAreaTabs) {
      ChangeTab(delta);
    } else {
      const int ri = FocusedRow();
      if (ri >= 0) StepRow(&kRows[ri], delta, 0);
    }
  }
}

/* ── Input ─────────────────────────────────────────────────────────────── */

static int IsOpenKey(SDL_Keycode key, SDL_Keymod mod) {
  if (mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT | SDL_KMOD_GUI)) return 0;
  return key == SDLK_F1 || key == SDLK_ESCAPE;
}

static void MenuKey(SDL_Keycode key, SDL_Keymod mod) {
  s_pad_hints = 0;
  switch (key) {
    case SDLK_UP: Move(kDirUp); break;
    case SDLK_DOWN: Move(kDirDown); break;
    case SDLK_LEFT: Move(kDirLeft); break;
    case SDLK_RIGHT: Move(kDirRight); break;
    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: Confirm(); break;
    case SDLK_DELETE: PutBackDefault(); break;
    case SDLK_Q: case SDLK_PAGEUP: ChangeTab(-1); break;
    case SDLK_E: case SDLK_PAGEDOWN: ChangeTab(1); break;
    case SDLK_TAB: ChangeTab((mod & SDL_KMOD_SHIFT) ? -1 : 1); break;
    case SDLK_BACKSPACE:
      if (s_armed >= 0) s_armed = -1;
      else CloseMenu();
      break;
    case SDLK_ESCAPE: case SDLK_F1:
      if (!(mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT))) CloseMenu();
      break;
    default: break;
  }
}

static void PadButton(int button) {
  s_pad_hints = 1;
  switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: Confirm(); break;
    case SDL_GAMEPAD_BUTTON_EAST:
      if (s_armed >= 0) s_armed = -1;
      else CloseMenu();
      break;
    case SDL_GAMEPAD_BUTTON_WEST: PutBackDefault(); break;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: ChangeTab(-1); break;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: ChangeTab(1); break;
    case SDL_GAMEPAD_BUTTON_START: case SDL_GAMEPAD_BUTTON_GUIDE:
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: CloseMenu(); break;
    default: break;
  }
}

/* Controllers are read directly: the host takes every controller event for
 * the game before handle_event would see it. Every connected controller
 * counts. Guide or the left stick's click opens the menu when pressed. In
 * the menu the d-pad and stick move when pressed, and buttons act when
 * released, so the game, which sees the same buttons, finds them all up
 * again when it resumes. */
static void PollPads(void) {
  uint32_t buttons = 0;
  int lx = 0, ly = 0, count = 0;
  SDL_JoystickID *ids = SDL_GetGamepads(&count);
  for (int i = 0; ids && i < count; i++) {
    SDL_Gamepad *pad = SDL_GetGamepadFromID(ids[i]);
    if (!pad) continue;
    for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && b < 32; b++)
      if (SDL_GetGamepadButton(pad, (SDL_GamepadButton)b)) buttons |= 1u << b;
    const int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    const int y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    if (abs(x) > abs(lx)) lx = x;
    if (abs(y) > abs(ly)) ly = y;
  }
  SDL_free(ids);
  buttons |= s_test_pad;

  const uint32_t pressed = buttons & ~s_pad_prev, released = s_pad_prev & ~buttons;
  s_pad_prev = buttons;
  s_pad_dirs = ((buttons >> SDL_GAMEPAD_BUTTON_DPAD_UP) & 1 ? kDirUp : 0) |
               ((buttons >> SDL_GAMEPAD_BUTTON_DPAD_DOWN) & 1 ? kDirDown : 0) |
               ((buttons >> SDL_GAMEPAD_BUTTON_DPAD_LEFT) & 1 ? kDirLeft : 0) |
               ((buttons >> SDL_GAMEPAD_BUTTON_DPAD_RIGHT) & 1 ? kDirRight : 0);
  s_stick_dirs = (ly < -kStickThreshold ? kDirUp : 0) | (ly > kStickThreshold ? kDirDown : 0) |
                 (lx < -kStickThreshold ? kDirLeft : 0) | (lx > kStickThreshold ? kDirRight : 0);
  if (!s_open) {
    if (pressed & ((1u << SDL_GAMEPAD_BUTTON_GUIDE) | (1u << SDL_GAMEPAD_BUTTON_LEFT_STICK))) {
      OpenMenu();
      s_pad_hints = 1;
      s_pad_pressed_open = 0;
    }
    return;
  }
  if (pressed || s_pad_dirs || s_stick_dirs) s_pad_hints = 1;
  s_pad_pressed_open |= pressed;
  for (int b = 0; b < 32 && s_open; b++) {
    const uint32_t bit = 1u << b;
    if ((released & bit) && (s_pad_pressed_open & bit)) PadButton(b);
  }
  s_pad_pressed_open &= ~released;
}

/* Directions from the d-pad and left stick: a press moves at once, a hold
 * repeats, at the same rates as the host's save-state browser. */
static void TickDirections(void) {
  const unsigned dirs = s_pad_dirs | s_stick_dirs;
  const unsigned pressed = dirs & ~s_held_dirs;
  const uint64_t now = SDL_GetTicks();
  if (pressed) {
    Move(pressed);
    s_next_repeat = now + kRepeatDelayMs;
  } else if (dirs && now >= s_next_repeat) {
    Move(dirs);
    s_next_repeat = now + kRepeatRateMs;
  }
  s_held_dirs = dirs;
}

/* The picture's place in the window, as the host lays out a game frame. */
static int MenuViewport(SnesDisplayViewport *vp) {
  int ww = 0, wh = 0;
  if (!g_window) return 0;
  SDL_GetWindowSize(g_window, &ww, &wh);
  SnesDisplayAspect_ComputeViewport(s_field_w, s_field_h, ww, wh,
      SnesDisplayAspect_Clamp(g_config.display_aspect), g_config.ignore_aspect_ratio,
      g_config.integer_scaling, vp);
  return vp->width > 0 && vp->height > 0;
}

static int Inside(Rect r, int x, int y) { return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h; }

/* Hover selects; a click acts. Returns what is under the pointer. */
static void MouseAt(float fx, float fy, int click, int right) {
  SnesDisplayViewport vp;
  if (!MenuViewport(&vp)) return;
  const int x = (int)((fx - vp.x) * s_grid_w / vp.width);
  const int y = (int)((fy - vp.y) * s_grid_h / vp.height);
  s_pad_hints = 0;
  if (right) { if (click) CloseMenu(); return; }
  for (int i = 0; i < kBarCount; i++)
    if (Inside(s_bar_rect[i], x, y)) {
      if (s_area != kAreaBar || s_bar != i) s_armed = -1;
      s_area = kAreaBar; s_bar = i;
      if (click) ActivateBar(i);
      return;
    }
  for (int i = 0; i < kTabCount; i++)
    if (Inside(s_tab_rect[i], x, y)) {
      if (click && s_tab != i) { s_tab = i; s_armed = -1; }
      if (click) s_area = kAreaTabs;
      return;
    }
  for (int i = 0; i < s_row_rects; i++)
    if (Inside(s_row_rect[i], x, y)) {
      if (s_area != kAreaRows || s_row[s_tab] != i) s_armed = -1;
      s_area = kAreaRows; s_row[s_tab] = i;
      if (click) {
        const int ri = FocusedRow();
        const Rect v = s_value_rect[i];
        /* The left arrow steps back; anywhere else on the row, forward. */
        if (ri >= 0 && kRows[ri].count && Inside(v, x, y) && x < v.x + 16) StepRow(&kRows[ri], -1, 1);
        else Confirm();
      }
      return;
    }
}

int YsMenuIsOpen(void) { return s_open; }

int YsMenuHandleEvent(const union SDL_Event *ev) {
  switch (ev->type) {
    case SDL_EVENT_KEY_DOWN:
      if (ev->key.which == kMenuKeyMarker) return 0;
      if (!s_open) {
        if (!ev->key.repeat && IsOpenKey(ev->key.key, ev->key.mod)) { OpenMenu(); return 1; }
        return 0;
      }
      /* Alt+Enter keeps working: the Full screen row follows it. */
      if (ev->key.key == SDLK_RETURN && (ev->key.mod & SDL_KMOD_ALT)) return 0;
      MenuKey(ev->key.key, ev->key.mod);
      return 1;
    case SDL_EVENT_KEY_UP:
      return 0;   /* releases always reach the host, so nothing stays held */
    case SDL_EVENT_TEXT_INPUT:
      return s_open;
    case SDL_EVENT_MOUSE_MOTION:
      if (!s_open) return 0;
      MouseAt(ev->motion.x, ev->motion.y, 0, 0);
      return 1;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
      return s_open;
    case SDL_EVENT_MOUSE_BUTTON_UP:
      /* On release, so the button is up again when the game resumes. */
      if (!s_open) return 0;
      if (ev->button.button == SDL_BUTTON_LEFT) MouseAt(ev->button.x, ev->button.y, 1, 0);
      else if (ev->button.button == SDL_BUTTON_RIGHT) MouseAt(ev->button.x, ev->button.y, 1, 1);
      return 1;
    case SDL_EVENT_MOUSE_WHEEL:
      if (!s_open) return 0;
      if (ev->wheel.y > 0) Move(kDirUp);
      else if (ev->wheel.y < 0) Move(kDirDown);
      return 1;
    default:
      return 0;
  }
}

/* ── Test script ───────────────────────────────────────────────────────
 * YS_MENU_TEST=<tick>:<step>,<step>,... presses keys and buttons through the
 * real event path, one step per host loop pass from pass <tick> on, and
 * YS_MENU_SHOT_DIR=<dir> keeps a picture of the menu at each SHOT step.
 * Steps: F1 ESC UP DOWN LEFT RIGHT ENTER DEL BACK Q E SHOT WAIT, and GUIDE
 * PADUP PADDOWN PADLEFT PADRIGHT PADA PADB PADX LB RB for a controller, and
 * CLICK@<x>@<y> for a left click at that point of the menu (in the units
 * the menu is laid out in: twice the game's pixels). */
static const char *s_test, *s_test_shot_dir;
static long s_test_tick = -1, s_tick;
static int s_test_shot_pending, s_test_shots;

/* A controller button is held for one pass and let go on the next. */
static void PushPad(int button) { s_test_pad = 1u << button; }

static void TestStep(const char *step, size_t n) {
  static const struct { const char *name; SDL_Keycode key; int pad; } kSteps[] = {
    {"F1", SDLK_F1, -1}, {"ESC", SDLK_ESCAPE, -1}, {"UP", SDLK_UP, -1}, {"DOWN", SDLK_DOWN, -1},
    {"LEFT", SDLK_LEFT, -1}, {"RIGHT", SDLK_RIGHT, -1}, {"ENTER", SDLK_RETURN, -1},
    {"DEL", SDLK_DELETE, -1}, {"BACK", SDLK_BACKSPACE, -1}, {"Q", SDLK_Q, -1}, {"E", SDLK_E, -1},
    {"GUIDE", 0, SDL_GAMEPAD_BUTTON_GUIDE}, {"PADUP", 0, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {"PADDOWN", 0, SDL_GAMEPAD_BUTTON_DPAD_DOWN}, {"PADLEFT", 0, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {"PADRIGHT", 0, SDL_GAMEPAD_BUTTON_DPAD_RIGHT}, {"PADA", 0, SDL_GAMEPAD_BUTTON_SOUTH},
    {"PADB", 0, SDL_GAMEPAD_BUTTON_EAST}, {"PADX", 0, SDL_GAMEPAD_BUTTON_WEST},
    {"LB", 0, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {"RB", 0, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
  };
  if (n == 4 && !strncmp(step, "SHOT", 4)) { s_test_shot_pending = 1; return; }
  if (n == 4 && !strncmp(step, "WAIT", 4)) return;
  if (n > 6 && !strncmp(step, "CLICK@", 6)) {
    SnesDisplayViewport vp;
    int gx = 0, gy = 0;
    if (sscanf(step + 6, "%d@%d", &gx, &gy) != 2 || !MenuViewport(&vp)) return;
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.x = (float)(vp.x + (gx + 0.5) * vp.width / s_grid_w);
    e.button.y = (float)(vp.y + (gy + 0.5) * vp.height / s_grid_h);
    fprintf(stderr, "[ys-menu] test: click at %d,%d (window %.0f,%.0f)\n", gx, gy, e.button.x, e.button.y);
    fflush(stderr);
    SDL_PushEvent(&e);
    return;
  }
  for (size_t i = 0; i < sizeof(kSteps) / sizeof(kSteps[0]); i++) {
    if (strlen(kSteps[i].name) != n || strncmp(kSteps[i].name, step, n)) continue;
    fprintf(stderr, "[ys-menu] test: %.*s\n", (int)n, step);
    fflush(stderr);
    if (kSteps[i].pad >= 0) { PushPad(kSteps[i].pad); return; }
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = kSteps[i].key;
    e.key.down = true;
    SDL_PushEvent(&e);
    e.type = SDL_EVENT_KEY_UP;
    e.key.down = false;
    SDL_PushEvent(&e);
    return;
  }
  fprintf(stderr, "[ys-menu] test: unknown step '%.*s'\n", (int)n, step);
}

static void TestTick(void) {
  if (s_test_tick == -1) {
    const char *t = getenv("YS_MENU_TEST");
    s_test_shot_dir = getenv("YS_MENU_SHOT_DIR");
    s_test_tick = -2;
    if (t) {
      char *colon;
      const long start = strtol(t, &colon, 10);
      if (*colon == ':') { s_test_tick = start; s_test = colon + 1; }
    }
  }
  s_tick++;
  s_test_pad = 0;
  if (!s_test || s_tick < s_test_tick || !*s_test) return;
  const char *end = strchr(s_test, ',');
  const size_t n = end ? (size_t)(end - s_test) : strlen(s_test);
  TestStep(s_test, n);
  s_test = end ? end + 1 : s_test + n;
  if (!*s_test) {
    char line[128];
    snprintf(line, sizeof(line), "[ys-menu] test done: menu %s, crosshair style=%d size=%d color=%06X, "
             "widescreen=%d, volume=%d\n", s_open ? "open" : "closed",
             YsCrosshairSetting(kYsCrosshairStyleSetting), YsCrosshairSetting(kYsCrosshairSizeSetting),
             YsCrosshairSetting(kYsCrosshairColorSetting), GetWidescreen(), g_config.volume);
    fputs(line, stderr);
  }
}

static void TestShot(const uint32_t *px, int w, int h) {
  if (!s_test_shot_pending || !s_test_shot_dir) return;
  s_test_shot_pending = 0;
  char path[512];
  snprintf(path, sizeof(path), "%s/menu_%02d.ppm", s_test_shot_dir, s_test_shots++);
  FILE *f = fopen(path, "wb");
  if (!f) return;
  fprintf(f, "P6\n%d %d\n255\n", w, h);
  for (int i = 0; i < w * h; i++) {
    const uint32_t p = px[i];
    fputc((p >> 16) & 255, f); fputc((p >> 8) & 255, f); fputc(p & 255, f);
  }
  fclose(f);
  fprintf(stderr, "[ys-menu] test: wrote %s (%dx%d)\n", path, w, h);
}

int YsMenuPollPause(int paused) {
  TestTick();
  PollPads();
  if (s_open && !paused) { s_paused_by_menu = 1; return 1; }
  if (!s_open && s_paused_by_menu) {
    s_paused_by_menu = 0;
    return paused;   /* the player may have unpaused already */
  }
  return 0;
}

/* ── Drawing ───────────────────────────────────────────────────────────── */

enum {
  kColCard = 0xEE121A2A, kColEdge = 0xFF3C4E6E, kColText = 0xFFF2F4F8, kColDim = 0xFF8D97AB,
  kColSelect = 0xFF2C5CB4, kColBarBg = 0xFF1C2740, kColAccent = 0xFFFFD24A,
  kColWarn = 0xFFFF9A5A, kColLine = 0xFF2A3854,
};

typedef struct Canvas { uint32_t *px; int w, h, r; } Canvas;

static void Blend(Canvas *c, int x, int y, int w, int h, uint32_t col) {
  x *= c->r; y *= c->r; w *= c->r; h *= c->r;
  const unsigned a = col >> 24, na = 255 - a;
  for (int yy = y < 0 ? 0 : y; yy < y + h && yy < c->h; yy++) {
    uint32_t *row = c->px + (size_t)yy * c->w;
    for (int xx = x < 0 ? 0 : x; xx < x + w && xx < c->w; xx++) {
      const uint32_t d = row[xx];
      uint32_t out = 0xFF000000u;
      for (int b = 0; b < 24; b += 8)
        out |= ((((col >> b) & 255) * a + ((d >> b) & 255) * na) / 255) << b;
      row[xx] = out;
    }
  }
}

static void Text(Canvas *c, int x, int y, const char *s, uint32_t col) {
  snes_ovl_draw_text(c->px, c->w, c->h, x * c->r, y * c->r, s, col, c->r);
}

static int TextW(const char *s) { return (int)strlen(s) * 8; }

/* Word-wrapped text; returns the lines used. */
static int Wrap(Canvas *c, int x, int y, int width_chars, int max_lines, const char *s, uint32_t col) {
  int lines = 0;
  while (*s && lines < max_lines) {
    int len = (int)strlen(s), cut = len;
    if (len > width_chars) {
      cut = width_chars;
      while (cut > 0 && s[cut] != ' ') cut--;
      if (cut == 0) cut = width_chars;
    }
    char buf[128];
    if (cut > (int)sizeof(buf) - 1) cut = (int)sizeof(buf) - 1;
    memcpy(buf, s, (size_t)cut);
    buf[cut] = 0;
    Text(c, x, y + lines * 11, buf, col);
    lines++;
    s += cut;
    while (*s == ' ') s++;
  }
  return lines;
}

static void DrawMenu(Canvas *c) {
  const int gw = s_grid_w, gh = s_grid_h;
  const int cw = gw - 8 > 600 ? 600 : gw - 8, cx = (gw - cw) / 2, cy = 6, ch = gh - 12, pad = 8;
  Blend(c, cx, cy, cw, ch, kColCard);
  Blend(c, cx, cy, cw, 1, kColEdge);
  Blend(c, cx, cy + ch - 1, cw, 1, kColEdge);
  Blend(c, cx, cy, 1, ch, kColEdge);
  Blend(c, cx + cw - 1, cy, 1, ch, kColEdge);

  /* The bar. */
  char slot[16], reset[16], quit[16];
  snprintf(slot, sizeof(slot), "Slot %d", s_slot + 1);
  snprintf(reset, sizeof(reset), s_armed == kBarReset ? "Reset game?" : "Reset game");
  snprintf(quit, sizeof(quit), s_armed == kBarQuit ? "Quit game?" : "Quit game");
  const char *bar[kBarCount] = {"Save state", "Load state", slot, reset, quit, "Resume"};
  int bx = cx + pad;
  const int by = cy + 8;
  for (int i = 0; i < kBarCount; i++) {
    const int w = TextW(bar[i]) + 6;
    const int focused = s_area == kAreaBar && s_bar == i;
    Blend(c, bx, by, w, 14, focused ? kColSelect : kColBarBg);
    Text(c, bx + 3, by + 3, bar[i], (s_armed == i) ? kColWarn : focused ? kColText : kColDim);
    s_bar_rect[i] = (Rect){bx, by, w, 14};
    bx += w + 3;
  }
  Blend(c, cx + pad, cy + 27, cw - 2 * pad, 1, kColLine);

  /* The tabs. */
  int tx = cx + pad;
  const int ty = cy + 33;
  for (int i = 0; i < kTabCount; i++) {
    const int w = TextW(kTabNames[i]) + 12;
    const int active = s_tab == i;
    if (active) Blend(c, tx, ty, w, 15, s_area == kAreaTabs ? kColSelect : kColBarBg);
    Text(c, tx + 6, ty + 4, kTabNames[i], active ? kColText : kColDim);
    if (active) Blend(c, tx, ty + 14, w, 1, kColAccent);
    s_tab_rect[i] = (Rect){tx, ty, w, 15};
    tx += w + 4;
  }

  /* The rows. */
  int rows[kMaxTabRows];
  const int n = TabRows(s_tab, rows);
  const int ry0 = cy + 56, rh = 18;
  s_row_rects = n;
  for (int i = 0; i < n; i++) {
    const Row *r = &kRows[rows[i]];
    const int y = ry0 + i * rh;
    const int focused = s_area == kAreaRows && s_row[s_tab] == i;
    const int avail = RowAvailable(r);
    if (focused) Blend(c, cx + pad, y, cw - 2 * pad, rh - 2, kColSelect);
    if (r->count && avail && r->get() != r->def)
      Blend(c, cx + pad + 3, y + 6, 3, 3, kColAccent);   /* changed from its default */
    const char *title = r->title;
    char armed[48];
    if (!r->count && s_armed == 100 + rows[i]) {
      snprintf(armed, sizeof(armed), "%s? Press again", r->title);
      title = armed;
    }
    Text(c, cx + pad + 10, y + 5, title,
         !r->count && s_armed == 100 + rows[i] ? kColWarn : avail ? kColText : kColDim);
    s_row_rect[i] = (Rect){cx + pad, y, cw - 2 * pad, rh - 2};
    s_value_rect[i] = (Rect){0, 0, 0, 0};
    if (r->count) {
      char value[48];
      if (focused && avail) snprintf(value, sizeof(value), "< %s >", ValueText(r));
      else snprintf(value, sizeof(value), "%s", ValueText(r));
      const int vw = TextW(value), vx = cx + cw - pad - 8 - vw;
      Text(c, vx, y + 5, value, avail ? (focused ? kColAccent : kColText) : kColDim);
      s_value_rect[i] = (Rect){vx, y, vw, rh - 2};
    }
  }

  /* The description, or a note. */
  const int dy = cy + ch - 76, width_chars = (cw - 2 * pad) / 8;
  Blend(c, cx + pad, dy - 6, cw - 2 * pad, 1, kColLine);
  const char *help = "";
  if (s_area == kAreaBar) help = kBarHelp[s_bar];
  else if (s_area == kAreaTabs) help = "Left and Right change the tab. Q and E, or LB and RB, change it from anywhere.";
  else if (n) help = kRows[rows[s_row[s_tab] < n ? s_row[s_tab] : 0]].help;
  int used = 0;
  if (s_note[0] && SDL_GetTicks() < s_note_until)
    used = Wrap(c, cx + pad, dy, width_chars, 1, s_note, kColAccent);
  Wrap(c, cx + pad, dy + used * 11, width_chars, 4 - used, help, kColText);

  /* What the keys or buttons do. */
  const char *hint = s_pad_hints
      ? "D-pad: move and change   LB/RB: tab   X: default   B: close"
      : "Arrows: move and change   Q/E: tab   Del: default   Esc: close";
  Text(c, cx + pad, cy + ch - 16, hint, kColDim);
}

int YsMenuPresentFrame(const uint8_t *field, int field_width, int field_height,
                       int drawable_width, int drawable_height,
                       struct SnesDesktopPresentSurface *out) {
  (void)drawable_width;
  if (!s_open || !field || field_width <= 0 || field_height <= 0) return 0;
  TickDirections();
  if (!s_open) return 0;   /* a held direction cannot close it, but be safe */

  s_field_w = field_width;
  s_field_h = field_height;
  s_grid_w = field_width * 2;
  s_grid_h = field_height * 2;
  int r = drawable_height / s_grid_h;
  if (r < 1) r = 1;
  if (r > 8) r = 8;
  const int w = s_grid_w * r, h = s_grid_h * r;
  static uint32_t *buffer;
  static size_t capacity;
  if ((size_t)w * h > capacity) {
    uint32_t *grown = realloc(buffer, (size_t)w * h * 4);
    if (!grown) return 0;
    buffer = grown;
    capacity = (size_t)w * h;
  }

  /* The frozen game, scaled up and darkened. */
  snes_ovl_upscale_frame((uint8_t *)buffer, w * 4, w, h, (const uint32_t *)field,
                         field_width * 4, field_width, field_height);
  for (size_t i = 0, count = (size_t)w * h; i < count; i++) {
    const uint32_t p = buffer[i];
    buffer[i] = 0xFF000000u | ((((p >> 16) & 255) * 90 / 255) << 16) |
                ((((p >> 8) & 255) * 90 / 255) << 8) | ((p & 255) * 90 / 255);
  }
  Canvas c = {buffer, w, h, r};
  DrawMenu(&c);

  /* The pointer is the crosshair, so a change shows at once. */
  if (g_window) {
    SnesDisplayViewport vp;
    if (YsCrosshairEnabled() && MenuViewport(&vp))
      YsCrosshairApply(vp.height * SDL_GetWindowPixelDensity(g_window));
    else if (!YsCrosshairEnabled())
      SDL_SetCursor(SDL_GetDefaultCursor());
    SDL_ShowCursor();
  }

  TestShot(buffer, w, h);
  out->pixels = buffer;
  out->pitch = (size_t)w * 4;
  out->width = w;
  out->height = h;
  return 1;
}

/* ── Freeing F1 ────────────────────────────────────────────────────────── */

/* Loading slot 1 was F1. It moves to Ctrl+F1, beside Shift+F1 that saves it,
 * so F1 can open the menu. An existing config.ini says "Load = F1, ..." in
 * [KeyMap]; that one key is rewritten, once, and anything else the player
 * chose is left alone. */
void YsMenuAfterConfig(void) {
  if (FindCmdForSdlKey(SDLK_F1, 0) != kKeys_Load) return;
  if (FindCmdForSdlKey(SDLK_F1, SDL_KMOD_LCTRL) != 0) {
    fprintf(stderr, "[ys-menu] F1 loads slot 1 and Ctrl+F1 is taken; leaving [KeyMap] alone\n");
    return;
  }
  const char *path = snesrecomp_desktop_config_path();
  FILE *f = fopen(path, "rb");
  if (!f) return;
  fseek(f, 0, SEEK_END);
  const long size = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (size < 0 || size > (1 << 20)) { fclose(f); return; }
  char *text = malloc((size_t)size + 1);
  if (!text) { fclose(f); return; }
  const size_t got = fread(text, 1, (size_t)size, f);
  fclose(f);
  text[got] = 0;

  /* Find "Load =" in [KeyMap], and its first key. */
  char *section = NULL, *p = text, *insert_at = NULL, *key_at = NULL;
  size_t key_len = 0;
  while (*p) {
    char *line = p, *eol = strchr(p, '\n');
    p = eol ? eol + 1 : p + strlen(p);
    char *s = line;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '[') { section = s; if (!strncmp(s, "[KeyMap]", 8)) insert_at = p; continue; }
    if (!section || strncmp(section, "[KeyMap]", 8)) continue;
    if (strncmp(s, "Load", 4) || (s[4] != ' ' && s[4] != '\t' && s[4] != '=')) continue;
    char *v = strchr(s, '=');
    if (!v || (eol && v > eol)) continue;
    v++;
    while (*v == ' ' || *v == '\t') v++;
    size_t n = 0;
    while (v[n] && v[n] != ',' && v[n] != '\r' && v[n] != '\n' && v[n] != ' ' && v[n] != '\t') n++;
    if (n == 2 && (v[0] == 'F' || v[0] == 'f') && v[1] == '1') { key_at = v; key_len = n; }
    break;
  }

  const char *kLine = "Load = Ctrl+F1,F2,F3,F4,F5,F6,F7,F8,F9,F10\n";
  size_t out_len = got + 64;
  char *out = malloc(out_len);
  if (!out) { free(text); return; }
  if (key_at) {
    const size_t head = (size_t)(key_at - text);
    snprintf(out, out_len, "%.*sCtrl+F1%s", (int)head, text, key_at + key_len);
  } else if (insert_at) {
    const size_t head = (size_t)(insert_at - text);
    snprintf(out, out_len, "%.*s%s%s", (int)head, text, kLine, insert_at);
  } else {
    snprintf(out, out_len, "%s%s[KeyMap]\n%s", text,
             got && text[got - 1] != '\n' ? "\n" : "", kLine);
  }
  free(text);
  f = fopen(path, "wb");
  if (!f) { free(out); return; }
  fputs(out, f);
  fclose(f);
  free(out);
  ConfigReloadKeyMap(path);
  fprintf(stderr, "[ys-menu] loading slot 1 moved from F1 to Ctrl+F1, so F1 opens the menu (%s)\n", path);
}
