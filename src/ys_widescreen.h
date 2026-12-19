#ifndef YS_WIDESCREEN_H
#define YS_WIDESCREEN_H

struct SnesWidescreenMod;
struct SnesConfigBinding;

/* The [YoshisSafari] widescreen settings, for registering before the host
 * parses config.ini (src/main.c registers every title setting at once). */
const struct SnesConfigBinding *YsWidescreenBindings(int *count);
const struct SnesWidescreenMod *YsWidescreenMod(void);
/* For the in-game menu: on/off and the aspect (SNES_WIDESCREEN_FIT..32_9).
 * Setting applies from the next frame and is written to config.ini. */
void YsWidescreenGetSettings(int *enabled, int *aspect);
void YsWidescreenSetSettings(int enabled, int aspect);
void YsWidescreenAfterConfig(void);
void YsWidescreenPrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h);
/* Per frame, before the PPU draws: which screens get the wide view. */
void YsWidescreenApplyFramePolicy(void);

/* Columns shown beyond each side of the 4:3 picture this frame (0 on 4:3
 * screens), and the columns the presented frame reserves per side. */
int YsWidescreenMargin(void);
int YsWidescreenFrameExtra(void);

#endif
