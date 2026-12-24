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

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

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

void loop(Window &app, SDL_Window *window, SDL_Renderer *renderer, const std::string &screenshot)
{
    Uint64 last = SDL_GetTicksNS();
    std::string title;

    for (int frames = 0; app.running; frames++) {
        SDL_Event e;

        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL3_ProcessEvent(&e);
            if (e.type == SDL_EVENT_QUIT) {
                app.quit();
            }
        }
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        const Uint64 now = SDL_GetTicksNS();

        app.frame((double)(now - last) / 1e9);
        last = now;

        const std::string wanted = std::string("openMerc Sprite Studio") + (app.document.dirty() ? " *" : "");

        if (title != wanted) {
            title = wanted;
            SDL_SetWindowTitle(window, title.c_str());
        }
        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 18, 18, 24, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        if (!screenshot.empty() && frames >= 6) {
            save_screen(renderer, screenshot);
            app.running = false;
        }
        SDL_RenderPresent(renderer);
    }
}

} // namespace

int run_window(const WindowOptions &options)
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

    { /* its textures go before the renderer */
        Window app(renderer, options.figures, options.graphics);
        std::string err;

        if (options.motion >= 0) {
            app.stage.motion = options.motion;
        }
        if (app.open(options.open, err) && app.compare_with(options.compare, err)) {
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
