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
 * How long the client takes to draw: whole frames of the shipped map (the
 * world, its weather, the windows) through the game's own renderer, with a
 * clock of its own, so every run draws the same. Not a test: nothing fails
 * here. tests/bench/run.sh (make bench) starts it.
 *
 *   bench GAME_FOLDER ASTON_TILES FOREST_TILES DUNGEON_TILES MIRROR_TILES [PICTURE_FOLDER]
 *
 * With PICTURE_FOLDER one frame of each scene is saved there, to lay beside
 * the same frame of another version.
 */
#include "core/compat.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "Common/spell_visuals.h"
#include "app/app.h"
#include "app/client_root.h"
#include "core/client.h"
#include "core/common.h"
#include "game/draw_list.h"
#include "game/layout.h"
#include "game/panel.h"
#include "gfx/gpu_renderer.h"
#include "platform/platform_sdl.h"
#include "platform/socket.h"

namespace {

struct BenchPlatform final : SdlPlatform {
    unsigned now = 5000;
    unsigned int ticks_ms(void) override
    {
        return now;
    }
};

/* the client asks the server about the item under the mouse: nobody answers */
struct BenchSocket final : Socket {
    int init(void) override
    {
        return 0;
    }
    int parse_ip(const char *, uint32_t *) override
    {
        return 0;
    }
    int lookup(const char *, uint32_t *) override
    {
        return 0;
    }
    int connect(uint32_t, int) override
    {
        return 0;
    }
    int send(const void *, int len) override
    {
        return len;
    }
    int recv(void *, int) override
    {
        return again;
    }
    void set_nonblocking(void) override
    {}
    void close(void) override
    {}
    int last_error(void) override
    {
        return 0;
    }
};

struct Scene {
    const char *name;
    int where; /* which of the places of the command line */
    float zoom;
    std::vector<std::pair<int, int>> weather; /* zone effect, percent */
    int spells = 0;                           /* 1: every kind on somebody; else its kind + 1, on one person only */
    float hour = 14.5f;
    int moon = 5;
    bool shut = false;    /* the doors */
    bool carried = false; /* everybody has a light in his hand */
};

const Scene scenes[] = {
        {"town", 0, 1, {}},
        {"town, far", 0, 0.5f, {}},
        {"town, close", 0, 3, {}},
        {"town, spells", 0, 1, {}, 1},
        {"forest", 1, 1, {}},
        {"fog", 1, 1, {{ZE_FOG, 70}}},
        {"storm", 1, 1, {{ZE_FOG, 60}, {ZE_CLOUDS, 80}, {ZE_RAIN, 90}, {ZE_WET, 90}}},
        {"storm, far", 1, 0.5f, {{ZE_FOG, 60}, {ZE_CLOUDS, 80}, {ZE_RAIN, 90}, {ZE_WET, 90}}},
        {"winter", 1, 1, {{ZE_CLOUDS, 60}, {ZE_SNOW, 90}, {ZE_SNOWCOVER, 80}, {ZE_DUST, 50}}},
        {"ash", 1, 1, {{ZE_ASH, 90}}},
        {"morning", 0, 1, {}, false, 7.5f},
        {"evening", 0, 1, {}, false, 20.5f},
        {"night", 0, 1, {}, false, 1},
        {"night, close", 0, 3, {}, false, 1},
        {"night, shut, close", 0, 3, {}, false, 1, 5, true},
        {"noon, close", 0, 3, {}, false, 12},
        {"evening, close", 0, 3, {}, false, 20.5f},
        {"morning, ghosts, close", 0, 3, {}, false, 8.5f},
        {"rain", 0, 1, {{ZE_CLOUDS, 80}, {ZE_RAIN, 60}, {ZE_WET, 70}}},
        {"forest, night", 1, 1, {}, false, 1},
        {"mirror, close", 3, 3, {}, false, 14},
        {"mirror, night, close", 3, 3, {}, false, 1},
        {"door open, close", 2, 3, {}, false, 8.5f},
        {"door shut, close", 2, 3, {}, false, 8.5f, 5, true},
        {"night, spells, close", 0, 3, {}, 1, 1},
        {"dungeon, spells, close", 2, 3, {}, 1, 1},
        {"cast blast, close", 2, 3, {}, SPELL_VISUAL_BLAST + 1, 1},
        {"cast heal, close", 2, 3, {}, SPELL_VISUAL_HEAL + 1, 1},
        {"cast stun, close", 2, 3, {}, SPELL_VISUAL_STUN + 1, 1},
        {"cast recall, close", 2, 3, {}, SPELL_VISUAL_RECALL + 1, 1},
        {"cast bless, close", 2, 3, {}, SPELL_VISUAL_BLESS + 1, 1},
        {"cast enhance, close", 2, 3, {}, SPELL_VISUAL_ENHANCE + 1, 1},
        {"dungeon", 2, 1, {}, false, 1},
        {"dungeon, close", 2, 3, {}, false, 1},
        {"night, carried, close", 0, 3, {}, false, 1, 5, false, true},
        {"dungeon, carried", 2, 1, {}, false, 1, 5, false, true},
};

struct Tile {
    int x, y, floor, foreground, item, roofed, decor, decor_x, decor_y, item_x, item_y, blocks, item_on, light_off,
            light_on, colour, lamps_off, lamps_on, day, door, alpha;
};

std::vector<Tile> read_tiles(const char *file)
{
    std::vector<Tile> all;
    std::ifstream in(file);
    Tile t;
    std::string floor, foreground, item, decor, item_on; /* their sprites' names, "-" = none */
    const auto number = [&](const std::string &name) {
        const int n = name == "-" ? 0 : app().sprites.number_of(name);

        if (!n && name != "-") {
            fprintf(stderr, "bench: %s: there is no sprite %s\n", file, name.c_str());
            exit(1);
        }
        return n;
    };

    while (in >> t.x >> t.y >> floor >> foreground >> item >> t.roofed >> decor >> t.decor_x >> t.decor_y >> t.item_x >>
           t.item_y >> t.blocks >> item_on >> t.light_off >> t.light_on >> t.colour >> t.lamps_off >> t.lamps_on >>
           t.day >> t.door >> t.alpha) {
        t.floor = number(floor), t.foreground = number(foreground), t.item = number(item);
        t.decor = number(decor), t.item_on = number(item_on);
        all.push_back(t);
    }
    if (all.size() != (size_t)TILEX * TILEY) {
        fprintf(stderr, "bench: %s has %zu tiles\n", file, all.size());
        exit(1);
    }
    return all;
}

/* the level the server tells for so much light (light_level, view_sync.cpp) */
unsigned char level_of(int light)
{
    static constexpr int above[] = {64, 52, 40, 32, 28, 24, 20, 16, 14, 12, 10, 8, 6, 4, 2};

    return (unsigned char)(std::find_if(std::begin(above), std::end(above), [&](int a) { return light > a; }) -
                           std::begin(above));
}

/* the server's messages would have left this: the tiles, a crowd of twelve (some walking) and the weather */
void put_up(const Scene &s, const std::vector<Tile> &tiles, int w, int h)
{
    static cmap map[TILEX * TILEY];
    WorldCopy &world = client().world;
    std::array<unsigned char, ZE_KINDS> strength = {};
    int who_x = 0, who_y = 0, who_status = 1; /* who stands before the mirror: WHO="x y status", from the middle tile */

    if (const char *const who = getenv("WHO")) {
        sscanf(who, "%d %d %d", &who_x, &who_y, &who_status);
    }

    client().layout = Layout{};
    layout_modern(w, h);
    client().layout.world_zoom = s.zoom;
    client().screen = ScreenState{};
    client().interp = Interp{};
    client().settings.pdata.show_names = 1;
    world.lights.time = (int)(s.hour * SKY_HOUR);
    world.lights.moon = s.moon;
    world.map = map;
    world.ticker = 0;
    world.ctick = 0;
    world.spell_fx = SpellFx{};
    std::fill(std::begin(world.xmap), std::end(world.xmap), 0u);
    for (int n = 0; n < TILEX * TILEY; n++) {
        cmap &t = map[n];
        const int dx = n % TILEX - TILEX / 2, dy = n / TILEX - TILEY / 2;

        t = cmap{};
        t.x = (unsigned short)tiles[(size_t)n].x;
        t.y = (unsigned short)tiles[(size_t)n].y;
        t.ba_sprite = tiles[(size_t)n].floor;
        t.fg_sprite = tiles[(size_t)n].foreground;
        t.decor = tiles[(size_t)n].decor;
        t.decor_x = (signed char)tiles[(size_t)n].decor_x;
        t.decor_y = (signed char)tiles[(size_t)n].decor_y;
        const Tile &of = tiles[(size_t)n];
        const bool lamps = s.hour < 7 || s.hour > 19; /* they are lit in the evening */

        t.it_sprite = (of.door ? !s.shut : lamps) ? of.item_on : of.item;
        t.it_light = (unsigned char)std::max(0, std::min(250, lamps ? of.light_on : of.light_off));
        t.it_alpha = (unsigned char)of.alpha;
        t.it_light_colour = (unsigned)of.colour;
        t.it_x = (signed char)tiles[(size_t)n].item_x;
        t.it_y = (signed char)tiles[(size_t)n].item_y;
        const int lamp = lamps ? of.lamps_on : of.lamps_off;
        const int day = (int)sky_light(s.hour, world.lights.moon).strength * of.day / 256;

        t.light = level_of(std::max(lamp, day));
        t.lamp = level_of(lamp);
        t.zone = 1;
        t.flags = (tiles[(size_t)n].roofed ? ROOFED : 0) | (tiles[(size_t)n].item ? ISITEM : 0) |
                  (of.blocks && of.foreground ? ISWALL : 0);
        const bool stands =
                s.where == 3 ? dx == who_x && dy == who_y : dx % 5 == 0 && dy % 5 == 0 && abs(dx) <= 10 && abs(dy) <= 5;

        if (stands && !strstr(s.name, "door ")) { /* (nobody stands in the light there) */
            t.ch_nr = t.ch_id = (unsigned short)(n + 1);
            t.ch_sprite = picture(Picture::mercenary_m);
            t.ch_speed = 10;
            t.ch_alpha = strstr(s.name, "ghosts") && dx % 2 ? 100 : 0; /* every second can be seen through */
            t.ch_status = s.where == 3 ? who_status : dx % 2 ? 40 : 1; /* walking right, or standing */
            t.ch_proz = 80;
            t.ch_light = s.carried ? 60 : 0;
            world.names.told(n + 1, "Somebody", t.ch_id);
            if (s.spells == 1 || (s.spells && !dx && !dy)) {
                world.spell_fx.start(n + 1, s.spells > 1 ? s.spells - 1 : 1 + (n % SPELL_VISUAL_SKUA_SUMMON), 0);
            }
        }
    }
    for (const auto &[kind, percent] : s.weather) {
        strength[(size_t)kind] = (unsigned char)percent;
    }
    world.zones.clear();
    world.zones.set(1, strength);
    app().renderer->resize(w, h, 1);
}

double ms_since(std::chrono::steady_clock::time_point from)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
}

/* what a frame takes when nothing else is in the way: the slowest of the best tenth */
double usual(std::vector<double> v)
{
    std::sort(v.begin(), v.end());
    return v[v.size() / 10];
}

void save(GpuRenderer &screen, const std::string &file)
{
    std::vector<unsigned char> rgb;

    if (screen.read_canvas(rgb)) {
        SDL_Surface *s = SDL_CreateSurfaceFrom(screen.width(), screen.height(), SDL_PIXELFORMAT_RGB24, rgb.data(),
                                               screen.width() * 3);
        SDL_SavePNG(s, file.c_str());
        SDL_DestroySurface(s);
    }
}

} // namespace

int main(int argc, char **argv)
{
    static constexpr int FRAME_MS = 11, TICK_MS = 55;
    static constexpr int sizes[][2] = {{1920, 1080}, {2560, 1080}};
    const bool software = getenv("SOFTWARE") && *getenv("SOFTWARE"); /* (a tenth of a second a frame and more) */
    const int frames = getenv("FRAMES") ? atoi(getenv("FRAMES")) : software ? 20 : 180;
    char why[1024];

    if (argc < 6) {
        fprintf(stderr, "bench: tests/bench/run.sh starts this\n");
        return 2;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "bench: %s\n", SDL_GetError());
        return 1;
    }
    BenchPlatform platform;
    BenchSocket socket;
    GpuRenderer screen;
    const int picture_at = getenv("AT") ? atoi(getenv("AT")) : 18; /* the frame that is saved */
    const char *const only = getenv("ONLY");                       /* the scenes with this in their name */

    app().platform = &platform;
    if (std::string err; !app().sprites.load_counted(std::string(argv[1]) + "/sprites", err)) {
        fprintf(stderr, "bench: %s\n", err.c_str());
        return 1;
    }
    client().forms.read(app().sprites);
    const std::vector<Tile> town = read_tiles(argv[2]), forest = read_tiles(argv[3]), dungeon = read_tiles(argv[4]),
                            mirror = read_tiles(argv[5]);
    const std::vector<Tile> *const places[] = {&town, &forest, &dungeon, &mirror};
    app().renderer = &screen;
    app().socket = &socket;
    app().init_done = 1;
    platform.window_create();
    if (const int code = screen.init(1920, 1080)) {
        screen.init_failure_text(code, why, sizeof why);
        fprintf(stderr, "bench: %s\n", why);
        return 1;
    }
    screen.present_frames(false); /* no waiting for the display */
    for (int n = 0; n < XLL; n++) {
        client().chat.add("Someone says: this is a line of the chat that is long enough to be cut in two pieces of it.",
                          (char)(n % 4));
    }
    printf("milliseconds, the best tenth of %d frames; fresh = build after a tick, with the light worked out again; "
           "first = "
           "the first frame, its pictures still to be loaded\n",
           frames);
    printf("%-24s %7s %7s %7s %7s %7s %7s %7s %8s\n", "scene", "tick", "build", "fresh", "flip", "gpu", "first",
           "draws", "vertices");
    for (const auto &size : sizes) {
        if (software && size[0] != sizes[0][0]) {
            break;
        }
        for (const Scene &s : scenes) {
            if (only && *only && !strstr(s.name, only)) {
                continue;
            }
            std::vector<double> tick, build, fresh, flip, gpu;
            GpuRenderer::Cost cost;
            double first = 0;

            platform.now = 5000;
            screen.fresh_weather();
            put_up(s, *places[s.where], size[0], size[1]);
            screen.wait();
            for (int f = 0; f < frames; f++) {
                const bool ticks = f % (TICK_MS / FRAME_MS) == 0;

                if (ticks) {
                    const auto t = std::chrono::steady_clock::now();

                    client().world.ctick = (client().world.ctick + 1) % 20;
                    client().world.tick();
                    client().interp.advance(client().world.map);
                    tick.push_back(ms_since(t));
                }
                platform.now += FRAME_MS;
                client().screen.interp_f = (float)(f % (TICK_MS / FRAME_MS)) / (float)(TICK_MS / FRAME_MS);
                const auto t0 = std::chrono::steady_clock::now();
                draw_frame(true);
                (ticks ? fresh : build).push_back(ms_since(t0));
                const auto t1 = std::chrono::steady_clock::now();
                screen.flip();
                flip.push_back(ms_since(t1));
                const auto t2 = std::chrono::steady_clock::now();
                screen.wait();
                gpu.push_back(ms_since(t2));
                cost.draws = std::max(cost.draws, screen.cost().draws);
                cost.vertices = std::max(cost.vertices, screen.cost().vertices);
                if (!f) {
                    first = ms_since(t0);
                }
                if (f == picture_at && argc > 6) {
                    std::string file = s.name;

                    std::replace(file.begin(), file.end(), ' ', '-');
                    file.erase(std::remove(file.begin(), file.end(), ','), file.end());
                    save(screen, std::string(argv[6]) + "/" + std::to_string(size[0]) + "-" + file + ".png");
                }
            }
            printf("%-24s %7.3f %7.3f %7.3f %7.3f %7.3f %7.1f %7zu %8zu\n",
                   (std::to_string(size[0]) + " " + s.name).c_str(), usual(tick), usual(build), usual(fresh),
                   usual(flip), usual(gpu), first, cost.draws, cost.vertices);
            fflush(stdout);
        }
    }
    client().world.map = nullptr;
    screen.deinit();
    SDL_Quit();
    return 0;
}
