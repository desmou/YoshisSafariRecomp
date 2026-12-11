/* Widescreen for Yoshi's Safari: settings and the per-frame policy. */
#include "ys_widescreen.h"

#include <stdlib.h>

#include "config.h"
#include "host_main.h"
#include "widescreen.h"
#include "widescreen_mod.h"
#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "snes/ppu.h"
#include "snes/snes.h"

enum { kYsAspectUnset = -1 };
static int s_aspect = kYsAspectUnset;
static int s_hud_anchored = 1;

static const SnesConfigBinding kBindings[] = {
  {"YoshisSafari", "WidescreenAspect", SNES_CONFIG_INT, &s_aspect, 0, NULL, NULL},
  {"YoshisSafari", "WidescreenHudAnchored", SNES_CONFIG_INT, &s_hud_anchored, 0, NULL, NULL},
};

void YsWidescreenRegisterConfig(void) {
  ConfigSetBindings(kBindings, (int)(sizeof(kBindings) / sizeof(kBindings[0])));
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

void YsWidescreenApplyFramePolicy(void) {
  s_wide_now = 0;
  if (!g_ws_active || !g_ppu || !g_snes) return;
  s_wide_now = g_ram[kYsSceneAddr] == kYsSceneLevel && (g_ppu->bgmode & 7) == 7;
  const int m = s_wide_now ? g_ws_extra : 0;
  PpuSetExtraSideSpace(g_ppu, m, m, 0);
}
