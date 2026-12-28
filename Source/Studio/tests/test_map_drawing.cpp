/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the map's drawing puts on the screen: small pictures of one colour each, and the pixel over a tile's middle. */
#include "open_sprites.h"
#include "village.h"

#include "gfx/sprite_store.h"
#include "view/map_view.h"

namespace {

struct Colour {
    int r = 0, g = 0, b = 0;

    bool operator==(const Colour &) const = default;
};

std::ostream &operator<<(std::ostream &to, const Colour &c)
{
    return to << c.r << "," << c.g << "," << c.b;
}

constexpr Colour NOTHING{18, 18, 24}, GRASS{10, 120, 10}, WALL{200, 30, 30}, LOW{90, 0, 90}, SHIELD{30, 30, 200},
        CHAIR{200, 200, 30}, GUARD{30, 200, 200};

/* sprite numbers */
constexpr int FLOOR = 1008, WALL_SPRITE = 1156, LOW_SPRITE = 1100, SHIELD_SPRITE = 700, CHAIR_SPRITE = 1190,
              GUARD_SPRITE = 3024;

/* An empty map, drawn on paper of 320 x 240 with tile (500, 500) in the middle. Every picture is 32 x 32 of one colour,
   so the last one drawn on a tile is what its middle shows. */
struct Paper {
    static constexpr int AT = 500;

    SpriteFolder folder{"studio-map-drawing"};
    MapData map;
    SDL_Surface *paper = SDL_CreateSurface(320, 240, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(paper);
    SpriteFiles files;
    std::unique_ptr<SpriteStore> store;
    Overview overview;
    std::unique_ptr<MapView> view;

    Paper()
    {
        std::string err;

        picture(FLOOR, GRASS);
        picture(WALL_SPRITE, WALL, "scenery/walls/stone");
        picture(LOW_SPRITE, LOW, "scenery/walls/stone.low");
        picture(SHIELD_SPRITE, SHIELD);
        picture(CHAIR_SPRITE, CHAIR);
        for (int n = 0; n < 64; n++) { /* whichever way he looks */
            picture(GUARD_SPRITE + n, GUARD);
        }
        village(map);
        for (Tile &t : map.tiles) {
            t = Tile();
        }
        REQUIRE(renderer);
        REQUIRE(files.scan(folder.dir.string(), err, folder.numbers));
        store = std::make_unique<SpriteStore>(renderer, files);
        view = std::make_unique<MapView>(map, *store, overview);
        view->camera.zoom = 1;
        view->centre_on(AT, AT);
    }
    ~Paper()
    {
        view.reset();
        store.reset();
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(paper);
    }
    void picture(int nr, Colour c, std::string name = "")
    {
        name = name.empty() ? "things/s" + std::to_string(nr) : name;
        folder.numbers[nr] = name;
        SDL_Surface *s = SDL_CreateSurface(32, 32, SDL_PIXELFORMAT_RGBA32);

        SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGBA(s, (Uint8)c.r, (Uint8)c.g, (Uint8)c.b, 255));
        REQUIRE(SDL_SavePNG(s, new_sprite(folder.dir, name).c_str()));
        SDL_DestroySurface(s);
    }
    Tile &tile(int dx = 0, int dy = 0)
    {
        return map.tiles[(size_t)(AT + dx) + (size_t)(AT + dy) * MAP_SIZE];
    }
    /* draws the map and reads the pixel `up` above and `right` of the middle of the tile */
    Colour at(int dx = 0, int dy = 0, int up = 0, int right = 0)
    {
        Uint8 r = 0, g = 0, b = 0, a = 0;
        const Vec p = view->camera.to_screen(tile_centre(AT + dx, AT + dy), {160, 120});

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        view->draw(renderer, {0, 0, 320, 240});
        SDL_RenderPresent(renderer);
        REQUIRE(SDL_ReadSurfacePixel(paper, (int)p.x + right, (int)p.y - up, &r, &g, &b, &a));
        return {r, g, b};
    }
};

} // namespace

TEST_CASE("the map's drawing: on a tile the ground comes first, then the wall, the decoration, the item and the NPC")
{
    Paper p;
    ViewOptions &show = p.view->options;

    CHECK(p.at() == NOTHING);
    p.tile().sprite = FLOOR;
    CHECK(p.at() == GRASS);
    CHECK(p.at(1, 0) == NOTHING);
    p.tile().fsprite = WALL_SPRITE;
    CHECK(p.at() == WALL);
    p.tile().decor = SHIELD_SPRITE;
    CHECK(p.at() == SHIELD);
    village_item(p.map, 900, 16, Paper::AT, Paper::AT);
    CHECK(p.at() == CHAIR);
    village_placed_npc(p.map, 1200, 206, Paper::AT, Paper::AT);
    CHECK(p.at() == GUARD);

    show.show_npcs = false;
    CHECK(p.at() == CHAIR);
    show.show_items = false;
    CHECK(p.at() == SHIELD);
    show.show_decor = false;
    CHECK(p.at() == WALL);
    show.show_fsprites = false;
    CHECK(p.at() == GRASS);
    show.show_floors = false;
    CHECK(p.at() == NOTHING);
}

TEST_CASE("the map's drawing: what has a low picture is drawn low when asked, and walls see-through")
{
    Paper p;

    p.tile().fsprite = p.tile(6, 0).fsprite = WALL_SPRITE;
    p.tile(0, -6).fsprite = CHAIR_SPRITE;
    p.tile().flags = p.tile(0, -6).flags = MF_SIGHTBLOCK; /* what makes it a wall */
    p.tile().decor = SHIELD_SPRITE;
    CHECK(p.at() == SHIELD);
    p.view->options.hide_walls = true;
    CHECK(p.at() == LOW);        /* what hangs on it goes with it */
    CHECK(p.at(6, 0) == LOW);    /* the sprite says it, not the tile */
    CHECK(p.at(0, -6) == CHAIR); /* it has none */
    p.view->options.transparent_walls = true;
    CHECK(p.at() == LOW);
    p.view->options.hide_walls = false;
    p.tile().decor = 0;
    const Colour faint = p.at();

    CHECK(faint.r > NOTHING.r);
    CHECK(faint.r < WALL.r / 2);
    CHECK(p.at(6, 0) == WALL);
}

TEST_CASE("the map's drawing: what stands in front covers what is behind it, but not the things on one long table")
{
    Paper p;

    village_item(p.map, 900, 16, Paper::AT, Paper::AT);
    p.tile().fsprite = p.tile(1, -1).fsprite = WALL_SPRITE; /* (1, -1) is the tile in front */
    CHECK(p.at(0, 0, 4) == WALL);
    CHECK(p.at(0, 0, 20) == CHAIR); /* above its picture */
    p.tile().flags = p.tile(1, -1).flags = MF_SURFACE;
    CHECK(p.at(0, 0, 4) == CHAIR);
    p.tile(1, -1).flags = 0;
    CHECK(p.at(0, 0, 4) == WALL);
}

TEST_CASE("the map's drawing: a table may go on to either side, and its things lie on it whichever way")
{
    for (const auto &[dx, dy] : {std::pair{0, -1}, {1, 0}}) { /* half a tile right or left, and in front */
        Paper p;
        const int side = dx + dy; /* where the other tile's picture covers this one's: -1 left, 1 right */

        CAPTURE(dx);
        village_item(p.map, 900, 16, Paper::AT, Paper::AT);
        p.tile().fsprite = p.tile(dx, dy).fsprite = WALL_SPRITE;
        CHECK(p.at(0, 0, 4, side * 8) == WALL);
        CHECK(p.at(0, 0, 4, side * -8) == CHAIR);
        p.tile().flags = p.tile(dx, dy).flags = MF_SURFACE;
        CHECK(p.at(0, 0, 4, side * 8) == CHAIR);
    }
}

TEST_CASE("the map's drawing: an item and an NPC with an opacity and a tint of their own")
{
    Paper p;
    const int chair = village_item(p.map, 900, 16, Paper::AT, Paper::AT, "alpha = 128\n");
    const int guard = village_placed_npc(p.map, 1200, 206, Paper::AT + 4, Paper::AT);
    const Colour half = p.at();

    CHECK(half.r > CHAIR.r / 3);
    CHECK(half.r < CHAIR.r * 2 / 3);
    table_set(p.map.items[(size_t)chair].table, "alpha", int_value(0)); /* none of its own: whole */
    table_set(p.map.items[(size_t)chair].table, "tint", int_value(0x0000FF));
    CHECK(p.at().r < CHAIR.r);
    CHECK(p.at(4, 0) == GUARD); /* the item's tint is the item's only */
    table_set(p.map.npcs[(size_t)guard].table, "tint", int_value(0xFF0000));
    CHECK(p.at(4, 0).b < GUARD.b);
    table_set(p.map.npcs[(size_t)guard].table, "alpha", int_value(60));
    CHECK(p.at(4, 0).g < GUARD.g / 2);
}

TEST_CASE("the map's drawing: a tile's flags lie over it in their colours, a zone where no flag is shown")
{
    Paper p;
    ViewOptions &show = p.view->options;
    const auto flag = [](uint32_t bit) {
        for (const FlagInfo &f : map_flag_table()) {
            if (1u << f.bit == bit) {
                return Colour{f.r, f.g, f.b};
            }
        }
        return Colour();
    };
    const auto over_nothing = [](Colour c, double part) { /* what a tint of this strength makes of the empty ground */
                                                          const auto mix = [part](int of, int ground) {
                                                              return (int)std::lround(of * part + ground * (1 - part));
                                                          };
                                                          return Colour{mix(c.r, NOTHING.r), mix(c.g, NOTHING.g),
                                                                        mix(c.b, NOTHING.b)};
    };
    const auto near = [](Colour a, Colour b) {
        return std::abs(a.r - b.r) <= 2 && std::abs(a.g - b.g) <= 2 && std::abs(a.b - b.b) <= 2;
    };

    p.tile().flags = MF_MOVEBLOCK | MF_INDOORS;
    p.tile().zone = p.tile(3, 0).zone = 1;
    CHECK(p.at() == NOTHING);
    show.flag_mask = MF_INDOORS;
    CHECK(near(p.at(), over_nothing(flag(MF_INDOORS), 0.55)));
    show.zone_overlay = true;
    CHECK(near(p.at(), over_nothing(flag(MF_INDOORS), 0.55))); /* the flag, not the zone */
    CHECK(p.at(3, 0) != NOTHING);
    CHECK(p.at(6, 0) == NOTHING);
    show.flag_mask = MF_BANK;
    CHECK(p.at() == p.at(3, 0));                /* the zone: one colour */
    show.flag_mask = MF_MOVEBLOCK | MF_INDOORS; /* two: the second a smaller diamond on the first */
    const Colour middle = p.at(), rim = p.at(0, 0, 6);

    CHECK(middle != rim);
    CHECK(near(rim, over_nothing(flag(MF_MOVEBLOCK), 0.55)) != near(rim, over_nothing(flag(MF_INDOORS), 0.55)));
}

TEST_CASE("the map's drawing: selected tiles, the grid from zoom 1 on, the light of the items, and what is dragged")
{
    Paper p;
    const std::set<int> chosen = {Paper::AT + Paper::AT * MAP_SIZE};

    p.view->selected_tiles = &chosen;
    CHECK(p.at().b > 60);
    CHECK(p.at(2, 0) == NOTHING);
    p.view->selected_tiles = nullptr;
    CHECK(p.at() == NOTHING);

    p.view->options.grid = true;
    CHECK(p.at() == NOTHING);
    CHECK(p.at(0, 0, 8).r > NOTHING.r); /* the tile's upper corner */
    p.view->camera.zoom = 0.5;
    CHECK(p.at(0, 0, 4) == NOTHING);
    p.view->camera.zoom = 1;
    p.view->options.grid = false;

    village_item(p.map, 901, 741, Paper::AT, Paper::AT); /* a fire: no picture here, but light */
    CHECK(p.at() == NOTHING);
    p.view->options.light_radius = true;
    CHECK(p.at().r > 100);
    CHECK(p.at(2, 0).r > NOTHING.r);
    p.view->options.light_radius = false;

    p.view->ghosts = {{Paper::AT, Paper::AT, CHAIR_SPRITE}};
    const Colour ghost = p.at();

    CHECK(ghost.r > CHAIR.r / 3);
    CHECK(ghost.r < CHAIR.r * 3 / 4);
}
