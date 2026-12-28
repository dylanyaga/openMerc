/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The game's art by name: its characters, things, scenery (walls, trees, tables), ground and icons, read from the folder of
   sprites (Common/sprite_book.h). The map and the items know a picture by its number: an asset is a sprite with the numbers
   its pictures have. */
#ifndef STUDIO_ART_LIBRARY_H
#define STUDIO_ART_LIBRARY_H

#include <cstdint>
#include <string>
#include <vector>
#include "Common/art_light.h"
#include "Common/sprite_numbers.h"

enum class ArtKind {
    Object,   /* an item or a thing standing on a tile */
    Floor,    /* a ground picture */
    Wall,     /* a wall, a tree, a table */
    Screen,   /* a spell's icon, an effect, a part of the client's windows: nothing that is put on the map */
    Character /* an animation set */
};

constexpr int ART_PAIR = -1; /* an object's two pictures: at rest and in use (item sprite[0] and [1]) */

/* one asset: a sprite */
struct Art {
    std::string
            name; /* what a person reads: a character's title, else the sprite's name without the folder of its kind */
    ArtKind kind = ArtKind::Object;
    /* its pictures' numbers: the one that stands for it first, those drawn instead while walls are hidden last. A
       character's are those of its places, one after the other. */
    std::vector<int> numbers = {};
    int lowered = 0;     /* how many of the last ones are drawn instead */
    int status = 0;      /* an object's animation: the item status that plays it */
    uint32_t blocks = 0; /* a wall: the map flags painted with it, MF_MOVEBLOCK and MF_SIGHTBLOCK */
    ArtLight light;
    /* a character, or an object that is somebody who stands there: the file Sprite Studio draws it from, without folder and
       ending; or none */
    std::string figure = {};
    std::string sprite = {}; /* its name in the folder: things/doors/orange */

    bool operator==(const Art &) const = default;

    int first() const
    {
        return numbers.empty() ? 0 : numbers.front();
    }
    /* how many are not lowered ones */
    int upright() const
    {
        return (int)numbers.size() - lowered;
    }
};

/* the folder of the kind's sprites, with its slash: "things/" */
const char *art_folder(ArtKind kind);
/* the part and the number in a picture's name: "lit.2" of things/candle.lit.2; "" for a sprite's only one */
std::string picture_part(const std::string &picture);
/* whether that is a lowered picture: "low", "low.2" */
bool is_low_part(const std::string &part);

struct ArtLibrary {
    std::vector<Art> entries;

    /* the art of a folder, by name */
    void read(const NumberedSprites &sprites);
    /* the asset holding sprite nr, else nullptr */
    const Art *at(int nr) const;
};

/* one thing of the scenery: a wall of the library (an asset can hold several) */
struct Scenery {
    std::string name;
    int sprite = 0;
    uint32_t blocks = 0;
    int entry = 0; /* its asset, an index into ArtLibrary::entries */
};
/* the scenery whose name has the words (none: all), by name */
std::vector<Scenery> scenery(const ArtLibrary &art, const std::string &want);
/* "blocks the way and the sight" */
const char *blocks_text(uint32_t blocks);

#endif
