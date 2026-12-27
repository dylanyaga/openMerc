/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The window's loop. */
#include <SDL3/SDL.h>
#include <cstdio>
#include <filesystem>
#include <optional>

#include "Common/ask_folder.h"
#include "Common/find_folder.h"
#include "Common/ui_frame.h"
#include "Common/ui_window.h"
#include "app/window.h"
#include "edit/resources.h"

namespace {

constexpr const char *TITLE = "openMerc Sprite Studio";

void loop(Window &app, SDL_Window *window, SDL_Renderer *renderer, const std::string &screenshot)
{
    Uint64 last = SDL_GetTicksNS();
    std::string title;

    for (int frames = 0; app.running; frames++) {
        const bool save = !screenshot.empty() && frames >= SETTLED;

        if (asked_to_close()) {
            app.quit();
        }
        show_frame(renderer, save ? screenshot : "", [&] {
            const Uint64 now = SDL_GetTicksNS();

            app.frame((double)(now - last) / 1e9);
            last = now;
        });
        app.running = app.running && !save;

        const std::string wanted = std::string(TITLE) + (app.document.dirty() ? " *" : "");

        if (title != wanted) {
            title = wanted;
            SDL_SetWindowTitle(window, title.c_str());
        }
    }
}

/* Asks where the Resources folder is until there is an answer, and remembers it; false if he closes the window instead. */
bool ask_folder(WindowOptions &options, SDL_Window *window, SDL_Renderer *renderer)
{
    std::optional<Resources> found;
    AskFolder ask(window, "Where is the Resources folder?",
                  "Sprite Studio could not find it. It is in the top folder of openMerc and contains the\n"
                  "characters (Figures) and the game's pictures (Graphics). Your choice is remembered.",
                  [&found](const std::string &folder, std::string &err) {
                      found = resources_in(folder, err);
                      return found.has_value();
                  });

    if (!ask.wait(renderer, options.screenshot)) {
        return false;
    }
    const std::string settings = settings_file(SETTINGS);
    std::string err;

    if (settings.empty() ||
        !remember_folder(settings, std::filesystem::path(found->figures).parent_path().string(), err)) {
        fprintf(stderr, "Cannot remember the folder: %s\n", err.c_str()); /* he is asked again */
    }
    if (options.figures.empty()) {
        options.figures = found->figures;
    }
    if (options.graphics.empty()) {
        options.graphics = found->graphics;
    }
    return true;
}

} // namespace

int run_window(WindowOptions options)
{
    const bool box = options.screenshot.empty();
    const UiWindow screen(TITLE, "openmerc-sprite-studio", options.width, options.height);

    if (!screen.renderer) {
        return cannot_go_on(TITLE, screen.problem, box);
    }
    if ((options.figures.empty() || options.graphics.empty()) && !ask_folder(options, screen.window, screen.renderer)) {
        return options.screenshot.empty() ? 0 : 1; /* the picture is not the one that was asked for */
    }
    Window app(screen.renderer, options.figures, options.graphics); /* its textures go before the renderer */
    std::string err;

    if (options.motion >= 0) {
        app.stage.motion = options.motion;
    }
    if (!app.open(options.open.empty() ? first_character(options.figures) : options.open, err) ||
        !app.compare_with(options.compare, err)) {
        return cannot_go_on(TITLE, err, box);
    }
    loop(app, screen.window, screen.renderer, options.screenshot);
    return 0;
}
