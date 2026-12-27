/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * What an amount of money (in silver) looks like: lying on the ground, in the hand and in a grave.
 */
#ifndef OPENMERC_COINS_H
#define OPENMERC_COINS_H

#include "Common/pictures.h"

struct CoinPile {
    int from; /* this much and more */
    Picture picture;
    const char *description;
};

inline constexpr CoinPile COIN_PILES[] = {
        {1000000, Picture::gold_10000, "A huge pile of gold coins"},
        {100000, Picture::gold_1000, "A very large pile of gold coins"},
        {10000, Picture::gold_100, "A large pile of gold coins"},
        {1000, Picture::gold_10, "A small pile of gold coins"},
        {100, Picture::gold_1, "Some gold coins"},
        {10, Picture::silver_10, "A pile of silver coins"},
        {3, Picture::silver_1, "A few silver coins"},
        {2, Picture::silver_1, "A couple of silver coins"},
        {1, Picture::silver_1, "A lonely silver coin"},
};

/* the pile for an amount above 0 */
constexpr const CoinPile &coin_pile(int money)
{
    const CoinPile *pile = COIN_PILES;

    while (money < pile->from && pile + 1 != COIN_PILES + sizeof(COIN_PILES) / sizeof(CoinPile)) {
        pile++;
    }
    return *pile;
}

#endif
