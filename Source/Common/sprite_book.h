/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The game's pictures by name. Below one folder (Resources/Sprites) a sprite is a path, things/orange_door, and each of
   its pictures a file of that name:

     stone_1.png                             the only one
     grass.1.png grass.2.png                 several, from 1 without a gap: an animation, stages of wear, kinds of floor
     orange_door.shut.png orange_door.open.png     parts; a part can have several too: candle.lit.1.png
     stone_1.low.png                         the part "low": drawn instead while walls are hidden

   A name has small letters, digits and _. The top folder says the kind (SPRITE_KINDS). What a sprite is beyond its
   pictures stands in a text file beside them, stone_1.toml, and only if it is not what every sprite is:

     title = "Orange door"           what a person reads; without it the name
     shows = "shut"                  the part that stands for the sprite where none is named
                                     (of two states the one at rest: a door is shut, a lamp out)
     variant_of = "walls/stone_1"    each picture and each line it does not have is that sprite's
     blocks = "way and sight"        what a wall blocks where it is painted: nothing, way, sight, way and sight
     light = "wall"                  what it is to the light: thing, wall, window, arch, no shadow, door north-south or
                                     west-east, fence north-south, west-east, north-west ...; a thing if it is not said
     flame = 23                      it shines: the row of the picture its light comes from; -1: it does not
     stands_at = [-10, 1]            where it touches the ground, right of and below the middle of its tile
     low = "walls/lava.low"          drawn instead while walls are hidden, if it is not its part "low"
     low_as_item = "yes"             that goes for an item players can look at too (the rock of a mine). Without it such an
                                     item stays up while walls are hidden, to be seen and used
     sways = "tree"                  moves in the wind: tree, bush, plant, or no; its part "low" does not
     twinkles = "yes"                a floor that runs through its pictures once now and then, each tile in its own time
     paint = "random"                painting its first picture in Studio puts down any of them; "pattern": the one that
                                     goes with the tile, of a square of 4, 9, 16 ...; or "one", itself
     mirror = "west"                 a mirror on a wall, and the way it looks: west or south, the sides of a wall that are
                                     seen; or "no". It needs a glass
     glass = [[8, 31, 51], [9, 31, 51]]    where the glass is in the picture: column, first row, last row
     image_at = [-10, 10]            who stands straight before the mirror is seen so many pixels right of and below where
                                     he would be: then he is in the middle of the glass
     plays = 2                       its pictures are an animation: the status of an item that plays it
                                     (Common/item_motion.h)
     figure = "templar"              what Sprite Studio draws it from

   A line for one part has the part before it, one for a single picture its number too: open.light, lit.2.flame.

   A character is a folder: characters/templar_m with templar_m.toml, stand/up.png (or stand/up.1.png to .8.png: it moves
   while it stands), walk/up.1.png, turn/up_to_leftup.1.png, attack/up.1.png. One it lacks is not drawn.

   A folder whose name begins with a dot is not read.

   The server, the client and both Studios read the folder by this. */
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "Common/art_light.h"
#include "Common/toml.h"

inline constexpr std::array<const char *, 8> SPRITE_KINDS = {"ground", "scenery", "things",    "items",
                                                             "icons",  "effects", "interface", "characters"};

/* the pictures of a character in the order of their places (Common/char_motion.h) */
inline constexpr int CHARACTER_PLACES = 448;

/* the longest name a picture can have, a character its folder's: the server tells it to the clients (merc.options) */
inline constexpr size_t SPRITE_NAME_MAX = 63;
/* the largest number a sprite has in a world, in its messages and in the files of the map: an item has two bytes for it */
inline constexpr int SPRITE_ID_MAX = 65535;

/* whether the folder is one of sprites: it has a folder of one of the kinds */
bool has_sprites(const std::string &folder);
/* the name of the picture in a file (below the folder, without its ending): the same, but a character's is its folder */
std::string name_in_file(const std::string &file);

enum class SpriteSway {
    None,
    Tree,
    Bush,
    Plant
};

/* which of its pictures painting a floor puts down */
enum class SpritePaint {
    One,
    Random,
    Pattern
};

struct SpriteMirror {
    enum Way {
        None,
        West,
        South
    } looks = None;
    int image_x = 0, image_y = 0;
    struct Column {
        int x, top, bottom;

        bool operator==(const Column &) const = default;
    };
    std::vector<Column> glass;

    bool operator==(const SpriteMirror &) const = default;
};

struct SpriteFacts {
    std::string title;
    uint32_t blocks = 0; /* MF_MOVEBLOCK, MF_SIGHTBLOCK */
    ArtLight light;
    bool low_as_item = false; /* has its low picture on an item players can look at too */
    SpriteSway sways = SpriteSway::None;
    bool twinkles = false;
    SpritePaint paint = SpritePaint::One;
    SpriteMirror mirror;
    std::string figure;
    int plays = 0;

    bool operator==(const SpriteFacts &) const = default;
};

struct SpritePicture {
    std::string name; /* what everybody calls it: things/orange_door.open, ground/grass.2, characters/templar_m */
    std::string file; /* below the folder, without .png: its own, or its base's */
    int sprite = 0;   /* whose it is, in sprites() */
    int next = -1;    /* the one after it: the next stage of wear, of an animation; -1: it is the last */
    int low = 0;      /* drawn instead of it while walls are hidden; itself if nothing is */
    SpriteFacts facts;
};

struct NamedSprite {
    std::string name;
    std::string variant_of;   /* or empty */
    TomlTable own;            /* the lines of its file */
    TomlTable inherited;      /* those of its base, with what that inherits */
    int first = 0, count = 0; /* its pictures; a character has one, which stands for all */
    std::vector<std::string>
            set; /* a character's files by their places, CHARACTER_PLACES of them; "": has none there */
};

class SpriteBook {
  public:
    /* reads the folder; false with the file and the reason in `err`, and an empty book */
    bool load(const std::string &folder, std::string &err);

    /* all pictures, sorted by their sprites' names; a place in it is good until the next load() */
    const std::vector<SpritePicture> &pictures() const
    {
        return pictures_;
    }
    const std::vector<NamedSprite> &sprites() const
    {
        return sprites_;
    }
    /* A picture by its name, -1: there is none. A name without the number is the first of several, one without the part
       the part that is shown: things/orange_door is things/orange_door.shut. */
    int find(std::string_view name) const;
    /* one that is there */
    const SpritePicture &picture_of(std::string_view name) const
    {
        return pictures_[(size_t)find(name)];
    }

  private:
    std::vector<SpritePicture> pictures_;
    std::vector<NamedSprite> sprites_;
    std::unordered_map<std::string, int> by_name_;
};

/* the file of a character's place below its folder, "walk/up.1"; "" for a place without one */
std::string character_place_name(int place);
/* the place of such a file, -1: there is none. Somebody who stands still has stand/up, which is stand/up.1. */
int character_place(const std::string &file);

/* how many of a pattern's pictures lie side by side; 0: so many are no square */
int pattern_side(int pictures);

/* where the text file of a sprite is below the folder: things/orange_door.toml, characters/templar_m/templar_m.toml */
std::string sprite_text_file(const std::string &sprite);
/* that file's text */
std::string sprite_text(const TomlTable &lines);
/* The sprite's own lines, changed so that they say these facts of its part ("open", "2"; "": of the whole sprite). A
   line that says what goes without saying is left out. A title or a figure that is empty stays as it was. */
TomlTable with_facts(const NamedSprite &sprite, const std::string &part, const SpriteFacts &facts);
