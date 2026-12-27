/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "Common/ui_window.h"

#include <cstdio>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

UiWindow::UiWindow(const char *title, const char *id, int width, int height, SDL_WindowFlags more_flags)
{
    /* before SDL_Init, or the desktop does not know the app */
    SDL_SetAppMetadata(title, "0.1", id);
    if (SDL_Init(SDL_INIT_VIDEO)) {
        /* hidden until the renderer exists: making it rebuilds the window, and GNOME's dock drops the icon of a
           launcher's app whose window is rebuilt on screen */
        window = SDL_CreateWindow(title, width, height,
                                  SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                                      more_flags);
        renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    }
    if (!renderer) {
        problem = std::string("Cannot open the window: ") + SDL_GetError();
        return;
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_ShowWindow(window);
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);
}

UiWindow::~UiWindow()
{
    if (renderer) {
        ImGui_ImplSDLRenderer3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        SDL_DestroyRenderer(renderer);
    }
    if (window) {
        SDL_DestroyWindow(window);
    }
    SDL_Quit();
}

int cannot_go_on(const char *title, const std::string &why, bool box)
{
    fprintf(stderr, "%s\n", why.c_str());
    if (box) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, why.c_str(), nullptr);
    }
    return 1;
}
