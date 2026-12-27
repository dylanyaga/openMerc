/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The game's art by name: its characters, things, scenery (walls, trees, tables) and ground, read from the folder of
   sprites (Common/sprite_book.h). The map and the items still know a picture by its number: an asset is a sprite with the
   numbers its pictures have. */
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
    Wall,     /* a wall or a tree: the full picture, then the lowered one */
    Character /* an animation set: a block of CHARACTER_BLOCK numbers */
};

constexpr int ART_PAIR = -1; /* an object's two pictures: at rest and in use (item sprite[0] and [1]) */

/* one asset: a sprite's pictures whose numbers follow each other. A sprite whose numbers do not is more than one. */
struct Art {
    std::string
            name; /* what a person reads: a character's title, else the sprite's name without the folder of its kind */
    ArtKind kind = ArtKind::Object;
    int first = 0;       /* the first sprite number */
    int count = 1;       /* the numbers it holds from there */
    int status = 0;      /* an object's animation: the item status that plays it */
    uint32_t blocks = 0; /* a wall: the map flags painted with it, MF_MOVEBLOCK and MF_SIGHTBLOCK */
    ArtLight light;
    /* a character, or an object that is somebody who stands there: the file Sprite Studio draws it from, without folder and
       ending; or none */
    std::string figure = {};
    std::string sprite = {}; /* its name in the folder: things/doors/orange */

    bool has(int nr) const
    {
        return nr >= first && nr < first + count;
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

    /* the art of a folder, by name. What is no art for the map is left out: icons, effects, the interface. */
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
/* the scenery whose name or sprite number the text finds (empty: all), by name */
std::vector<Scenery> scenery(const ArtLibrary &art, const std::string &want);
/* "blocks the way and the sight" */
const char *blocks_text(uint32_t blocks);

/* the Terrain Builder's grid for one tab: the added ground tiles (or walls) first, the last added first, then what the map
   uses, then the unused numbers. Lowered pictures and the other tab's art are not offered as unused. */
std::vector<int> terrain_sprites(const ArtLibrary &art, bool foreground, const std::vector<int> &used,
                                 const std::vector<int> &spare);

struct MapData;
/* what draws one of the sprite's pictures: tiles, placed items, item templates, characters; empty = nothing does */
std::vector<std::string> art_uses(const MapData &map, const NumberedSprites &sprites, const std::string &sprite);

#endif
