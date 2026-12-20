/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* libFuzzer: the text files Studio reads (and, through Common/, the server): art.toml and the content's records,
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

    if (reader == 0) { /* the art library reads a folder */
        static const fs::path dir = fs::temp_directory_path() / ("studio-fuzz-art-" + std::to_string(getpid()));
        std::error_code ec;
        ArtLibrary art;

        fs::create_directories(dir, ec);
        std::ofstream(dir / "art.toml", std::ios::binary) << text;
        if (art.load(dir.string(), err)) {
            art.at(34768);
            art.save(dir.string(), err);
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
