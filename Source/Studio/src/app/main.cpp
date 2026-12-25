/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* Studio's start: the command line, the content, the window, and the loop that draws frames until it is closed. */
#include <SDL3/SDL.h>
#include <cstdio>
#include <memory>
#include <string>

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

#include "Common/find_folder.h"
#include "app/desk.h"
#include "app/options.h"
#include "app/project.h"
#include "app/studio.h"
#include "world/content_check.h"

namespace {

int failed(const std::string &why)
{
    fprintf(stderr, "%s\n", why.c_str());
    return 1;
}

/* the window icon: the copy the Makefile puts beside the program */
void set_icon(SDL_Window *window)
{
    const char *dir = SDL_GetBasePath();
    SDL_Surface *icon = dir ? SDL_LoadPNG((std::string(dir) + "openmerc-studio.png").c_str()) : nullptr;

    if (icon) {
        SDL_SetWindowIcon(window, icon);
        SDL_DestroySurface(icon);
    }
}

/* where the panels' widths are kept; pictures and demo clicks start from the defaults and never write the file */
std::string settings_path(const Options &o)
{
    std::string out;

    if (o.screenshot.empty() && o.click_x < 0) {
        if (char *folder = SDL_GetPrefPath("openMerc", "Studio")) {
            out = std::string(folder) + "settings.toml";
            SDL_free(folder);
        }
    }
    return out;
}

/* --demo-click: move, press, release, once the overview is there. `n` counts the frames since. */
void demo_click(const Studio &studio, const Options &o, int n)
{
    if (o.click_x < 0 || n < 3 || n > 5) {
        return;
    }
    const Vec at = studio.tile_on_screen(o.click_x, o.click_y);
    ImGuiIO &io = ImGui::GetIO();

    io.AddMousePosEvent((float)at.x, (float)at.y);
    if (n > 3) {
        io.AddMouseButtonEvent(o.click_right ? ImGuiMouseButton_Right : ImGuiMouseButton_Left, n == 4);
    }
}

void save_picture(SDL_Renderer *renderer, const std::string &path)
{
    if (SDL_Surface *shot = SDL_RenderReadPixels(renderer, nullptr)) {
        SDL_SavePNG(shot, path.c_str());
        SDL_DestroySurface(shot);
        printf("wrote %s\n", path.c_str());
    }
}

/* frames until the window is closed */
void run(Desk &desk, Studio &studio, const Options &opt)
{
    bool was_dirty = false;
    int frames = 0, ready = 0; /* since the start, and since the overview is there */
    Uint64 last = SDL_GetTicksNS();

    while (studio.running) {
        SDL_Event e;
        bool closed = false;

        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL3_ProcessEvent(&e);
            closed |= e.type == SDL_EVENT_QUIT;
        }
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ready += desk.overview.done() && ready < 100;
        demo_click(studio, opt, ready);
        ImGui::NewFrame();
        if (closed) {
            studio.quit();
        }
        const Uint64 now = SDL_GetTicksNS();

        studio.frame((float)(now - last) / 1e9f);
        last = now;
        if (desk.editor.history.dirty() != was_dirty) {
            was_dirty = desk.editor.history.dirty();
            SDL_SetWindowTitle(desk.window, was_dirty ? "openMerc Studio *" : "openMerc Studio");
        }

        ImGui::Render();
        SDL_SetRenderDrawColor(desk.renderer, 18, 18, 24, 255);
        SDL_RenderClear(desk.renderer);
        if (studio.on_map()) {
            const SDL_FRect area = studio.map_area();
            const SDL_Rect clip = {(int)area.x, (int)area.y, (int)area.w, (int)area.h};

            SDL_SetRenderClipRect(desk.renderer, &clip);
            desk.view.draw(desk.renderer, area);
            SDL_SetRenderClipRect(desk.renderer, nullptr);
        }
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), desk.renderer);
        frames++;
        if (!opt.screenshot.empty() && frames >= 6 && ready && !desk.server.busy() &&
            (opt.click_x < 0 || ready >= 12)) {
            save_picture(desk.renderer, opt.screenshot);
            studio.running = false;
        }
        SDL_RenderPresent(desk.renderer);
    }
}

} // namespace

int main(int argc, char **argv)
{
    Options opt;

    if (!parse_options(argc, argv, opt)) {
        usage();
        return 2;
    }
    Project project;
    std::string err;

    project.content = opt.content;
    project.gfx = opt.gfx;
    printf("loading %s ...\n", opt.content.c_str());
    if (!project.load(err)) {
        return failed(err);
    }
    for (const std::string &w : project.warnings) {
        fprintf(stderr, "warning: %s\n", w.c_str());
    }
    printf("%d map chunks, %zu placed items, %zu zones in %.2f s; %d sprite files\n", project.map.chunk_files,
           project.map.items.size(), project.map.zones.size(), project.map.load_seconds, project.files.count());

    /* before SDL_Init: the app id the desktop matches to openmerc-studio.desktop (its name and icon) */
    SDL_SetAppMetadata("openMerc Studio", "0.1", "openmerc-studio");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return failed(std::string("SDL: ") + SDL_GetError());
    }
    /* hidden until the renderer exists: making it rebuilds the window, and GNOME's dock drops the icon of a
       launcher's app whose window is rebuilt on screen */
    SDL_Window *window = SDL_CreateWindow("openMerc Studio", opt.window_w, opt.window_h,
                                          SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                                                  (opt.screenshot.empty() ? SDL_WINDOW_MAXIMIZED : 0));
    SDL_Renderer *renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;

    if (!renderer) {
        return failed(std::string("SDL: ") + SDL_GetError());
    }
    SDL_SetRenderVSync(renderer, 1);
    SDL_ShowWindow(window);
    set_icon(window);
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    int status = 0;

    { /* the desk's textures go before the renderer */
        const auto desk = std::make_unique<Desk>(project, window, renderer);
        Studio studio(*desk, settings_path(opt));

        desk->icons.load(renderer, find_folder("../../icons", "icons"));
        if (set_scene(*desk, opt, err)) {
            desk->greet();
            run(*desk, studio, opt);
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
