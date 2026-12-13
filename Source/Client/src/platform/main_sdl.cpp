/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The program's entry on SDL3, for every OS: SDL set up, the OS services
 * made and installed in app() (SdlPlatform, the socket, the system services,
 * the sound, the SoftwareRenderer), then the game (game_main). The screen replay links this too
 * and installs its doubles over them in its own game_main; the fuzzer leaves
 * it out (libFuzzer has its own main).
 */
#include "core/compat.h"
#include <stdio.h>
#include <memory>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "platform/platform_sdl.h"
#include "platform/socket.h"
#include "platform/system.h"
#include "platform/sound.h"
#include "app/app.h"
#include "gfx/software_renderer.h"
#include "gfx/gpu_renderer.h"
#include "core/common.h" /* MNAME */

int main(int argc, char *argv[])
{
    char cmdline[1024]; /* lives while the game runs */
    int n, ret;

    /* Ctrl+C in a terminal ends the program as before (no SDL quit event) */
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
#ifdef _WIN32
    /* window icon: the exe's icon resource (ICON_1 in merc.rc) */
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
#endif
    /* the identifier is the Wayland app ID / X11 window class: it matches
	   openmerc.desktop, so the desktop shows the launcher's name and icon */
    SDL_SetAppMetadata(MNAME, NULL, "openmerc");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

#ifndef _WIN32
    /* the game reads its data relative to the working directory: run from
	   the program's folder so it can be started from anywhere */
    {
        const char *base = SDL_GetBasePath();

        if (base && chdir(base)) {
            fprintf(stderr, "chdir(%s) failed\n", base);
        }
    }
#endif

    /* the game parses a Windows-style command line (-d path, -p port, -t) */
    cmdline[0] = 0;
    for (n = 1; n < argc; n++) {
        if (strlen(cmdline) + strlen(argv[n]) + 2 >= sizeof(cmdline)) {
            break;
        }
        if (n > 1) {
            strcat(cmdline, " ");
        }
        strcat(cmdline, argv[n]);
    }

    /* the OS services the game uses through app() */
    std::unique_ptr<Socket> socket = make_os_socket();
    std::unique_ptr<System> system = make_os_system();
    std::unique_ptr<Sound> sound = make_sdl_sound();
    SdlPlatform platform;
    SoftwareRenderer software;
    GpuRenderer gpu;
    /* the GPU renderer is the default when the full-colour sprites are there (gfx32/) and falls back to the
       software one if it cannot start (game_main); -s asks for software, -g insists on the GPU */
    int use_gpu = SDL_GetPathInfo("gfx32", NULL);

    for (n = 1; n < argc; n++) {
        if (!strcmp(argv[n], "-s")) {
            use_gpu = 0;
        } else if (!strcmp(argv[n], "-g")) {
            use_gpu = 1;
        }
    }

    app().socket = socket.get();
    app().system = system.get();
    app().sound = sound.get();
    app().platform = &platform;
    if (use_gpu) {
        app().renderer = &gpu;
        app().fallback_renderer = &software;
    } else {
        app().renderer = &software;
    }
    ret = game_main(cmdline);
    SDL_Quit();
    return ret;
}
