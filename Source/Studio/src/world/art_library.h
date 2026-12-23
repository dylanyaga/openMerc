/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The art that has a name: what Studio adds, the game's characters and its scenery (walls, trees, tables).
   <graphics>/art.toml names each asset and the sprite numbers it holds, so the numbers are not given out twice and the
   pickers know what a picture is for. */
#ifndef STUDIO_ART_LIBRARY_H
#define STUDIO_ART_LIBRARY_H

#include <cstdint>
#include <string>
#include <vector>

enum class ArtKind {
    Object,   /* an item or a thing standing on a tile */
    Floor,    /* a ground picture */
    Wall,     /* a wall or a tree: the full picture, then the lowered one */
    Character /* an animation set: a block of CHARACTER_BLOCK numbers */
};

const char *art_kind_name(ArtKind k);

constexpr int ART_PAIR = -1; /* an object's two pictures: at rest and in use (item sprite[0] and [1]) */

struct Art {
    std::string name;
    ArtKind kind = ArtKind::Object;
    int first = 0;       /* the first sprite number */
    int count = 1;       /* the numbers it holds from there */
    int status = 0;      /* an object's animation: the item status that plays it */
    uint32_t blocks = 0; /* a wall: the map flags painted with it, MF_MOVEBLOCK and MF_SIGHTBLOCK */
};

struct ArtLibrary {
    std::vector<Art> entries;

    /* reads <dir>/art.toml; no file is an empty library. False with err when it cannot be understood. */
    bool load(const std::string &dir, std::string &err);
    /* writes it (through a .tmp file) */
    bool save(const std::string &dir, std::string &err) const;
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

/* the Terrain Builder's grid for one tab: the added ground tiles (or walls) first, newest first, then what the map
   uses, then the unused numbers. Lowered pictures and the other tab's art are not offered as unused. */
std::vector<int> terrain_sprites(const ArtLibrary &art, bool foreground, const std::vector<int> &used,
                                 const std::vector<int> &spare);

struct MapData;
/* what draws one of the asset's pictures: tiles, placed items, item templates, characters; empty = nothing does */
std::vector<std::string> art_uses(const MapData &map, const Art &art);

#endif
