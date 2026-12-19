/* Widescreen for Yoshi's Safari: settings and the per-frame policy. */
#include "ys_widescreen.h"

#include <stdio.h>
#include <stdlib.h>

#include "config.h"
#include "host_main.h"
#include "widescreen.h"
#include "widescreen_mod.h"
#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "snes/dma.h"
#include "snes/interp_bridge.h"
#include "snes/ppu.h"
#include "cpu_state.h"
#include "snes/snes.h"

enum { kYsAspectUnset = -1 };
static int s_aspect = kYsAspectUnset;
static int s_hud_anchored = 1;

static const SnesConfigBinding kBindings[] = {
  {"YoshisSafari", "WidescreenAspect", SNES_CONFIG_INT, &s_aspect, 0, NULL, NULL},
  {"YoshisSafari", "WidescreenHudAnchored", SNES_CONFIG_INT, &s_hud_anchored, 0, NULL, NULL},
};

const SnesConfigBinding *YsWidescreenBindings(int *count) {
  *count = (int)(sizeof(kBindings) / sizeof(kBindings[0]));
  return kBindings;
}

static void ws_get(void *ctx, SnesWidescreenSettings *out) {
  (void)ctx;
  out->enabled = g_config.widescreen ? 1 : 0;
  out->aspect = s_aspect;
  out->hud_anchored = s_hud_anchored;
}

static int ws_apply(void *ctx, const SnesWidescreenSettings *s) {
  (void)ctx;
  g_config.widescreen = s->enabled != 0;
  s_aspect = (s->aspect >= SNES_WIDESCREEN_FIT && s->aspect <= SNES_WIDESCREEN_32_9)
      ? s->aspect : SNES_WIDESCREEN_FIT;
  s_hud_anchored = s->hud_anchored != 0;
  return 1;
}

static int ws_save(void *ctx) {
  (void)ctx;
  snesrecomp_desktop_set_widescreen(g_config.widescreen);
  return 1;
}

static const SnesWidescreenMod kMod = {
  .package_id = "yoshissafari.widescreen",
  .feature_id = "widescreen",
  .context = NULL,
  .hud_option = 0,
  .get = ws_get,
  .apply = ws_apply,
  .save = ws_save,
  .last_error = NULL,
};

const struct SnesWidescreenMod *YsWidescreenMod(void) { return &kMod; }

void YsWidescreenGetSettings(int *enabled, int *aspect) {
  SnesWidescreenSettings s;
  ws_get(NULL, &s);
  *enabled = s.enabled;
  *aspect = s.aspect;
}

void YsWidescreenSetSettings(int enabled, int aspect) {
  SnesWidescreenSettings s;
  ws_get(NULL, &s);
  s.enabled = enabled;
  s.aspect = aspect;
  ws_apply(NULL, &s);
  ws_save(NULL);
}

void YsWidescreenAfterConfig(void) {
  /* A config.ini this game has never saved starts at 4:3. */
  if (!ConfigHasWidescreen() || s_aspect == kYsAspectUnset)
    g_config.widescreen = false;
  if (s_aspect == kYsAspectUnset) s_aspect = SNES_WIDESCREEN_FIT;
}

void YsWidescreenPrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h) {
  SnesWidescreenSettings s;
  ws_get(NULL, &s);
  *frame_h = 224;
  *frame_w = SnesWidescreenFrameWidth(&s, drawable_w, drawable_h, 256, 224,
                                      256 + 2 * kPpuMaxFrameExtra);
  int pinned = PpuWsExtraOverride();
  if (s.enabled && pinned >= 0) *frame_w = 256 + 2 * pinned;
}

/* The levels draw the ground in Mode 7, switched on by HDMA at the horizon.
 * A Mode 7 plane is a projection, so the PPU can carry each scanline past
 * the 256 columns and the extra view is what the game's own maths puts
 * there; the sky above it is a wrapping panorama. Every other screen (title,
 * story, menus, map) is a fixed 256-pixel layout whose tilemap would simply
 * repeat in the margins, so those stay 4:3 with black side bars.
 *
 * The gate is the game's own scene number ($7E:0026: 4 title, $1E story,
 * 2 mode select, 5 level) together with the PPU's background mode as the
 * frame ends, which is the mode of the bottom of the picture. The world map
 * is also Mode 7 but is a flat picture with nothing beyond its edges, so
 * the scene number is what keeps it 4:3. */
enum { kYsSceneAddr = 0x0026, kYsSceneLevel = 5 };
static int s_wide_now;

int YsWidescreenMargin(void) { return s_wide_now ? g_ws_extra : 0; }
int YsWidescreenFrameExtra(void) { return g_ws_active ? g_ws_extra : 0; }

/* Sprites in the margins.
 *
 * The level's sprite routine ($03:8388) places each piece of an object at
 * base ($B1/$B2, 16 bits) plus a signed byte, and throws away pieces that
 * land right of column 255 or more than 16 columns left of column 0. It
 * stores the low byte of the position at one of twelve STA $1200,X (six
 * for normal objects, six for mirrored ones) and then decides. The hook on
 * each store works the position out in full, keeps the piece when it lies
 * in the wide view, and continues at the routine's own "kept" or "dropped"
 * exit. The full position is also handed to the PPU, because the sprite
 * table only holds nine bits of it.
 *
 * Objects themselves are discarded when their projected centre is more
 * than 64 columns outside the picture ($01:838C: keep -64 <= x < 320). The
 * hook there keeps them while they are within 64 columns of the wide view.
 *
 * A shot starts at the aim point on screen and is then given a place in the
 * level by the routine at $00:A926, which asks twice whether the point is
 * left or right of the middle of the picture (CMP #$0080) and treats the
 * position as unsigned, so a point left of column 0 counts as far to the
 * right and the shot is lost. The two hooks answer "left" for those.
 *
 * YS_WS_SPRITES=0 leaves the sprites and objects as the game has them;
 * YS_WS_SHOTS=0 the shots. */
enum {
  kYsOamBuffer = 0x1200,
  kYsPieceKeepPc = 0x038441, kYsPieceDropPc = 0x0384A4,
  kYsPieceKeepMirrorPc = 0x038561, kYsPieceDropMirrorPc = 0x0385C7,
  kYsProjTestPc = 0x01838C, kYsProjKeepPc = 0x018396,
  kYsObjectReach = 64,
  kYsShotSideTestPc = 0x00A93F, kYsShotLeftPc = 0x00A944,
  kYsShotSideTest2Pc = 0x00A959, kYsShotLeft2Pc = 0x00A95E,
};
/* add = the store follows ADC $B1 (offset >= 0); otherwise SBC $93. */
static const struct { uint16_t pc; uint8_t add, mirror; } kYsPieceStores[] = {
  {0x83CA, 1, 0}, {0x83DE, 0, 0}, {0x83F9, 1, 0}, {0x840D, 0, 0}, {0x841F, 1, 0}, {0x8437, 0, 0},
  {0x84E5, 1, 1}, {0x84F9, 0, 1}, {0x8518, 1, 1}, {0x852C, 0, 1}, {0x8540, 1, 1}, {0x8558, 0, 1},
};
static int s_sprite_state;          /* 0 unchecked, 1 hooked, -1 off */
static int s_sprite_m;
static int s_shot_state, s_shot_m;
static int16_t s_oam_full_x[128];
static uint8_t s_oam_full_x_set[128];

static void YsPieceStoreHook(CpuState *cpu, uint32_t pc24) {
  if (s_sprite_m <= 0 || cpu->D != 0) return;
  int k = -1;
  for (int i = 0; i < (int)(sizeof(kYsPieceStores) / sizeof(kYsPieceStores[0])); i++)
    if (kYsPieceStores[i].pc == (pc24 & 0xFFFF)) k = i;
  const unsigned at = cpu->X;
  if (k < 0 || at >= 0x200 || (at & 3)) return;
  const int base = (int16_t)(g_ram[0xB1] | g_ram[0xB2] << 8);
  const int low = cpu->A & 0xFF;
  const int off = kYsPieceStores[k].add ? ((low - base) & 0xFF) : -(int)g_ram[0x93];
  const int x = base + off;
  const uint32_t bank = pc24 & 0xFF0000;
  g_ram[kYsOamBuffer + at] = (uint8_t)low;
  if (x >= -(s_sprite_m + kYsObjectReach) && x < 256 + s_sprite_m) {
    g_ram[0x9B] = (x & 0x100) ? 2 : 0;
    s_oam_full_x[at >> 2] = (int16_t)x;
    s_oam_full_x_set[at >> 2] = 1;
    interp_bridge_pre_opcode_redirect(bank | (kYsPieceStores[k].mirror ? (kYsPieceKeepMirrorPc & 0xFFFF)
                                                                      : (kYsPieceKeepPc & 0xFFFF)));
  } else {
    g_ram[0x95]--;
    interp_bridge_pre_opcode_redirect(bank | (kYsPieceStores[k].mirror ? (kYsPieceDropMirrorPc & 0xFFFF)
                                                                      : (kYsPieceDropPc & 0xFFFF)));
  }
}

static void YsOamUploadHook(uint8_t bank, uint16_t y_addr, uint8_t slot) {
  if (s_sprite_m <= 0 || !g_ppu || slot >= 128 || !s_oam_full_x_set[slot]) return;
  if ((bank & 0x7F) != 0x00 && bank != 0x7E) return;
  if (y_addr != kYsOamBuffer + 4 * slot + 1) return;
  PpuWsSetOamFullX(g_ppu, slot, s_oam_full_x[slot]);
}

static void YsProjTestHook(CpuState *cpu, uint32_t pc24) {
  if (s_sprite_m <= 0) return;
  const int x = (int16_t)cpu->A;
  const int reach = s_sprite_m + kYsObjectReach;
  if (x >= -reach && x < 256 + reach)
    interp_bridge_pre_opcode_redirect((pc24 & 0xFF0000) | (kYsProjKeepPc & 0xFFFF));
}

static void YsShotSideHook(CpuState *cpu, uint32_t pc24) {
  if (s_shot_m <= 0 || (int16_t)cpu->A >= 0) return;
  const uint16_t to = (pc24 & 0xFFFF) == (kYsShotSideTestPc & 0xFFFF) ? (kYsShotLeftPc & 0xFFFF)
                                                                     : (kYsShotLeft2Pc & 0xFFFF);
  interp_bridge_pre_opcode_redirect((pc24 & 0xFF0000) | to);
}

static int YsRomIs(uint32_t pc24, const uint8_t *want, int n) {
  /* LoROM: each bank's upper half is the next 32 KB of the image. */
  if (!g_snes || !g_snes->cart || !g_snes->cart->rom) return 0;
  const uint32_t at = ((pc24 >> 16) & 0x7F) << 15 | (pc24 & 0x7FFF);
  if (at + (uint32_t)n > g_snes->cart->romImageSize) return 0;
  for (int i = 0; i < n; i++)
    if (g_snes->cart->rom[at + i] != want[i]) return 0;
  return 1;
}

static void YsApplySprites(int margin) {
  if (s_sprite_state == 0) {
    const char *off = getenv("YS_WS_SPRITES");
    int ok = !(off && off[0] == '0');
    static const uint8_t kStore[] = {0x9D, 0x00, 0x12};
    static const uint8_t kProj[] = {0xC9, 0xC0, 0xFF, 0xB0, 0x05, 0xC9, 0x40, 0x01};
    for (int i = 0; ok && i < (int)(sizeof(kYsPieceStores) / sizeof(kYsPieceStores[0])); i++)
      ok = YsRomIs(0x830000u | kYsPieceStores[i].pc, kStore, 3);
    ok = ok && YsRomIs(0x810000u | (kYsProjTestPc & 0xFFFF), kProj, 8);
    if (ok) {
      for (uint32_t hi = 0; hi <= 0x800000; hi += 0x800000) {
        for (int i = 0; i < (int)(sizeof(kYsPieceStores) / sizeof(kYsPieceStores[0])); i++)
          ok = ok && interp_bridge_add_pre_opcode_hook(hi | 0x030000u | kYsPieceStores[i].pc, YsPieceStoreHook);
        ok = ok && interp_bridge_add_pre_opcode_hook(hi | kYsProjTestPc, YsProjTestHook);
      }
      if (ok) dma_set_oam_xy_notify_hook(YsOamUploadHook);
    } else if (!(off && off[0] == '0')) {
      fprintf(stderr, "[ys-ws] sprite code not as expected; sprites stay inside the 4:3 picture\n");
    }
    s_sprite_state = ok ? 1 : -1;
  }
  s_sprite_m = s_sprite_state > 0 ? margin : 0;
  if (s_sprite_state > 0 && g_ppu) PpuWsEnableOamFullX(g_ppu, s_sprite_m > 0);
  if (s_sprite_m <= 0)
    for (int i = 0; i < 128; i++) s_oam_full_x_set[i] = 0;
  if (s_shot_state == 0) {
    const char *off = getenv("YS_WS_SHOTS");
    static const uint8_t kSide[] = {0xC9, 0x80, 0x00, 0xB0};
    int ok = !(off && off[0] == '0') && YsRomIs(0x800000u | kYsShotSideTestPc, kSide, 4) &&
             YsRomIs(0x800000u | kYsShotSideTest2Pc, kSide, 4);
    for (uint32_t hi = 0; ok && hi <= 0x800000; hi += 0x800000)
      ok = interp_bridge_add_pre_opcode_hook(hi | kYsShotSideTestPc, YsShotSideHook) &&
           interp_bridge_add_pre_opcode_hook(hi | kYsShotSideTest2Pc, YsShotSideHook);
    s_shot_state = ok ? 1 : -1;
  }
  s_shot_m = s_shot_state > 0 ? margin : 0;
}

void YsWidescreenApplyFramePolicy(void) {
  s_wide_now = 0;
  if (!g_ws_active || !g_ppu || !g_snes) return;
  s_wide_now = g_ram[kYsSceneAddr] == kYsSceneLevel && (g_ppu->bgmode & 7) == 7;
  const int m = s_wide_now ? g_ws_extra : 0;
  PpuSetExtraSideSpace(g_ppu, m, m, 0);
  if (m > 0 || s_sprite_state != 0) YsApplySprites(m);
}
