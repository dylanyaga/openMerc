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
#include "Common/ui_frame.h"
#include "Common/ui_window.h"
#include "app/desk.h"
#include "app/options.h"
#include "app/project.h"
#include "app/project_folders.h"
#include "app/studio.h"
#include "world/content_check.h"

namespace {

constexpr const char *TITLE = "openMerc Studio";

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

/* where the panels' widths and the like are kept; pictures and demo clicks start from the defaults and never write the file */
std::string settings_path(const Options &o)
{
    return o.screenshot.empty() && o.click_x < 0 ? settings_file("Studio") : "";
}

/* those of the command line, else the checkout's own, else those that were named the last time */
Folders find_folders(const Options &o)
{
    const StudioSettings kept = load_settings(settings_path(o));

    return Folders{o.content, o.gfx}.or_else(checkout_folders()).or_else(still_there({kept.content, kept.gfx}));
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

/* frames until the window is closed */
void run(Desk &desk, Studio &studio, const Options &opt)
{
    bool was_dirty = false;
    int frames = 0, ready = 0; /* since the start, and since the overview is there */
    Uint64 last = SDL_GetTicksNS();

    while (studio.running) {
        const bool closed = asked_to_close();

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
            SDL_SetWindowTitle(desk.window, was_dirty ? "openMerc Studio *" : TITLE);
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
        if (!opt.screenshot.empty() && frames >= SETTLED && ready && !desk.server.busy() &&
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
    const bool box = opt.screenshot.empty();
    const Folders known = find_folders(opt);
    Project project;
    std::string err;

    if (known.complete() && !read_project(project, known, err)) {
        return cannot_go_on(TITLE, err, box);
    }
    const UiWindow screen(TITLE, "openmerc-studio", opt.window_w, opt.window_h,
                          opt.screenshot.empty() ? SDL_WINDOW_MAXIMIZED : 0);

    if (!screen.renderer) {
        return cannot_go_on(TITLE, screen.problem, box);
    }
    set_icon(screen.window);
    AskProject question(project, known, screen.window);

    if (!known.complete() && !question.ask.wait(screen.renderer, opt.screenshot)) {
        return box ? 0 : cannot_go_on(TITLE, "No content or no pictures. Name them with --content and --gfx.", false);
    }
    const auto desk = std::make_unique<Desk>(project, screen.window, screen.renderer); /* its textures go first */
    Studio studio(*desk, settings_path(opt));

    if (!known.complete()) {
        studio.remember(known.content.empty() ? project.content : "", known.gfx.empty() ? project.gfx : "");
    }
    desk->icons.load(screen.renderer, icons_folder({project.content, project.gfx}));
    if (!set_scene(*desk, opt, err)) {
        return cannot_go_on(TITLE, err, box);
    }
    desk->greet();
    run(*desk, studio, opt);
    return 0;
}
