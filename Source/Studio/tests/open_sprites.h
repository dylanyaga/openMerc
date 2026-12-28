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

#include "Common/pictures.h"
#include "app/desk.h"
#include "app/project.h"
#include "studio_test.h"

/* A folder of sprites, each picture a plain one unless a test paints it. The test says their numbers, and hands them to
   whoever reads the folder; one added later gets the next number there. */
struct SpriteFolder : Scratch {
    mutable std::map<int, std::string> numbers;

    explicit SpriteFolder(const char *name) : Scratch(name)
    {}
    void sprite(int number, const std::string &name, int w = 32, int h = 32, Uint8 r = 10) const
    {
        numbers[number] = name_in_file(name);
        picture(name, w, h, r);
    }
    void picture(const std::string &name, int w = 32, int h = 32, Uint8 r = 10) const
    {
        write_test_png(new_sprite(dir, name), w, h, r);
    }
    void facts(const std::string &name, const std::string &lines) const
    {
        std::ofstream(dir / (name + ".toml")) << lines;
    }
    std::string text(const std::string &name) const
    {
        return slurp(dir / (name + ".toml"));
    }
    /* every file of it, sorted */
    std::vector<std::string> files() const
    {
        std::vector<std::string> out;

        for (const auto &e : fs::recursive_directory_iterator(dir)) {
            if (e.is_regular_file()) {
                out.push_back(fs::relative(e.path(), dir).generic_string());
            }
        }
        std::ranges::sort(out);
        return out;
    }
};

/* the program reads such a folder */
inline void open_art(Project &project, const SpriteFolder &folder)
{
    std::string err;

    project.gfx = folder.dir.string();
    REQUIRE_MESSAGE(project.files.scan(project.gfx, err, folder.numbers), err);
    REQUIRE_MESSAGE(project.load_art(err), err);
}
/* another program has changed the sprites: what the desk does within the next second or so, now */
inline void see_changes(Desk &desk)
{
    for (int i = 0; i < 2; i++) { /* it waits until the other one is done */
        desk.look_again = 0;
        desk.follow_art();
    }
}

/* its files and its library alone */
struct Opened {
    SpriteFiles files;
    ArtLibrary library;
    std::string err;

    explicit Opened(const SpriteFolder &folder)
    {
        REQUIRE_MESSAGE(files.scan(folder.dir.string(), err, folder.numbers), err);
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

/* the sprites a shrine's room is built of, and who the lists of characters are cut into groups by */
inline const NumberedSprites &known_by_studio()
{
    static const NumberedSprites sprites = [] {
        const Scratch folder("studio-test-known");
        NumberedSprites out;
        std::string err;

        for (const std::string name : STUDIO_PICTURES) {
            write_test_png(new_sprite(folder.dir, name.starts_with("characters/") ? name + "/stand/up" : name), 32, 32,
                           10);
        }
        REQUIRE_MESSAGE(out.load(folder.dir.string(), err), err);
        return out;
    }();

    return sprites;
}

using Names = std::vector<std::string>;
using Numbers = std::vector<int>;

#endif
