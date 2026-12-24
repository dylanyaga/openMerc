/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/options.h"

#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include "app/desk.h"

namespace {

bool two_numbers(const char *text, int &x, int &y)
{
    return sscanf(text, "%d,%d", &x, &y) == 2;
}

/* the workspace the options belong to when none is named */
Workspace workspace_for(const Options &o)
{
    return o.area >= 0 || o.areas                                ? Workspace::Areas
           : o.layer == "flags" || o.overlay || o.flag_mask != 0 ? Workspace::Flags
           : o.zones                                             ? Workspace::Zones
           : o.tool == "item"                                    ? Workspace::Items
                                                                 : Workspace::Terrain;
}

} // namespace

void usage()
{
    fprintf(stderr, "usage: openmerc-studio [--content DIR] [--gfx DIR] [--at X,Y] [--zoom Z]\n"
                    "                       [--screenshot FILE.png]\n"
                    "  --content DIR  the server's content folder (default: Server/content of this checkout)\n"
                    "  --gfx DIR      the sprites, NNNNN.png (default: Resources/Graphics)\n"
                    "  --server PROGRAM --world DIR  whose players the Players workspace shows\n");
}

std::string find_folder(const char *relative_to_program, const char *relative_to_cwd)
{
    namespace fs = std::filesystem;
    const char *base = SDL_GetBasePath();
    const std::string candidates[] = {std::string(base ? base : "") + relative_to_program, relative_to_cwd};

    for (const std::string &c : candidates) {
        std::error_code ec;

        if (fs::is_directory(c, ec)) {
            return fs::weakly_canonical(c, ec).string();
        }
    }
    return candidates[0];
}

bool parse_options(int argc, char **argv, Options &o)
{
    const std::map<std::string, bool *> switches = {
            {"--demo-right", &o.click_right},
            {"--overlay", &o.overlay},
            {"--zones", &o.zones},
            {"--areas", &o.areas},
            {"--light", &o.light},
            {"--transparent", &o.transparent},
            {"--hide-walls", &o.hide_walls},
            {"--grid", &o.grid},
    };
    const std::map<std::string, std::string *> texts = {
            {"--server", &o.server}, {"--world", &o.world},           {"--content", &o.content},
            {"--gfx", &o.gfx},       {"--screenshot", &o.screenshot}, {"--workspace", &o.workspace},
            {"--tool", &o.tool},     {"--layer", &o.layer},
    };
    const std::map<std::string, int *> numbers = {{"--player", &o.player},
                                                  {"--sprite", &o.brush_sprite},
                                                  {"--size", &o.brush_size},
                                                  {"--area", &o.area},
                                                  {"--zone", &o.zone}};

    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];

        if (switches.count(a)) {
            *switches.at(a) = true;
            continue;
        }
        if (++i >= argc) { /* the rest take a value */
            return false;
        }
        const char *value = argv[i];

        if (texts.count(a)) {
            *texts.at(a) = value;
        } else if (numbers.count(a)) {
            *numbers.at(a) = atoi(value);
        } else if (a == "--zoom") {
            o.zoom = atof(value);
        } else if (a == "--flags") {
            o.flag_mask = (unsigned)strtoul(value, nullptr, 0);
        } else if (a == "--at") {
            if (!two_numbers(value, o.at_x, o.at_y)) {
                return false;
            }
        } else if (a == "--window") {
            if (!two_numbers(value, o.window_w, o.window_h) || o.window_w < 1 || o.window_h < 1) {
                return false;
            }
        } else if (a == "--demo-click") {
            if (!two_numbers(value, o.click_x, o.click_y)) {
                return false;
            }
        } else {
            return false;
        }
    }
    if (o.content.empty()) {
        o.content = find_folder("../../../Server/content", "../Server/content");
    }
    if (o.gfx.empty()) {
        o.gfx = find_folder("../../../../Resources/Graphics", "../../Resources/Graphics");
    }
    return true;
}

bool set_scene(Desk &d, const Options &o, std::string &err)
{
    Workspace start = workspace_for(o);

    if (!o.workspace.empty() && !workspace_named(o.workspace, start)) {
        err = "no workspace named " + o.workspace;
        return false;
    }
    d.picks.areas.selected = o.area;
    if (!o.server.empty()) {
        d.server.program = o.server;
    }
    if (!o.world.empty()) {
        d.server.world = o.world;
    }
    if (o.player) {
        choose_player(d.players, d.server, o.player);
    }
    d.view.options.grid = o.grid;
    d.view.options.hide_walls = o.hide_walls;
    d.view.options.light_radius = o.light;
    d.view.options.transparent_walls |= o.transparent;
    d.flags_shown = o.flag_mask | (o.overlay ? 1u : 0);
    d.view.camera.zoom = o.zoom;
    if (o.at_x >= 0) {
        d.view.centre_on(o.at_x, o.at_y);
    }
    d.enter(start);
    if (!o.tool.empty()) {
        Brush &b = d.editor.brush;

        b.zone = o.zone;
        d.set_world_layer(o.layer == "decoration"                                                  ? WorldLayer::Decor
                          : o.layer == "foreground" || o.layer == "fsprite" || o.layer == "object" ? WorldLayer::Fsprite
                                                                                                   : WorldLayer::Floor);
        b.tool = workspace_tool(start, o.tool == "pencil" ? Tool::Pencil : o.tool == "item" ? Tool::Item : Tool::Rect);
        if (o.brush_sprite >= 0) {
            b.sprite = o.brush_sprite;
        }
        b.size = o.brush_size;
    }
    return true;
}
