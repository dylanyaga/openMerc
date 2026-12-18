/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The experience poles (the server's explorer points) as a model without a window: each pole owns one bit of the 128
   a character keeps (data slots 0..3 are four words of 32 bits, of which a pole sets its own) and gives a share of
   the experience in slot 4. Players who have used it carry the bit, so a pole keeps its bit for good. */
#ifndef STUDIO_POLES_H
#define STUDIO_POLES_H

#include <string>
#include <vector>
#include "world/item_family.h"
#include "world/map_data.h"

inline constexpr size_t POLE_WORDS = 4, POLE_EXP = 4; /* data slots 0..3: the bit's word, slot 4: the experience */
inline constexpr int POLE_BITS = 128;
inline constexpr int POLE_SPRITE = 1090;

/* the bit a pole's item or template holds: 0..127, -1 when it holds none, -2 when it holds several */
int pole_bit(const TomlTable &item);
/* data slots 0..3 for bit n (0..127) */
void set_pole_bit(TomlTable &item, int bit);
/* the average experience */
inline int64_t pole_exp(const TomlTable &item)
{
    return item_slot(item, POLE_EXP);
}
/* the legacy name for a bit: "Explotation Point 2048", "Explotation Point 0/1024", ... (the spelling is the content's) */
std::string pole_name(int bit);

/* what a player gets for using it, before the cap of a tenth of their total experience: half the average plus a roll
   below the average (teleport.cpp explorer_point_use), then a little more (up to a tenth of that) */
int64_t pole_least(int64_t average);
int64_t pole_most(int64_t average);

enum class PoleProblem {
    None,
    NoBit,     /* no bit set: nothing is remembered, so it pays out every time it is used */
    ManyBits,  /* several bits in its words */
    SharedBit, /* another pole has the same bit: using one counts as having used the other */
    NoExp      /* no experience to give */
};

struct PoleInfo {
    int item; /* index into map.items */
    int bit;  /* see pole_bit */
    int64_t exp;
    PoleProblem problem = PoleProblem::None;
};

/* every pole on the map, in item order, with what is wrong with it */
std::vector<PoleInfo> poles(const MapData &map);
const char *pole_problem_text(PoleProblem p);
/* the smallest bit no placed pole and no pole template has, or -1 when all 128 are taken */
int next_free_pole_bit(const MapData &map);

#endif
