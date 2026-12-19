/* The Super Scope crosshair: settings, and the pointer image drawn from them.
 * See ys_crosshair.h. */
#include "ys_crosshair.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "desktop/sdl_compat.h"

enum { kDefaultStyle = kYsCrosshairCrossDot, kDefaultSize = 14, kDefaultThickness = 10,
       kDefaultColor = 0xFF3030, kDefaultOutline = 1, kDefaultOpacity = 100 };

/* Defaults: a red cross with a centre dot and a dark outline, about 14 game
 * pixels across and one game pixel thick. That is roughly 67 by 5 screen
 * pixels on a 1080p screen, against the system crosshair's 1-pixel lines. */
static int s_style = kDefaultStyle;
static int s_size = kDefaultSize;           /* game pixels across */
static int s_thickness = kDefaultThickness; /* tenths of a game pixel */
static unsigned s_color = kDefaultColor;
static int s_outline = kDefaultOutline;
static int s_opacity = kDefaultOpacity;     /* percent */

static int ParseColor(void *data, const char *value) {
  while (*value && isspace((unsigned char)*value)) value++;
  if (*value == '#') value++;
  else if (value[0] == '0' && (value[1] == 'x' || value[1] == 'X')) value += 2;
  char *end;
  const unsigned long v = strtoul(value, &end, 16);
  while (*end && isspace((unsigned char)*end)) end++;
  if (end == value || *end || v > 0xFFFFFFul) return 0;
  *(unsigned *)data = (unsigned)v;
  return 1;
}

static int FormatColor(const void *data, char *out, size_t capacity) {
  const int n = snprintf(out, capacity, "%06X", *(const unsigned *)data & 0xFFFFFFu);
  return n > 0 && (size_t)n < capacity;
}

static const SnesConfigBinding kBindings[] = {
  {"YoshisSafari", "CrosshairStyle", SNES_CONFIG_INT, &s_style, 0, NULL, NULL},
  {"YoshisSafari", "CrosshairSize", SNES_CONFIG_INT, &s_size, 0, NULL, NULL},
  {"YoshisSafari", "CrosshairThickness", SNES_CONFIG_INT, &s_thickness, 0, NULL, NULL},
  {"YoshisSafari", "CrosshairColor", SNES_CONFIG_INT, &s_color, 0, ParseColor, FormatColor},
  {"YoshisSafari", "CrosshairOutline", SNES_CONFIG_INT, &s_outline, 0, NULL, NULL},
  {"YoshisSafari", "CrosshairOpacity", SNES_CONFIG_INT, &s_opacity, 0, NULL, NULL},
};

const SnesConfigBinding *YsCrosshairBindings(int *count) {
  *count = (int)(sizeof(kBindings) / sizeof(kBindings[0]));
  return kBindings;
}

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void YsCrosshairAfterConfig(void) {
  s_style = Clamp(s_style, kYsCrosshairOff, kYsCrosshairDot);
  s_size = Clamp(s_size, 4, 64);
  s_thickness = Clamp(s_thickness, 2, 60);
  s_outline = s_outline != 0;
  s_opacity = Clamp(s_opacity, 10, 100);
}

int YsCrosshairEnabled(void) { return s_style != kYsCrosshairOff; }

int YsCrosshairSetting(int which) {
  switch (which) {
    case kYsCrosshairStyleSetting: return s_style;
    case kYsCrosshairSizeSetting: return s_size;
    case kYsCrosshairThicknessSetting: return s_thickness;
    case kYsCrosshairColorSetting: return (int)s_color;
    case kYsCrosshairOutlineSetting: return s_outline;
    case kYsCrosshairOpacitySetting: return s_opacity;
    default: return 0;
  }
}

int YsCrosshairDefault(int which) {
  static const int kDefaults[kYsCrosshairSettingCount] = {
    kDefaultStyle, kDefaultSize, kDefaultThickness, kDefaultColor, kDefaultOutline,
    kDefaultOpacity,
  };
  return which >= 0 && which < kYsCrosshairSettingCount ? kDefaults[which] : 0;
}

void YsCrosshairSetSetting(int which, int value) {
  switch (which) {
    case kYsCrosshairStyleSetting: s_style = value; break;
    case kYsCrosshairSizeSetting: s_size = value; break;
    case kYsCrosshairThicknessSetting: s_thickness = value; break;
    case kYsCrosshairColorSetting: s_color = (unsigned)value & 0xFFFFFFu; break;
    case kYsCrosshairOutlineSetting: s_outline = value; break;
    case kYsCrosshairOpacitySetting: s_opacity = value; break;
    default: return;
  }
  YsCrosshairAfterConfig();
}

/* The shape, in physical pixels from the hot spot, grown by `g` on every
 * side (g = 0 is the coloured part, g = the outline width is its outline). */
typedef struct Shape { int style; double half_len, half_t, gap, dot, ring; } Shape;

static int Inside(const Shape *s, double x, double y, double g) {
  const double ax = fabs(x), ay = fabs(y), r = sqrt(x * x + y * y);
  const int dot = s->style == kYsCrosshairCrossDot || s->style == kYsCrosshairCircleDot ||
                  s->style == kYsCrosshairDot;
  if (dot && r <= s->dot + g) return 1;
  switch (s->style) {
    case kYsCrosshairCross:
    case kYsCrosshairCrossDot: {
      const double gap = s->style == kYsCrosshairCrossDot ? s->gap - g : 0;
      if (ay <= s->half_t + g && ax <= s->half_len + g && ax >= gap) return 1;
      if (ax <= s->half_t + g && ay <= s->half_len + g && ay >= gap) return 1;
      return 0;
    }
    case kYsCrosshairCircleDot:
      return fabs(r - s->ring) <= s->half_t + g;
    default:
      return 0;
  }
}

static SDL_Cursor *s_cursor;
typedef struct CursorKey { int scale16, style, size, thickness, outline, opacity; unsigned color; } CursorKey;
static CursorKey s_cursor_key;

static SDL_Cursor *BuildCursor(double k) {
  Shape s = {s_style, 0, 0, 0, 0, 0};
  const double t = fmax(1.0, s_thickness * k / 10.0);
  s.half_len = fmax(2.0, s_size * k / 2.0);
  s.half_t = t / 2.0;
  s.gap = fmax(s.half_len * 0.4, t * 1.5);
  s.ring = s.half_len - s.half_t;
  s.dot = s_style == kYsCrosshairDot ? fmax(s.half_len * 0.35, t) : fmax(t * 0.9, 1.2);
  const double o = s_outline ? fmax(1.0, t * 0.4) : 0.0;

  const int c = (int)ceil(s.half_len + o + 2.0), d = 2 * c + 1;
  SDL_Surface *surface = SDL_CreateSurface(d, d, SDL_PIXELFORMAT_ARGB8888);
  if (!surface) return NULL;
  const unsigned cr = (s_color >> 16) & 255, cg = (s_color >> 8) & 255, cb = s_color & 255;
  enum { kSub = 4 };
  for (int py = 0; py < d; py++) {
    uint32_t *row = (uint32_t *)((uint8_t *)surface->pixels + (size_t)py * surface->pitch);
    for (int px = 0; px < d; px++) {
      int fill = 0, all = 0;
      for (int sy = 0; sy < kSub; sy++) for (int sx = 0; sx < kSub; sx++) {
        const double x = px - c + (sx + 0.5) / kSub - 0.5;
        const double y = py - c + (sy + 0.5) / kSub - 0.5;
        if (Inside(&s, x, y, 0)) { fill++; all++; }
        else if (o > 0 && Inside(&s, x, y, o)) all++;
      }
      if (!all) { row[px] = 0; continue; }
      /* Colour where the shape is, near-black where only its outline is. */
      const unsigned a = (unsigned)(255.0 * all / (kSub * kSub) * s_opacity / 100.0 + 0.5);
      const unsigned r = (cr * fill + 16 * (all - fill)) / all;
      const unsigned g = (cg * fill + 16 * (all - fill)) / all;
      const unsigned b = (cb * fill + 16 * (all - fill)) / all;
      row[px] = (a << 24) | (r << 16) | (g << 8) | b;
    }
  }
  SDL_Cursor *cursor = SDL_CreateColorCursor(surface, c, c);
  SDL_DestroySurface(surface);
  fprintf(stderr, "[ys-scope] crosshair: style=%d size=%d thickness=%d color=%06X outline=%d "
          "opacity=%d picture=%.0fpx pointer=%dpx%s\n", s_style, s_size, s_thickness, s_color,
          s_outline, s_opacity, k * 224.0, d, cursor ? "" : " (failed)");
  return cursor;
}

void YsCrosshairApply(double picture_height_px) {
  double k = picture_height_px / 224.0;
  if (!(k > 0)) k = 1;
  if (k > 12) k = 12;
  /* Rebuild only when the picture's size or a setting changes. */
  const CursorKey key = {(int)(k * 16 + 0.5), s_style, s_size, s_thickness, s_outline,
                         s_opacity, s_color};
  if (!s_cursor || memcmp(&key, &s_cursor_key, sizeof(key)) != 0) {
    SDL_Cursor *cursor = BuildCursor(k);
    s_cursor_key = key;
    if (cursor) {
      SDL_SetCursor(cursor);
      if (s_cursor) SDL_DestroyCursor(s_cursor);
      s_cursor = cursor;
    } else if (!s_cursor) {
      static int warned;
      if (!warned++) fprintf(stderr, "[ys-scope] could not make the crosshair pointer: %s\n", SDL_GetError());
      s_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    }
  }
  /* The launcher and menus may set their own pointer; take it back. */
  if (s_cursor && SDL_GetCursor() != s_cursor) SDL_SetCursor(s_cursor);
}
