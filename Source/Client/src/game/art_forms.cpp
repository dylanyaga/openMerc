/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include "game/art_forms.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include "gfx/fx_bits.h"

bool ArtForms::load(const std::string &file, std::string &err)
{
    std::ifstream in(file, std::ios::binary);
    std::stringstream text;
    std::vector<Art> art;

    text << in.rdbuf();
    if (!in) {
        err = file + ": cannot be read";
        return false;
    }
    if (!art_from_toml(text.str(), art, err)) {
        err = file + ": " + err;
        return false;
    }
    set(art);
    return true;
}

void ArtForms::set(const std::vector<Art> &art)
{
    known_.clear();
    for (const Art &a : art) {
        if (a.light == ArtLight()) {
            continue; /* as what the file does not name */
        }
        if ((int)known_.size() < a.first + a.count) {
            known_.resize((size_t)(a.first + a.count));
        }
        for (int nr = a.first; nr < a.first + a.count; nr++) {
            const bool open = nr > a.first && (a.light.form == ArtForm::DoorX || a.light.form == ArtForm::DoorY);

            known_[(size_t)nr] = a.light;
            if (open) {
                known_[(size_t)nr].form = ArtForm::Thing;
            }
        }
    }
}

int ArtForms::box(int sprite, const SpriteShape &shape) const
{
    const ArtForm f = form(sprite);

    /* its top is a tile too, 16 pixels from corner to corner */
    return f == ArtForm::Wall || f == ArtForm::Window || f == ArtForm::Arch ? std::max(0, shape.height - 16 - shape.top)
                                                                            : 0;
}

int ArtForms::fence(int sprite) const
{
    switch (form(sprite)) {
    case ArtForm::FenceX:
        return FENCE_NORTH | FENCE_SOUTH;
    case ArtForm::FenceY:
        return FENCE_WEST | FENCE_EAST;
    case ArtForm::FenceNW:
        return FENCE_NORTH | FENCE_WEST;
    case ArtForm::FenceNE:
        return FENCE_NORTH | FENCE_EAST;
    case ArtForm::FenceSW:
        return FENCE_SOUTH | FENCE_WEST;
    case ArtForm::FenceSE:
        return FENCE_SOUTH | FENCE_EAST;
    default:
        return 0;
    }
}

Caster ArtForms::caster(int sprite) const
{
    const ArtLight l = at(sprite);

    return {sprite, fence(sprite), l.stand_x, l.stand_y};
}

int ArtForms::flame(int sprite, const SpriteShape &shape) const
{
    const int row = at(sprite).flame;

    return row >= 0 ? row : (shape.top + shape.bottom) / 2;
}
