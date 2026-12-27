/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* A character among those of the game: sprite numbers for its pictures and an entry in the list of art
   (Resources/Graphics), which says what figure it is drawn from. Studio and the client go by that. */
#ifndef FIGURES_IN_GAME_H
#define FIGURES_IN_GAME_H

#include <string>
#include <vector>

#include "Common/art_text.h"
#include "draw/character_set.h"

/* As what: one figure can be both, and each is an entry of its own. */
enum class CastAs {
    Character, /* somebody who walks about, with all the pictures of a set */
    InChains   /* a thing that stands there: a picture for each wall he can hang on */
};

struct InGame {
    int first = 0;    /* the number of its first picture; 0: it is not in the game */
    std::string name; /* what Studio calls it */
    int places = 0; /* how many more characters the game has room for; of things that stand there: 1 if one has room */
};

/* The characters the list of art names, by number: not every picture where a set could begin is one of them (the walls of
   the mines begin at such a number). None with err when the list can't be read. */
std::vector<Art> characters_of_game(const std::string &graphics, std::string &err);

/* the pictures for it; none if the figure can't be that */
PictureSet draw_cast(const Figure &figure, const PoseSet &poses, CastAs as);
/* what a new one is called */
std::string cast_name(const Figure &figure, CastAs as);

/* looks it up. `figure`: the name of the figure's file, without folder and ending. False with err when the list can't
   be read. */
bool find_in_game(const std::string &graphics, const std::string &figure, CastAs as, InGame &out, std::string &err);

/* Puts the pictures of draw_cast() there: over those it has, or under numbers of its own as `name`. Nothing is changed
   when they can't be written. `out` is where it is now. */
bool put_in_game(const PictureSet &pictures, const std::string &graphics, const std::string &figure, CastAs as,
                 const std::string &name, InGame &out, std::string &err);

#endif
