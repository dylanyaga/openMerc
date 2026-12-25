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

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

#include "app/ask_folder.h"
#include "app/window.h"

namespace {

int failed(const std::string &why)
{
    fprintf(stderr, "%s\n", why.c_str());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "openMerc Sprite Studio", why.c_str(), nullptr);
    return 1;
}

void save_screen(SDL_Renderer *renderer, const std::string &path)
{
    if (SDL_Surface *shot = SDL_RenderReadPixels(renderer, nullptr)) {
        SDL_SavePNG(shot, path.c_str());
        SDL_DestroySurface(shot);
        printf("wrote %s\n", path.c_str());
    }
}

constexpr int SETTLED = 6; /* pictures of the screen until everything is in its place */

/* lets ImGui hear what happened; true if the window is to be closed */
bool asked_to_close()
{
    SDL_Event e;
    bool close = false;

    while (SDL_PollEvent(&e)) {
        ImGui_ImplSDL3_ProcessEvent(&e);
        close = close || e.type == SDL_EVENT_QUIT;
    }
    return close;
}

/* one picture of the screen, of what `contents` draws; saved as a file too if `save_as` names one */
template <class Contents> void show(SDL_Renderer *renderer, const std::string &save_as, const Contents &contents)
{
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    contents();
    ImGui::Render();
    SDL_SetRenderDrawColor(renderer, 18, 18, 24, 255);
    SDL_RenderClear(renderer);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
    if (!save_as.empty()) {
        save_screen(renderer, save_as);
    }
    SDL_RenderPresent(renderer);
}

void loop(Window &app, SDL_Window *window, SDL_Renderer *renderer, const std::string &screenshot)
{
    Uint64 last = SDL_GetTicksNS();
    std::string title;

    for (int frames = 0; app.running; frames++) {
        const bool save = !screenshot.empty() && frames >= SETTLED;

        if (asked_to_close()) {
            app.quit();
        }
        show(renderer, save ? screenshot : "", [&] {
            const Uint64 now = SDL_GetTicksNS();

            app.frame((double)(now - last) / 1e9);
            last = now;
        });
        app.running = app.running && !save;

        const std::string wanted = std::string("openMerc Sprite Studio") + (app.document.dirty() ? " *" : "");

        if (title != wanted) {
            title = wanted;
            SDL_SetWindowTitle(window, title.c_str());
        }
    }
}

/* Asks where the Resources folder is until there is an answer, and remembers it; false if he closes the window instead.
   A screenshot is one of the question. */
bool ask_folder(WindowOptions &options, SDL_Window *window, SDL_Renderer *renderer)
{
    AskFolder ask(window);

    for (int frames = 0; !ask.found; frames++) {
        const bool save = !options.screenshot.empty() && frames >= SETTLED;

        if (asked_to_close() || ask.quit) {
            return false;
        }
        show(renderer, save ? options.screenshot : "", [&ask] { ask.frame(); });
        if (save) {
            return false;
        }
    }
    const std::string settings = settings_file();
    std::string err;

    if (settings.empty() ||
        !remember_folder(settings, std::filesystem::path(ask.found->figures).parent_path().string(), err)) {
        fprintf(stderr, "the folder is not remembered: %s\n", err.c_str()); /* he is asked again */
    }
    if (options.figures.empty()) {
        options.figures = ask.found->figures;
    }
    if (options.graphics.empty()) {
        options.graphics = ask.found->graphics;
    }
    return true;
}

} // namespace

int run_window(WindowOptions options)
{
    SDL_SetAppMetadata("openMerc Sprite Studio", "0.1", "openmerc-sprite-studio");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return failed(std::string("SDL: ") + SDL_GetError());
    }
    SDL_Window *window = SDL_CreateWindow("openMerc Sprite Studio", options.width, options.height,
                                          SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;

    if (!renderer) {
        return failed(std::string("SDL: ") + SDL_GetError());
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_ShowWindow(window);
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    int status = 0;

    if ((options.figures.empty() || options.graphics.empty()) && !ask_folder(options, window, renderer)) {
        status = options.screenshot.empty() ? 0 : 1; /* the picture is not the one that was asked for */
    } else {                                         /* its textures go before the renderer */
        Window app(renderer, options.figures, options.graphics);
        std::string err;

        if (options.motion >= 0) {
            app.stage.motion = options.motion;
        }
        if (app.open(options.open.empty() ? first_character(options.figures) : options.open, err) &&
            app.compare_with(options.compare, err)) {
            loop(app, window, renderer, options.screenshot);
        } else {
            status = failed(err);
        }
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return status;
}
