/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The whole map as one picture, a pixel per tile: the floor's average colour with the object's over it.
   Computed in the background from the sprite files (no window needed). */
#ifndef STUDIO_OVERVIEW_H
#define STUDIO_OVERVIEW_H

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>
#include "gfx/sprite_files.h"
#include "world/map_data.h"

class Overview {
  public:
    ~Overview()
    {
        stop();
    }
    /* starts the work; the map and the files must stay until done() or stop() */
    void start(const MapData &map, const SpriteFiles &files);
    void stop();
    bool done() const
    {
        return finished;
    }
    float progress() const
    {
        return total ? (float)handled / (float)total : 0.f;
    }
    /* RGBA pixels, MAP_SIZE * MAP_SIZE, x + y * MAP_SIZE; valid once done() */
    const std::vector<uint32_t> &pixels() const
    {
        return image;
    }
    /* a tile was edited: its pixel is made again (only once done()) */
    void update_tile(int x, int y);
    /* a sprite's file appeared or changed: its colour is read again the next time a tile uses it */
    void forget_sprite(int nr)
    {
        if (nr > 0 && nr < (int)tried.size()) {
            tried[(size_t)nr] = 0;
        }
    }
    /* counts up with every change of the pixels */
    uint64_t version() const
    {
        return changes;
    }

    /* the colour of a tile from the floor's and the object's info (also for tests) */
    static uint32_t blend(const SpriteInfo &floor, const SpriteInfo *object);

  private:
    std::vector<uint32_t> image;
    std::vector<SpriteInfo> infos;
    std::vector<char> tried; /* per sprite: its info was read */
    const MapData *map_ = nullptr;
    const SpriteFiles *files_ = nullptr;
    uint64_t changes = 0;
    std::thread worker;
    std::atomic<bool> finished{false};
    std::atomic<bool> cancel{false};
    std::atomic<int> handled{0};
    int total = 0;
};

#endif
