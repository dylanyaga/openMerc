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
 * The world in memory (see world.h). Replaced the mmapped .dat files,
 * which had replaced svr_disk.c's load()/update()/unload().
 */
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>

#include "core/server.h"
#include "core/world.h"
#include "app/game_log.h"

bool RecordRegion::allocate(size_t bytes, size_t record, const void *fill)
{
    release();
    base_ = calloc(1, bytes);
    if (!base_) {
        xlog("ERROR: no memory for %zu bytes of the world", bytes);
        return false;
    }
    bytes_ = bytes;
    for (size_t at = 0; fill && at + record <= bytes; at += record) {
        memcpy((char *)base_ + at, fill, record);
    }
    return true;
}

void RecordRegion::release()
{
    free(base_);
    base_ = nullptr;
    bytes_ = 0;
}

#ifdef MERC_CHECKED
#if defined(__SANITIZE_ADDRESS__)
#include <sanitizer/common_interface_defs.h>
#else
#include <execinfo.h>
#endif
void records_out_of_range(size_t n, size_t count, size_t record)
{
    fprintf(stderr, "MERC_CHECKED: index %zu outside a Records array of %zu records of %zu bytes\n", n, count, record);
#if defined(__SANITIZE_ADDRESS__)
    __sanitizer_print_stack_trace();
#else
    void *frames[64];
    backtrace_symbols_fd(frames, backtrace(frames, 64), 2);
#endif
    abort();
}
#endif

bool World::create()
{
    struct map ground;

    memset(&ground, 0, sizeof(ground));
    ground.sprite = SPR_GROUND1; /* a new map is plain ground */

    if (!map.allocate((size_t)MAPX * MAPY, &ground) || !chars.allocate(MAXCHARS) ||
        !char_templates.allocate(MAXTCHARS) || !items.allocate(MAXITEM) || !item_templates.allocate(MAXTITEM) ||
        !effects.allocate(MAXEFFECT) || !globals.allocate(1)) {
        close();
        return false;
    }
    return true;
}

void World::close()
{
    map.release();
    chars.release();
    items.release();
    char_templates.release();
    item_templates.release();
    effects.release();
    globals.release();
}

namespace {

struct ImagePart {
    const char *name;
    RecordRegion *r;
};

} // namespace

bool World::write_image(const char *dir) const
{
    World &w = const_cast<World &>(*this);
    const ImagePart parts[] = {
            {"map.dat", &w.map},        {"char.dat", &w.chars},           {"tchar.dat", &w.char_templates},
            {"item.dat", &w.items},     {"titem.dat", &w.item_templates}, {"effect.dat", &w.effects},
            {"global.dat", &w.globals},
    };

    if (mkdir(dir, 0755) && errno != EEXIST) {
        xlog("ERROR: world image: mkdir %s: %s", dir, strerror(errno));
        return false;
    }
    for (const auto &p : parts) {
        std::string path = std::string(dir) + "/" + p.name;
        FILE *f = fopen(path.c_str(), "wb");
        bool ok = f && fwrite(p.r->data_ptr(), 1, p.r->bytes(), f) == p.r->bytes();

        if (f && fclose(f)) {
            ok = false;
        }
        if (!ok) {
            xlog("ERROR: world image: cannot write %s: %s", path.c_str(), strerror(errno));
            return false;
        }
    }
    return true;
}

bool World::read_image(const char *dir)
{
    const ImagePart parts[] = {
            {"map.dat", &map},        {"char.dat", &chars},           {"tchar.dat", &char_templates},
            {"item.dat", &items},     {"titem.dat", &item_templates}, {"effect.dat", &effects},
            {"global.dat", &globals},
    };

    if (!is_open() && !create()) {
        return false;
    }
    for (const auto &p : parts) {
        std::string path = std::string(dir) + "/" + p.name;
        FILE *f = fopen(path.c_str(), "rb");
        size_t got = f ? fread(p.r->data_ptr(), 1, p.r->bytes(), f) : 0;

        if (f) {
            fclose(f);
        }
        if (!f || got != p.r->bytes()) {
            xlog("ERROR: %s: %s", path.c_str(), !f ? strerror(errno) : "too short (not a world of this server's size)");
            return false;
        }
    }
    return true;
}
