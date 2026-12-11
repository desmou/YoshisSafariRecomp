#ifndef YS_WIDESCREEN_H
#define YS_WIDESCREEN_H

struct SnesWidescreenMod;

/* Call before the host parses config.ini. */
void YsWidescreenRegisterConfig(void);
const struct SnesWidescreenMod *YsWidescreenMod(void);
void YsWidescreenAfterConfig(void);
void YsWidescreenPrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h);
/* Per frame, before the PPU draws: which screens get the wide view. */
void YsWidescreenApplyFramePolicy(void);

/* Columns shown beyond each side of the 4:3 picture this frame (0 on 4:3
 * screens), and the columns the presented frame reserves per side. */
int YsWidescreenMargin(void);
int YsWidescreenFrameExtra(void);

#endif
