/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A folder of sprites made for a test, and Studio's files and library with it open. */
#ifndef STUDIO_OPEN_SPRITES_H
#define STUDIO_OPEN_SPRITES_H

#include "studio_test.h"

/* a folder of sprites, each picture a plain one unless a test paints it */
struct SpriteFolder : Scratch {
    explicit SpriteFolder(const char *name) : Scratch(name)
    {}
    void sprite(int number, const std::string &name, int w = 32, int h = 32, Uint8 r = 10) const
    {
        write_test_png(new_sprite(dir, number, name), w, h, r);
    }
    void facts(const std::string &name, const std::string &lines) const
    {
        std::ofstream(dir / (name + ".toml")) << lines;
    }
    std::string text(const std::string &name) const
    {
        return slurp(dir / (name + ".toml"));
    }
    /* every file of it but the numbers, sorted */
    std::vector<std::string> files() const
    {
        std::vector<std::string> out;

        for (const auto &e : fs::recursive_directory_iterator(dir)) {
            if (e.is_regular_file() && e.path().filename() != SPRITE_NUMBERS_FILE) {
                out.push_back(fs::relative(e.path(), dir).generic_string());
            }
        }
        std::ranges::sort(out);
        return out;
    }
};

/* Studio with such a folder open */
struct Opened {
    SpriteFiles files;
    ArtLibrary library;
    std::string err;

    explicit Opened(const SpriteFolder &folder)
    {
        REQUIRE_MESSAGE(files.scan(folder.dir.string(), err), err);
        library.read(files.sprites());
    }
    const Art &art(const std::string &name) const
    {
        const auto at = std::ranges::find(library.entries, name, &Art::name);

        REQUIRE_MESSAGE(at != library.entries.end(), name);
        return *at;
    }
    std::string name_of(int number) const
    {
        const SpritePicture *p = files.sprites().picture(number);

        return p ? p->name : "";
    }
};

using Names = std::vector<std::string>;
using Numbers = std::vector<int>;

#endif
