/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* A character among those of the game: a set of sprite numbers for its pictures and an entry in the list of art
   (Resources/Graphics), which says what figure it is drawn from. Studio and the client go by that. */
#ifndef FIGURES_IN_GAME_H
#define FIGURES_IN_GAME_H

#include <string>

#include "draw/character_set.h"

struct InGame {
    int first = 0;    /* the number of the character's first picture; 0: it is not in the game */
    std::string name; /* what Studio calls it */
    int places = 0;   /* how many more characters the game has room for */
};

/* looks it up. `figure`: the name of the figure's file, without folder and ending. False with err when the list can't
   be read. */
bool find_in_game(const std::string &graphics, const std::string &figure, InGame &out, std::string &err);

/* Puts the pictures there: over those it has, or into a set of its own as `name`. Nothing is changed when they can't be
   written. `out` is where it is now. */
bool put_in_game(const PictureSet &pictures, const std::string &graphics, const std::string &figure,
                 const std::string &name, InGame &out, std::string &err);

#endif
