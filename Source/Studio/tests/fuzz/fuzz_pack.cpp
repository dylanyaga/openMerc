/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* libFuzzer: another client's graphics pack, the one input Studio takes from strangers. The first byte says which kind
   of file the rest is; it is written into a folder of its own and every picture the pack then offers is loaded. */
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include "gfx/legacy_pack.h"

namespace fs = std::filesystem;

namespace {

void put(const fs::path &file, const uint8_t *data, size_t size)
{
    std::ofstream(file, std::ios::binary).write((const char *)data, (std::streamsize)size);
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const fs::path dir = fs::temp_directory_path() / ("studio-fuzz-pack-" + std::to_string(getpid()));
    std::error_code ec;

    if (size < 3) {
        return 0;
    }
    const int kind = data[0] % 4;
    const size_t index = std::min((size_t)(data[1] | data[2] << 8), size - 3);
    const uint8_t *body = data + 3;

    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    if (kind < 2) { /* an index and its data */
        const std::string stem = kind == 0 ? "gx00" : "pnglib";

        put(dir / (stem + ".idx"), body, index);
        put(dir / (stem + ".dat"), body + index, size - 3 - index);
    } else { /* a loose picture */
        put(dir / (kind == 2 ? "00001.png" : "00001.bmp"), body, size - 3);
    }
    LegacyPack pack;
    std::string err;

    if (pack.open(dir.string(), err)) {
        for (size_t i = 0; i < pack.entries().size() && i < 16; i++) {
            SDL_DestroySurface(pack.load(pack.entries()[i], err));
        }
    }
    return 0;
}
