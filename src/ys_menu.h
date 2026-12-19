#ifndef YS_MENU_H
#define YS_MENU_H

#include <stddef.h>
#include <stdint.h>

/* The in-game menu, opened with F1 or Esc, or the controller's Guide button
 * or left-stick click. The game is paused while it is open.
 *
 * Along the top: Save state, Load state, Slot, Reset game, Quit game and
 * Resume. Below that, the Game, Display and Sound tabs, each a list of
 * settings changed with Left and Right. Every change applies at once and is
 * written to config.ini when the menu closes.
 *
 * Opening it on F1 needs F1 free: loading save-state slot 1 moves to
 * Ctrl+F1 (YsMenuAfterConfig rewrites an existing config.ini once). */

union SDL_Event;
struct SnesDesktopPresentSurface;

/* After config.ini is parsed: move loading slot 1 off F1. */
void YsMenuAfterConfig(void);

/* SnesDesktopHostGame hooks. */
int YsMenuHandleEvent(const union SDL_Event *event);
int YsMenuPollPause(int paused);
int YsMenuPresentFrame(const uint8_t *field, int field_width, int field_height,
                       int drawable_width, int drawable_height,
                       struct SnesDesktopPresentSurface *out);

int YsMenuIsOpen(void);

#endif
