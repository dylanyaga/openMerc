/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the pictures are to the light: walls, windows, shut doors, and where a lamp's flame is. The graphics folder's
   art.toml says so (Common/art_text.h; Studio edits it); a picture it does not name is a thing. */
#ifndef OPENMERC_CLIENT_ART_FORMS_H
#define OPENMERC_CLIENT_ART_FORMS_H

#include <string>
#include <vector>
#include "Common/art_text.h"
#include "gfx/render.h"

class ArtForms {
  public:
    /* from the file; false with the reason in `err` */
    bool load(const std::string &file, std::string &err);
    void set(const std::vector<Art> &art);

    ArtForm form(int sprite) const
    {
        return at(sprite).form;
    }
    /* how high the picture fills its tile, in pixels; 0: it does not */
    int box(int sprite, const SpriteShape &shape) const;
    /* the row of the picture its light comes from; the middle of it where the file does not say */
    int flame(int sprite, const SpriteShape &shape) const;
    /* the picture as what throws a shadow */
    Caster caster(int sprite) const;

  private:
    ArtLight at(int sprite) const
    {
        return sprite >= 0 && sprite < (int)known_.size() ? known_[(size_t)sprite] : ArtLight();
    }
    /* the way a fence runs, FENCE_* (gfx/fx_bits.h); 0: it is none */
    int fence(int sprite) const;
    std::vector<ArtLight> known_; /* by sprite number */
};

#endif
