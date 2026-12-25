/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "Common/ui_frame.h"

#include <cstdio>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

bool asked_to_close()
{
    SDL_Event e;
    bool close = false;

    while (SDL_PollEvent(&e)) {
        ImGui_ImplSDL3_ProcessEvent(&e);
        close |= e.type == SDL_EVENT_QUIT;
    }
    return close;
}

void show_frame(SDL_Renderer *renderer, const std::string &save_as, const std::function<void()> &contents)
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
        save_picture(renderer, save_as);
    }
    SDL_RenderPresent(renderer);
}

void save_picture(SDL_Renderer *renderer, const std::string &path)
{
    if (SDL_Surface *shot = SDL_RenderReadPixels(renderer, nullptr)) {
        SDL_SavePNG(shot, path.c_str());
        SDL_DestroySurface(shot);
        printf("wrote %s\n", path.c_str());
    }
}
