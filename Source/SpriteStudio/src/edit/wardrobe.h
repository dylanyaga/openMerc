/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What there is to put on: the pieces in the folder `wardrobe`, and the presets, whole looks with the shape of a body.
   Each is a file of its own (look_toml), so a new one needs no change here. */
#ifndef FIGURES_WARDROBE_H
#define FIGURES_WARDROBE_H

#include <string>
#include <vector>

#include "figure/figure.h"

class Wardrobe {
  public:
    /* reads both from the folder with the figures; what can't be read is left out, and err names the first of it */
    bool load(const std::string &figures, std::string &err);

    /* the pieces for a place that somebody of this kind can wear, by name */
    std::vector<const Figure *> pieces(Place place, BodyKind kind) const;
    const std::vector<Figure> &presets() const
    {
        return looks;
    }
    /* whose file it would go into: an emblem's, another piece's, or nobody's */
    enum class Named {
        No,
        Emblem,
        Clothes
    };
    Named piece_named(const std::string &name) const;
    /* An emblem somebody drew becomes a piece, instead of the emblem there is; never instead of clothes. */
    bool save_emblem(const Figure &look, std::string &err);

    bool has_preset(const std::string &name) const;
    /* what he looks like becomes a preset of this name, instead of the one there is */
    bool save_preset(const Figure &figure, const std::string &name, std::string &err);

  private:
    std::string preset_path(const std::string &name) const;
    std::string piece_path(const std::string &name) const;

    std::string folder;
    std::vector<Figure> things, looks;
};

#endif
