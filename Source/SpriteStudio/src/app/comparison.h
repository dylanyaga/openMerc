/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A character of the game that stands beside ours, to compare them. */
#ifndef FIGURES_COMPARISON_H
#define FIGURES_COMPARISON_H

#include <string>
#include <vector>

#include "app/textures.h"
#include "draw/character_set.h"
#include "edit/in_game.h"

class Comparison {
  public:
    explicit Comparison(std::string graphics_folder) : graphics(std::move(graphics_folder))
    {}

    /* the one with this sprite (characters/templar_m); "" for nobody */
    bool with(const std::string &sprite, std::string &err);
    const std::string &sprite() const
    {
        return compared;
    }
    const PictureSet &pictures() const
    {
        return original;
    }
    /* who it is, in a panel; true when another is to be chosen */
    bool panel(Textures &textures, std::string &err);
    /* the dialog comes up: looks up which characters the game has */
    void begin();
    /* the dialog with all there are to choose from */
    void choose(Textures &textures, std::string &err);

  private:
    std::string graphics;
    PictureSet original;
    std::string compared; /* its sprite */
    std::string name;     /* what the game calls it */
    std::vector<GameCharacter> all;
    std::string problem; /* why there are none */
};

#endif
