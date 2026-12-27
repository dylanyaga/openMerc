/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* A character among the sprites of the game (Resources/Sprites): a folder of pictures with a file that says what figure
   it is drawn from, and a block of numbers. Studio and the client go by that. */
#ifndef FIGURES_IN_GAME_H
#define FIGURES_IN_GAME_H

#include <string>
#include <vector>

#include "Common/sprite_numbers.h"
#include "draw/character_set.h"

/* As what: one figure can be both, and each is a sprite of its own. */
enum class CastAs {
    Character, /* somebody who walks about, with all the pictures of a set */
    InChains   /* a thing that stands there: a picture for each wall he can hang on */
};

struct InGame {
    int first = 0;    /* the number of its first picture; 0: it is not in the game */
    std::string name; /* what Studio calls it */
    int places = 0; /* how many more characters the game has room for; of things that stand there: 1 if one has room */
};

/* a character of the game */
struct GameCharacter {
    int first = 0; /* the number of its first picture */
    std::string name;
};

/* The game's characters, by number. None with err when the sprites can't be read. */
std::vector<GameCharacter> characters_of_game(const std::string &graphics, std::string &err);

/* the pictures for it; none if the figure can't be that */
PictureSet draw_cast(const Figure &figure, const PoseSet &poses, CastAs as);
/* what a new one is called */
std::string cast_name(const Figure &figure, CastAs as);

/* looks it up. `figure`: the name of the figure's file, without folder and ending. False with err when the sprites can't
   be read. */
bool find_in_game(const std::string &graphics, const std::string &figure, CastAs as, InGame &out, std::string &err);

/* Puts the pictures of draw_cast() there: over those it has, or as a sprite and under numbers of its own, called `name`.
   Nothing is changed when they can't be written. `out` is where it is now. */
bool put_in_game(const PictureSet &pictures, const std::string &graphics, const std::string &figure, CastAs as,
                 const std::string &name, InGame &out, std::string &err);

#endif
