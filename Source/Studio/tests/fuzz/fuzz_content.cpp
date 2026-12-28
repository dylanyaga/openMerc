/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* libFuzzer: the text files Studio reads (and, through Common/, the server): the sprites' files and the content's records,
   chunks, zones, areas and recipe books. The first byte says which reader gets the rest. */
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <unistd.h>
#include "Common/area_text.h"
#include "Common/content_read.h"
#include "Common/recipe_text.h"
#include "Common/toml.h"
#include "Common/zone_text.h"
#include "gfx/art_import.h"
#include "world/art_library.h"

namespace fs = std::filesystem;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) {
        return 0;
    }
    const int reader = data[0] % 7;
    const std::string text((const char *)data + 1, size - 1);
    std::string err;

    if (reader ==
        0) { /* the sprites are read from a folder: the numbers, then a sprite's own lines after the first empty line */
        static const fs::path dir = fs::temp_directory_path() / ("studio-fuzz-art-" + std::to_string(getpid()));
        std::error_code ec;
        const size_t both = text.find("\n\n");
        SpriteFiles files;
        ArtLibrary art;

        fs::create_directories(dir / "things", ec);
        for (const char *const picture : {"things/lamp.png", "things/lamp.lit.1.png", "things/lamp.lit.2.png"}) {
            std::ofstream(dir / picture) << "x";
        }
        std::ofstream(dir / SPRITE_NUMBERS_FILE, std::ios::binary) << text.substr(0, both);
        std::ofstream(dir / "things/lamp.toml", std::ios::binary) << (both < text.size() ? text.substr(both) : "");
        if (files.scan(dir.string(), err)) {
            art.read(files.sprites());
            for (const Art a : std::vector<Art>(art.entries)) {
                save_art(files, art, a, a.first(), err);
            }
        }
        return 0;
    }
    TomlTable table;

    if (!toml_parse(text, table, err)) {
        return 0;
    }
    const RecipeTemplates temps{4548, [](int) { return true; }, [](int) { return std::string("x"); }};

    switch (reader) {
    case 1:
        check_record(table, item_record, std::size(item_record), err);
        break;
    case 2:
        check_record(table, character_record, std::size(character_record), err);
        break;
    case 3: {
        std::vector<ChunkTile> tiles;

        chunk_from_toml(table, tiles, err);
        break;
    }
    case 4: {
        Zone z;

        if (zone_from_toml(table, 1, z, err)) {
            zone_toml(z);
        }
        break;
    }
    case 5: {
        std::vector<Area> areas;

        if (areas_from_toml(table, 1024, areas, err)) {
            areas_toml(areas);
        }
        break;
    }
    default: {
        RecipeBook book;
        std::set<int> equipment;

        book_from_toml(table, book, temps, err);
        soulstone_from_toml(table, equipment, temps, err);
        break;
    }
    }
    return 0;
}
