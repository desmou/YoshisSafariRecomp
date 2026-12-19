/*
 * Yoshi's Safari — desktop host shim.
 *
 * Identity and hooks, nothing else. The host itself is the framework's
 * (snesrecomp/runner/src/desktop/host_main.h): the pre-boot launcher, ROM
 * resolution and digest checks, config.ini and keybinds.ini, the window and
 * the SDL / OpenGL presenters, audio, gamepads, the in-game save-state
 * browser and rewind filmstrip, the OSD, the pacing clock, crash handlers and
 * the post-mortem report, mod packages, Generate & rebuild, and the netplay
 * barrier when the project is built with it. A fix there reaches this
 * project on a submodule pull; nothing in this file needs to change for it.
 *
 * This file used to BE the host -- a ~700-line copy made at scaffold time --
 * so every project scaffolded before a fix kept the bug. Two ports of the
 * same game, a week apart, had different hosts.
 *
 * Nothing here ever ships a ROM. The player supplies one; the host makes
 * that easy (launcher, then positional argument, then a copy beside the
 * executable, then the rom.cfg cache, then a file picker) and checks what it
 * is handed against the digests in rom_identity.txt.
 *
 * Grow this file only with what is specific to THIS title: a custom
 * presenter (prepare_frame / draw_frame), an SPC player, a pacing rule
 * (keep_pacing_debt), a Mods provider. See SnesDesktopHostGame for the
 * complete list of hooks and what each is for.
 */

#include "host_main.h"
#include "game_rtl.h"
#include "ys_crosshair.h"
#include "ys_menu.h"
#include "ys_widescreen.h"
#include "snesrecomp_rom_identity.h"  /* generated from rom_identity.txt */

#ifndef __ANDROID__
#define SDL_MAIN_HANDLED 1
#endif
#include "desktop/sdl_compat.h"
#ifdef __ANDROID__
/* SDLActivity loads libmain.so and dlsyms its SDL_main. */
#define main SDL_main
#endif

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

/* The title's own config.ini settings: widescreen and the crosshair. The host
 * takes one table, so the two are joined here. */
static SnesConfigBinding s_title_bindings[16];

static void YsRegisterConfig(void) {
  int n = 0, count;
  const SnesConfigBinding *parts[2];
  int counts[2];
  parts[0] = YsWidescreenBindings(&counts[0]);
  parts[1] = YsCrosshairBindings(&counts[1]);
  for (int p = 0; p < 2; p++)
    for (int i = 0; i < counts[p]; i++)
      if (n < (int)(sizeof(s_title_bindings) / sizeof(s_title_bindings[0])))
        s_title_bindings[n++] = parts[p][i];
  count = n;
  ConfigSetBindings(s_title_bindings, count);
}

static void YsAfterConfig(void) {
  YsWidescreenAfterConfig();
  YsCrosshairAfterConfig();
  YsMenuAfterConfig();
}

static const SnesDesktopHostGame kGameHost = {
    .display_name        = "Yoshi's Safari",
    .window_title        = "Yoshi's Safari",
    .region              = SNESRECOMP_ROM_REGION,
    .rom_file            = SNESRECOMP_ROM_FILE,
    .expected_sha256_hex = SNESRECOMP_ROM_EXPECTED_SHA256,
    .expected_crc32_hex  = SNESRECOMP_ROM_EXPECTED_CRC32,
    .game_id             = SNESRECOMP_ROM_GAME_ID,
    .build_version       = SNES_GAME_VERSION,
    .game_info           = &kGameInfo,
    .num_players         = 1,
    /* Battery-backed SRAM shows the launcher's SAVES panel. Leave NULL for a
     * title without one. The path is exe-relative. */
    .sram_path           = "saves/save.srm",
    /* Widescreen: the PPU renders genuine extra columns; src/ys_widescreen.c
     * owns the per-frame policy and the Mods-page settings. */
    .native_widescreen   = 1,
    .prepare_frame       = YsWidescreenPrepareFrame,
    .widescreen_mod      = YsWidescreenMod,
    .after_config        = YsAfterConfig,
    /* The in-game menu (src/ys_menu.c): F1 or Esc, or Guide or the left
     * stick's click. It pauses the game and draws itself in its place. */
    .handle_event        = YsMenuHandleEvent,
    .poll_pause          = YsMenuPollPause,
    .present_frame       = YsMenuPresentFrame,
};

#ifndef __ANDROID__
#undef main   /* desktop: keep plain main() even if SDL_main.h remapped it */
#endif
int main(int argc, char **argv)
{
    YsRegisterConfig();
    return snesrecomp_desktop_main(&kGameHost, argc, argv);
}
