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
 * The game's pictures as a case needs them: app().sprites, read from a folder
 * of its own while this lives. The reader opens no picture, so the files are
 * empty.
 */
#ifndef OPENMERC_KNOWN_SPRITES_H
#define OPENMERC_KNOWN_SPRITES_H

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <string>

#include "Common/tests/sprite_folder.h"
#include "app/app.h"
#include "app/client_root.h"
#include "temp_folder.h"

class KnownSprites {
  public:
    /* a picture with this number; a character is there with "characters/who/stand/up" */
    KnownSprites &add(int number, const std::string &name)
    {
        std::ofstream(new_sprite(".", name)) << "";
        numbers_[number] = name.substr(0, name.find("/stand/"));
        return *this;
    }
    /* the lines of a sprite's text file */
    KnownSprites &say(const std::string &sprite, const std::string &lines)
    {
        std::ofstream(sprite + ".toml", std::ios::app) << lines << "\n";
        return *this;
    }
    /* those the client's code names (Common/pictures.h), of a row so many: picture(Picture::...) finds them */
    KnownSprites &own(int steps = 3)
    {
        int number = 60000, character = 20000;

        for (const std::string name : PICTURE_NAMES) {
            if (name.starts_with("characters/")) {
                add(character, name + "/stand/up");
                character += CHARACTER_PLACES;
            } else if (name.ends_with(".1")) {
                for (int n = 1; n <= steps; n++) {
                    add(number++, name.substr(0, name.size() - 1) + std::to_string(n));
                }
            } else {
                add(number++, name);
            }
        }
        return *this;
    }
    /* another picture of a character that is there */
    KnownSprites &file(const std::string &name)
    {
        std::filesystem::create_directories(std::filesystem::path(name).parent_path());
        std::ofstream(name + ".png") << "";
        return *this;
    }
    void read(void)
    {
        std::string err;

        REQUIRE_MESSAGE(app().sprites.load(".", err, numbers_), err);
    }
    ~KnownSprites()
    {
        app().sprites = {};
    }

  private:
    TempFolder folder_;
    std::map<int, std::string> numbers_;
};

/* the server means by these numbers what this client does: for a case that looks where a sprite in a message goes */
inline void same_numbers(std::initializer_list<int> numbers)
{
    for (const int number : numbers) {
        client().net.sprites.means((uint32_t)number, number);
    }
}

#endif
