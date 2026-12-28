/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What Studio's tests share: scratch folders, pictures, and finding things on the map. */
#ifndef STUDIO_TEST_H
#define STUDIO_TEST_H

#include "doctest.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <regex>
#include "app/workspace.h"
#include "edit/editor.h"
#include "edit/makers.h"
#include "edit/save_plan.h"
#include "world/content_check.h"
#include "gfx/legacy_pack.h"
#include "gfx/sprite_files.h"
#include "view/minimap.h"
#include "view/overview.h"
#include "view/pick.h"
#include "app/sprite_label.h"
#include "world/sprite_names.h"
#include "view/projection.h"
#include "Common/area_text.h"
#include "world/map_check.h"
#include "world/place_search.h"
#include "Common/content_read.h"
#include "world/ground.h"
#include "Common/zone_text.h"
#include "Common/recipe_text.h"
#include "Common/content_text.h"
#include "world/area_names.h"
#include "world/chunk_writer.h"
#include "world/field_labels.h"
#include "world/named_flags.h"
#include "world/light.h"
#include "world/map_data.h"
#include "world/map_flags.h"
#include "world/record_file.h"
#include "world/sprite_shelf.h"
#include "world/sprite_uses.h"
#include "world/template_filter.h"
#include "world/item_family.h"
#include "world/item_draft.h"
#include "world/anim.h"
#include "world/art_library.h"
#include "gfx/art_fit.h"
#include "gfx/art_import.h"
#include "world/item_types.h"
#include "world/npc_draft.h"
#include "world/list_order.h"
#include "world/field_groups.h"
#include "world/field_help.h"
#include "world/field_refs.h"
#include "Common/record_fields.h"
#include "app/studio_settings.h"
#include "world/portals.h"
#include "world/loot.h"
#include "world/kind_draft.h"
#include "world/mine_walls.h"
#include "world/spawners.h"
#include "world/spawn_templates.h"
#include "world/poles.h"
#include "world/shrines.h"
#include "Common/labels.h"
#include "Common/tests/sprite_folder.h"

namespace fs = std::filesystem;

const std::string REPO = std::string(STUDIO_SOURCE_DIR) + "/..";
const std::string CONTENT = REPO + "/Server/content";
const std::string GFX = REPO + "/../Resources/Sprites";

/* the names of the game's own sprites, for its content */
inline SpriteIds real_ids()
{
    static const NumberedSprites sprites = [] {
        NumberedSprites s;
        std::string err;

        REQUIRE_MESSAGE(s.load(GFX, err), err);
        return s;
    }();

    return ids_in(sprites);
}
/* names for a small world, where every number is a sprite: 402 is things/s402 */
inline SpriteIds plain_ids()
{
    return {[](int number) { return "things/s" + std::to_string(number); },
            [](const std::string &name) {
                return name.starts_with("things/s") ? atoi(name.c_str() + std::string("things/s").size()) : 0;
            }};
}

/* a scratch content folder with one chunk file */
struct Scratch {
    fs::path dir;

    Scratch(const char *name) : dir(fs::temp_directory_path() / name)
    {
        fs::remove_all(dir);
        fs::create_directories(dir / "map");
    }
    ~Scratch()
    {
        fs::remove_all(dir);
    }
    void write(const char *file, const std::string &text)
    {
        std::ofstream(dir / file) << text;
    }
    /* what the numbers of the map's sprites stand for */
    void legend(const MapLegend &numbers)
    {
        write("map/legend.toml", legend_toml(numbers));
    }
};

inline std::string layer(const char *key, int value, int rows = 32, int cols = 32)
{
    std::string s = std::string(key) + " = [\n";

    for (int y = 0; y < rows; y++) {
        s += "  [";
        for (int x = 0; x < cols; x++) {
            s += (x ? ", " : "") + std::to_string(value);
        }
        s += "],\n";
    }
    return s + "]\n";
}

inline std::string slurp(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    std::string s{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};

    return s;
}

/* the index of the placed item with this number */
inline int item_index(const MapData &map, int number)
{
    for (size_t i = 0; i < map.items.size(); i++) {
        if (map.items[i].number == number) {
            return (int)i;
        }
    }
    return -1;
}

/* a free tile with a tile next to it that is free as well */
inline bool free_tile(const MapData &map, int x, int y)
{
    return MapData::inside(x, y) && map.item_at(x, y) < 0;
}

/* a w x h PNG of one colour with a half-clear corner pixel */
inline void write_test_png(const fs::path &file, int w, int h, Uint8 r)
{
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);

    REQUIRE(s);
    SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGBA(s, r, 40, 90, 255));
    REQUIRE(SDL_SavePNG(s, file.string().c_str()));
    SDL_DestroySurface(s);
}

inline SDL_Surface *blank(int w, int h)
{
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);

    REQUIRE(s);
    SDL_FillSurfaceRect(s, nullptr, 0);
    return s;
}

inline void paint(SDL_Surface *s, int x, int y, int w, int h, Uint8 r, Uint8 g, Uint8 b)
{
    const SDL_Rect box = {x, y, w, h};

    SDL_FillSurfaceRect(s, &box, SDL_MapSurfaceRGBA(s, r, g, b, 255));
}

inline int alpha_at(SDL_Surface *s, int x, int y)
{
    Uint8 r, g, b, a = 0;

    SDL_ReadSurfacePixel(s, x, y, &r, &g, &b, &a);
    return a;
}

inline int template_index(const MapData &map, int number)
{
    for (size_t i = 0; i < map.item_templates.size(); i++) {
        if (map.item_templates[i].number == number) {
            return (int)i;
        }
    }
    return -1;
}

/* the first tile at which the room of a shrine facing f can be built on the real map (nothing stands in it) */
inline bool free_room(const MapData &map, Facing f, int &fx, int &fy)
{
    const ShrineStamp stamp = shrine_stamp(f);

    for (int y = 600; y < 700; y += 3) {
        for (int x = 600; x < 700; x += 3) {
            if (shrine_blocked(map, stamp, x, y).empty()) {
                fx = x;
                fy = y;
                return true;
            }
        }
    }
    return false;
}

#endif
