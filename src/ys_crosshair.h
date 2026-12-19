#ifndef YS_CROSSHAIR_H
#define YS_CROSSHAIR_H

#include "config.h"

/* The crosshair shown over the game picture where the Super Scope is aimed.
 *
 * It is the mouse pointer, drawn by this file instead of the system's thin
 * crosshair, so the operating system draws it at the screen's own resolution
 * over whatever the presenter shows, and it never appears in screenshots,
 * frame dumps or save-state thumbnails. Settings live in config.ini
 * [YoshisSafari]: CrosshairStyle, CrosshairSize, CrosshairThickness,
 * CrosshairColor, CrosshairOutline and CrosshairOpacity. */

enum {
  kYsCrosshairOff = 0, kYsCrosshairCross = 1, kYsCrosshairCrossDot = 2,
  kYsCrosshairCircleDot = 3, kYsCrosshairDot = 4,
};

/* The [YoshisSafari] bindings for the settings above. */
const SnesConfigBinding *YsCrosshairBindings(int *count);
/* After config.ini is parsed: clamp out-of-range values. */
void YsCrosshairAfterConfig(void);
/* Zero when the player turned the crosshair off. */
int YsCrosshairEnabled(void);
/* Make the pointer the crosshair, sized for a picture `picture_height_px`
 * physical pixels tall (224 game lines). Cheap when nothing changed. */
void YsCrosshairApply(double picture_height_px);

#endif
