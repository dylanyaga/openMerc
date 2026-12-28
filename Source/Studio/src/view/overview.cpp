/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "view/overview.h"

#include <algorithm>
#include <string>
#include <utility>

uint32_t Overview::blend(const SpriteInfo &floor, const SpriteInfo *object)
{
    float r = floor.r, g = floor.g, b = floor.b;

    if (object && object->ok && object->coverage > 0) {
        const float a = std::min(1.f, object->coverage * 2); /* a thin object still shows */

        r += ((float)object->r - r) * a;
        g += ((float)object->g - g) * a;
        b += ((float)object->b - b) * a;
    }
    return (uint32_t)(unsigned char)r | (uint32_t)(unsigned char)g << 8 | (uint32_t)(unsigned char)b << 16 |
           0xff000000u;
}

void Overview::stop()
{
    cancel = true;
    if (worker.joinable()) {
        worker.join();
    }
}

void Overview::start(const MapData &map, const SpriteFiles &files)
{
    stop();
    cancel = false;
    finished = false;
    handled = 0;
    image.assign((size_t)MAP_SIZE * MAP_SIZE, 0xff000000u);
    map_ = &map;
    files_ = &files;

    /* the sprites the map uses; with their paths, as a picture may be added while the threads read */
    std::vector<std::pair<int, std::string>> used;
    std::vector<bool> seen;
    auto note = [&](int nr) {
        if (nr > 0 && (size_t)nr >= seen.size()) {
            seen.resize((size_t)nr + 1);
        }
        if (nr > 0 && !seen[(size_t)nr]) {
            seen[(size_t)nr] = true;
            used.emplace_back(nr, files.path(nr));
        }
    };

    for (const Tile &t : map.tiles) {
        note(t.sprite);
        note(t.fsprite);
    }
    for (const PlacedItem &it : map.items) {
        note(it.sprite);
    }
    total = (int)used.size();
    infos.assign(std::max<size_t>(seen.size(), 1), SpriteInfo());
    tried.assign(infos.size(), 0);

    worker = std::thread([this, &map, used]() {
        std::atomic<size_t> next{0};
        auto job = [&]() {
            for (;;) {
                const size_t i = next++;

                if (i >= used.size() || cancel) {
                    return;
                }
                const auto &[nr, path] = used[i];

                infos[(size_t)nr] = read_sprite_info(path);
                tried[(size_t)nr] = 1;
                handled++;
            }
        };
        std::vector<std::thread> pool;

        for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); i++) {
            pool.emplace_back(job);
        }
        for (std::thread &t : pool) {
            t.join();
        }
        if (cancel) {
            return;
        }
        for (int y = 0; y < MAP_SIZE; y++) {
            for (int x = 0; x < MAP_SIZE; x++) {
                const Tile &t = map.at(x, y);
                const int it = map.item_at(x, y);
                const int object = t.fsprite ? t.fsprite : it >= 0 ? map.items[(size_t)it].sprite : 0;
                const SpriteInfo &floor = infos[(size_t)t.sprite];

                image[(size_t)x + (size_t)y * MAP_SIZE] = blend(floor, object ? &infos[(size_t)object] : nullptr);
            }
        }
        changes++;
        finished = true;
    });
}

void Overview::update_tile(int x, int y)
{
    if (!finished || !MapData::inside(x, y)) {
        return;
    }
    auto info = [&](int nr) -> const SpriteInfo & {
        if ((size_t)nr >= infos.size()) {
            infos.resize((size_t)nr + 1);
            tried.resize(infos.size());
        }
        if (nr > 0 && !tried[(size_t)nr]) {
            infos[(size_t)nr] = read_sprite_info(files_->path(nr));
            tried[(size_t)nr] = 1;
        }
        return infos[(size_t)nr];
    };
    const Tile &t = map_->at(x, y);
    const int it = map_->item_at(x, y);
    const int object = t.fsprite ? t.fsprite : it >= 0 ? map_->items[(size_t)it].sprite : 0;

    const SpriteInfo floor = info(t.sprite); /* (reading the other may move it) */

    image[(size_t)x + (size_t)y * MAP_SIZE] = blend(floor, object ? &info(object) : nullptr);
    changes++;
}
