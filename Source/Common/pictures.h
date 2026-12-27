/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The sprites the server's own code shows, by name. All others are named by the content: a kind of item says itself what it
   looks like. A name here has to be in the folder of sprites (a test looks). */
#pragma once

#include <cstddef>

#define PICTURES(X)                                                                                                    \
    /* worn things a player is too far away to see */                                                                  \
    X(unseen_place, "interface/unseen_place")                                                                          \
    /* money, by its amount (game/items/coins.h) */                                                                    \
    X(silver_1, "items/money/silver_1")                                                                                \
    X(silver_10, "items/money/silver_10")                                                                              \
    X(gold_1, "items/money/gold_1")                                                                                    \
    X(gold_10, "items/money/gold_10")                                                                                  \
    X(gold_100, "items/money/gold_100")                                                                                \
    X(gold_1000, "items/money/gold_1000")                                                                              \
    X(gold_10000, "items/money/gold_10000")                                                                            \
    /* the spells that lie on somebody, as their window shows them: a spell's sprite[1] */                             \
    X(light, "icons/light")                                                                                            \
    X(protection, "icons/protection")                                                                                  \
    X(enhance_weapon, "icons/enhance_weapon")                                                                          \
    X(bless, "icons/bless")                                                                                            \
    X(curse, "icons/curse") /* a warcry's fear too */                                                                  \
    X(recall, "icons/recall")                                                                                          \
    X(stun, "icons/stun")             /* a warcry's too */                                                             \
    X(item_spell, "icons/item_spell") /* what an item casts, when it names no picture */                               \
    X(guardian_angel, "icons/guardian_angel")                                                                          \
    X(magic_shield, "icons/magic_shield")                                                                              \
    X(exhaustion, "icons/exhaustion")                                                                                  \
    /* the belt that is found once in ten thousand times */                                                            \
    X(rainbow_belt, "items/belts/rainbow.1")                                                                           \
    /* these two die with a cry of their own */                                                                        \
    X(grolm, "characters/grolm")                                                                                       \
    X(gargoyle, "characters/gargoyle")

enum class Picture {
#define X(id, name) id,
    PICTURES(X)
#undef X
};

inline constexpr const char *PICTURE_NAMES[] = {
#define X(id, name) name,
        PICTURES(X)
#undef X
};

/* its name: the folders and the file under Resources/Sprites */
constexpr const char *name_of(Picture p)
{
    return PICTURE_NAMES[(size_t)p];
}
