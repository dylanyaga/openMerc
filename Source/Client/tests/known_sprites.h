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
#include <string>

#include "Common/tests/sprite_folder.h"
#include "app/app.h"
#include "temp_folder.h"

class KnownSprites {
  public:
    /* a picture with this number; a character is there with "characters/who/stand/up" */
    KnownSprites &add(int number, const std::string &name)
    {
        std::ofstream(new_sprite(".", number, name)) << "";
        return *this;
    }
    /* the lines of a sprite's text file */
    KnownSprites &say(const std::string &sprite, const std::string &lines)
    {
        std::ofstream(sprite + ".toml", std::ios::app) << lines << "\n";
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

        REQUIRE_MESSAGE(app().sprites.load(".", err), err);
    }
    ~KnownSprites()
    {
        app().sprites = {};
    }

  private:
    TempFolder folder_;
};

#endif
