/*
 * Super Scope for Yoshi's Safari.
 *
 * The game only plays with the Super Scope light gun in controller port 2.
 * This file plays the part of the gun. The game's own gun routine (Nintendo's
 * "SCOPE BIOS", at $00:8B1A) asks the hardware two things each frame, and a
 * hook answers each at the point the routine asks:
 *
 *   1. Where is the gun aimed? The gun pulls the port's latch line as the TV
 *      beam passes under its lens, which freezes the PPU's beam counters. The
 *      routine reads $213F bit 6 (a latch happened) and then $213C/$213D. The
 *      hook on the LDA $213F puts the aim point in those counters, or leaves
 *      them unlatched when the gun points off the screen.
 *   2. Which buttons are down? The routine reads the port's auto-read word at
 *      $421A/$421B: Fire $8000, Cursor $4000, Turbo $2000, Pause $1000,
 *      off-screen $0200, noise $0100, and a low byte of $FF that identifies
 *      the device. The hook on the STA that follows supplies that word.
 *
 * Nothing in guest memory is written by this file; only those two answers.
 *
 * Aim comes from the mouse pointer over the game picture. Controller 1 also
 * works: the d-pad moves the aim point, B or A fires, Y or X is Cursor,
 * Select flips the Turbo switch (on at start) and Start is Pause. Whichever moved last aims.
 *
 * The pointer over the picture is the crosshair (ys_crosshair.c). When the
 * controller or the arrow keys move the aim, the pointer is moved there too,
 * so the crosshair always shows where the gun points.
 *
 * YS_SCOPE_CALIBRATION=1 brings back the aim-adjustment screen before the
 * mode select, which is skipped because the pointer is exact without it.
 * YS_SUPERSCOPE=0 turns the gun off (the game then sees an empty port).
 * YS_SCOPE_POINTER=0 hides the crosshair pointer over the picture.
 * YS_SCOPE_AIM=<x>,<y> pins the aim point, for tests;
 * YS_SCOPE_AIM_AT=<frame>,<x>,<y> then moves it once at that frame.
 */
#include "ys_superscope.h"
#include "ys_crosshair.h"
#include "ys_widescreen.h"

#include <stdio.h>
#include <stdlib.h>

#include "config.h"
#include "cpu_state.h"
#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "display_aspect.h"
#include "host_api.h"
#include "snes/interp_bridge.h"
#include "snes/joypad.h"
#include "snes/ppu.h"
#include "snes/snes.h"

enum {
  kScopeLatchReadPc = 0x8B1E,   /* LDA $213F */
  kScopeWordStorePc = 0x8B79,   /* STA $0058, after LDA $421A */
  kScopeHighXStorePc = 0x8B33,  /* STA $0134 / STA $0138: bit 8 of the beam X */
  kScopeFire = 0x8000, kScopeCursor = 0x4000, kScopeTurbo = 0x2000, kScopePause = 0x1000,
  kScopeOffscreen = 0x0200,
  kScopeId = 0x00FF,
  kPadB = 0x8000, kPadY = 0x4000, kPadSelect = 0x2000, kPadStart = 0x1000,
  kPadUp = 0x0800, kPadDown = 0x0400, kPadLeft = 0x0200, kPadRight = 0x0100,
  kPadA = 0x0080, kPadX = 0x0040,
  kPicW = 256, kPicH = 224,
  kPadAimSpeed = 3,
};

/* Beam counter values for an aim point. The game turns the counters into
 * screen coordinates by adding its calibration offsets ($013B/$013D), which
 * start at -65 and -38 ($00:8077) until the player calibrates. Leading the
 * aim point by the same amounts makes the uncalibrated gun exact: measured,
 * the game's aim ($0133/$0135) then equals the pointer position. */
static int s_h_lead = 65, s_v_lead = 38;

static int s_state;                 /* 0 unchecked, 1 on, -1 off */
static int s_aim_x = kPicW / 2, s_aim_y = kPicH / 2, s_onscreen = 1;
static int s_pinned;
static int s_frame, s_aim_at_frame = -1, s_aim_at_x, s_aim_at_y;
static int s_show_pointer = 1;
static int s_mouse_x = -1, s_mouse_y = -1;
static int s_turbo = 1;              /* the game's title screen asks for Turbo on */
static uint16_t s_prev_pad;
static unsigned s_buttons;          /* host buttons held: kScopeFire/Cursor/Pause */
static unsigned s_prev_buttons;     /* as of the game's last read */

/* Where the 4:3 picture and its widescreen columns sit in the window. */
static int ScopeViewport(SnesDisplayViewport *vp, int *extra) {
  int ww = 0, wh = 0;
  SDL_GetWindowSize(g_window, &ww, &wh);
  /* The presented frame is the 4:3 picture plus the widescreen columns
   * reserved on each side, whether or not this screen fills them. */
  *extra = YsWidescreenFrameExtra();
  SnesDisplayAspect_ComputeViewport(kPicW + 2 * *extra, kPicH, ww, wh,
      SnesDisplayAspect_Clamp(g_config.display_aspect), g_config.ignore_aspect_ratio,
      g_config.integer_scaling, vp);
  return vp->width > 0 && vp->height > 0;
}

static void ScopeSample(void) {
  unsigned buttons = 0;
  SnesDisplayViewport vp = {0};
  int extra = 0, have_vp = 0;
  if (g_window && !s_pinned) {
    have_vp = ScopeViewport(&vp, &extra);
    /* The host hides the pointer over the game picture; the gun needs it, as
     * a crosshair. The host only acts when its own idea of visibility
     * changes, so showing it again each frame is enough. */
    if (s_show_pointer && YsCrosshairEnabled() && SDL_GetMouseFocus() == g_window) {
      if (have_vp) YsCrosshairApply(vp.height * SDL_GetWindowPixelDensity(g_window));
      SDL_ShowCursor();
    }
    float fx = 0, fy = 0;
    const uint32_t mb = SDL_GetMouseState(&fx, &fy);
    const int margin = YsWidescreenMargin();
    const int mx = (int)fx, my = (int)fy;
    if ((mx != s_mouse_x || my != s_mouse_y || mb) && have_vp) {
      s_mouse_x = mx; s_mouse_y = my;
      const int x = (int)(((double)mx - vp.x) * (kPicW + 2 * extra) / vp.width) - extra;
      const int y = (int)(((double)my - vp.y) * kPicH / vp.height);
      s_onscreen = my >= vp.y && y < kPicH && x >= -margin && x < kPicW + margin;
      if (s_onscreen) { s_aim_x = x; s_aim_y = y; }
    }
    if (mb & SDL_BUTTON_LMASK) buttons |= kScopeFire;
    if (mb & SDL_BUTTON_RMASK) buttons |= kScopeCursor;
    if (mb & SDL_BUTTON_MMASK) buttons |= kScopePause;
  }
  /* joypad_get_pad is in serial order (B first); this is the $4218 word. */
  const uint16_t pad = joypad_auto_read_word(joypad_get_pad(0));
  if (pad & (kPadUp | kPadDown | kPadLeft | kPadRight)) {
    if (pad & kPadLeft) s_aim_x -= kPadAimSpeed;
    if (pad & kPadRight) s_aim_x += kPadAimSpeed;
    if (pad & kPadUp) s_aim_y -= kPadAimSpeed;
    if (pad & kPadDown) s_aim_y += kPadAimSpeed;
    if (s_aim_x < 0) s_aim_x = 0;
    if (s_aim_x > kPicW - 1) s_aim_x = kPicW - 1;
    if (s_aim_y < 0) s_aim_y = 0;
    if (s_aim_y > kPicH - 1) s_aim_y = kPicH - 1;
    s_onscreen = 1;
    /* Move the pointer, and so the crosshair, to the new aim: the middle of
     * that game pixel, which reads back as the same pixel next frame. */
    if (have_vp && s_show_pointer && YsCrosshairEnabled() &&
        SDL_GetKeyboardFocus() == g_window) {
      const float wx = (float)(vp.x + (s_aim_x + extra + 0.5) * vp.width / (kPicW + 2 * extra));
      const float wy = (float)(vp.y + (s_aim_y + 0.5) * vp.height / kPicH);
      SDL_WarpMouseInWindow(g_window, wx, wy);
      s_mouse_x = (int)wx; s_mouse_y = (int)wy;
    }
  }
  if (pad & (kPadB | kPadA)) buttons |= kScopeFire;
  if (pad & (kPadY | kPadX)) buttons |= kScopeCursor;
  if (pad & kPadStart) buttons |= kScopePause;
  if ((pad & kPadSelect) && !(s_prev_pad & kPadSelect)) s_turbo = !s_turbo;
  s_prev_pad = pad;
  s_buttons = buttons;
}

static void ScopeLatchHook(CpuState *cpu, uint32_t pc24) {
  (void)cpu; (void)pc24;
  if (!g_ppu) return;
  if (s_onscreen) {
    g_ppu->hCount = (uint16_t)(s_aim_x + s_h_lead);
    g_ppu->vCount = (uint16_t)(s_aim_y + s_v_lead);
    g_ppu->countersLatched = true;
  } else {
    g_ppu->countersLatched = false;
  }
}

/* The beam counter is nine bits and leads the aim by s_h_lead, so on its own
 * the gun cannot report an aim more than s_h_lead pixels left of the picture:
 * anything further wraps round to the far right. The routine reads the
 * counter's low byte, then its ninth bit, and stores that bit as the high
 * byte of a 16-bit position. In a widescreen level this supplies the whole
 * high byte instead, so the position the game adds its offset to is the
 * true one. Inside the 4:3 picture the value is the same as the game's own. */
static void ScopeHighXHook(CpuState *cpu, uint32_t pc24) {
  (void)pc24;
  if (!s_onscreen || YsWidescreenMargin() <= 0) return;
  const unsigned beam = (unsigned)(s_aim_x + s_h_lead) & 0xFFFFu;
  cpu->A = (uint16_t)((cpu->A & 0xFF00u) | (beam >> 8));
}

static void ScopeWordHook(CpuState *cpu, uint32_t pc24) {
  (void)pc24;
  const unsigned held = s_buttons;
  const unsigned pressed = held & ~s_prev_buttons;
  s_prev_buttons = held;
  unsigned word = kScopeId;
  /* Fire repeats while held only with the Turbo switch on; Pause is one shot. */
  if ((s_turbo ? held : pressed) & kScopeFire) word |= kScopeFire;
  if (held & kScopeCursor) word |= kScopeCursor;
  if (pressed & kScopePause) word |= kScopePause;
  if (s_turbo) word |= kScopeTurbo;
  if (!s_onscreen) word |= kScopeOffscreen;
  cpu->A = (uint16_t)word;
}

/* The aim-adjustment screen shown after the story is scene 2, a state
 * machine on $7E:1800 (table at $04:826D): 0 waits for the fade-in, 1-7 walk
 * the player through shooting the target, and 8 fades out and starts the
 * mode select by storing $87 in the scene number ($7E:0026). Adjusting does
 * nothing here: shooting the middle of the target would set the offsets
 * ($013B/$013D) to the -65/-38 they already hold. The hook sits on the first
 * instruction of state 0 and hands straight over to the mode select, before
 * anything has faded in. */
enum { kCalibrationState0Pc = 0x8282, kCalibrationState0ExitPc = 0x8293,
       kSceneAddr = 0x0026, kSceneModeSelectStart = 0x87 };

static void CalibrationSkipHook(CpuState *cpu, uint32_t pc24) {
  (void)cpu;
  g_ram[kSceneAddr] = kSceneModeSelectStart;
  interp_bridge_pre_opcode_redirect((pc24 & 0xFF0000) | kCalibrationState0ExitPc);
}

static int CalibrationCodeAsExpected(void) {
  static const uint8_t want[] = {0xAD, 0x02, 0x01, 0xD0, 0x0C, 0xEE, 0x00, 0x18};
  if (!g_snes || !g_snes->cart || !g_snes->cart->rom) return 0;
  const uint32_t at = (0x04u << 15) | (kCalibrationState0Pc & 0x7FFF);   /* LoROM */
  if (at + sizeof(want) > g_snes->cart->romImageSize) return 0;
  for (unsigned i = 0; i < sizeof(want); i++)
    if (g_snes->cart->rom[at + i] != want[i]) return 0;
  return 1;
}

int YsSuperScopeTurbo(void) { return s_turbo; }
void YsSuperScopeSetTurbo(int on) { s_turbo = on != 0; }

void YsSuperScopeFrame(void) {
  if (s_state == 0) {
    const char *off = getenv("YS_SUPERSCOPE");
    s_state = (off && off[0] == '0') ? -1 : 1;
    const char *aim = getenv("YS_SCOPE_AIM");
    if (aim && sscanf(aim, "%d,%d", &s_aim_x, &s_aim_y) == 2) s_pinned = 1;
    const char *aim_at = getenv("YS_SCOPE_AIM_AT");
    if (aim_at) sscanf(aim_at, "%d,%d,%d", &s_aim_at_frame, &s_aim_at_x, &s_aim_at_y);
    const char *pointer = getenv("YS_SCOPE_POINTER");
    if (pointer && pointer[0] == '0') s_show_pointer = 0;
    const char *lead = getenv("YS_SCOPE_LEAD");
    if (lead) sscanf(lead, "%d,%d", &s_h_lead, &s_v_lead);
    if (s_state > 0) {
      int ok = 1;
      for (uint32_t bank = 0x00; bank <= 0x80; bank += 0x80) {
        ok = ok && interp_bridge_add_pre_opcode_hook((bank << 16) | kScopeLatchReadPc, ScopeLatchHook);
        ok = ok && interp_bridge_add_pre_opcode_hook((bank << 16) | kScopeWordStorePc, ScopeWordHook);
        ok = ok && interp_bridge_add_pre_opcode_hook((bank << 16) | kScopeHighXStorePc, ScopeHighXHook);
      }
      const char *cal = getenv("YS_SCOPE_CALIBRATION");
      if (ok && !(cal && cal[0] == '1')) {
        if (CalibrationCodeAsExpected()) {
          for (uint32_t bank = 0x04; bank <= 0x84; bank += 0x80)
            interp_bridge_add_pre_opcode_hook((bank << 16) | kCalibrationState0Pc, CalibrationSkipHook);
        } else {
          fprintf(stderr, "[ys-scope] aim-adjustment screen not as expected; leaving it in\n");
        }
      }
      if (!ok) {
        fprintf(stderr, "[ys-scope] could not attach to the game's Super Scope routine\n");
        s_state = -1;
      }
    }
  }
  if (s_aim_at_frame >= 0 && s_frame++ == s_aim_at_frame) { s_aim_x = s_aim_at_x; s_aim_y = s_aim_at_y; }
  if (s_state > 0) ScopeSample();
}
