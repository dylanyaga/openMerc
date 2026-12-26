/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The art that has a name: Resources/Graphics/art.toml says which sprite numbers each asset holds, what it is for and
   what it is to the light. Studio edits it, Sprite Studio puts its characters there, the client lights the world by it. */
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "Common/toml.h"

enum class ArtKind {
    Object,   /* an item or a thing standing on a tile */
    Floor,    /* a ground picture */
    Wall,     /* a wall or a tree: the full picture, then the lowered one */
    Character /* an animation set: a block of CHARACTER_BLOCK numbers */
};
constexpr int ART_KINDS = 4;

/* what a picture is to the light. It goes by the picture, not by the tile it is on: a wall one can walk through is lit
   like the real ones beside it. */
enum class ArtForm {
    Thing,    /* stands on its tile and throws its outline as a shadow */
    Wall,     /* fills its tile, as high as its picture */
    Window,   /* a wall with a hole the light gets through */
    Arch,     /* the same, but the shades of its hole are in the picture: its sides are lit as a wall's */
    DoorX,    /* a shut door in the middle of its tile, along x of the map (north to south); of an asset of several
                 pictures only the first, the next is the open door */
    DoorY,    /* the same along y (west to east) */
    NoShadow, /* lies flat, or the light goes through it */
    FenceX,   /* a flat thing with gaps (slats, bars) through the middle of its tile, along x */
    FenceY,   /* along y */
    FenceNW,  /* a corner: from the middle of the tile to two of its sides, north (-x) and west (-y) */
    FenceNE,
    FenceSW,
    FenceSE
};
constexpr int ART_FORMS = 13;

/* what the light needs to know of a picture; nothing of it is worked out from the picture's look */
struct ArtLight {
    ArtForm form = ArtForm::Thing;
    int flame = -1; /* what shines: the row of the picture its light comes from, counted from the top */
    /* where it touches the ground, in pixels to the right of and below the middle of its tile: its shadow starts there.
       A picture stands with that middle 8 pixels over its lower edge */
    int stand_x = 0, stand_y = 0;

    bool operator==(const ArtLight &) const = default;
};

struct Art {
    std::string name;
    ArtKind kind = ArtKind::Object;
    int first = 0;       /* the first sprite number */
    int count = 1;       /* the numbers it holds from there */
    int status = 0;      /* an object's animation: the item status that plays it */
    uint32_t blocks = 0; /* a wall: the map flags painted with it, MF_MOVEBLOCK and MF_SIGHTBLOCK */
    ArtLight light;
    /* a character, or an object that is somebody who stands there: the file Sprite Studio draws it from, without folder and
       ending; or none */
    std::string figure = {};

    bool has(int nr) const
    {
        return nr >= first && nr < first + count;
    }
};

const char *art_kind_name(ArtKind k);
/* the word in the file: "thing", "wall", "window", "arch", "door north-south", "door west-east", "no shadow",
   "fence north-south", "fence west-east", "fence north-west" and the other three corners */
const char *art_form_name(ArtForm f);

/* the file's text */
std::string art_toml(const std::vector<Art> &art);
/* from the file's text; false with the reason in `err`, and nothing in `art` */
bool art_from_toml(const std::string &text, std::vector<Art> &art, std::string &err);

/* <graphics>/art.toml. No file is a list without entries; false with the reason in `err`, and nothing in `art`, when it
   cannot be understood. */
bool load_art(const std::string &graphics, std::vector<Art> &art, std::string &err);
/* as a whole or not at all: whoever reads it meanwhile finds the old one. err is empty when it worked */
bool save_art(const std::string &graphics, const std::vector<Art> &art, std::string &err);
