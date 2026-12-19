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
 * What hovering an item shows: its name, description, condition and a table
 * of what it requires and gives, compared with what the viewer wears in the
 * slot it would take. Built without side effects (no chat lines), so a
 * client may ask as often as it likes.
 */
#ifndef OPENMERC_ITEM_INFO_H
#define OPENMERC_ITEM_INFO_H

#include <vector>

#include "core/entity/character.h"
#include "core/entity/item.h"

struct ItemInfoRow {
    char label[21] = {};
    int required = 0; /* the least needed to wear or use it */
    int modifier = 0; /* what it adds while worn (power: the power) */
    int active = 0;   /* what it adds while active */
    int diff[2] = {}; /* modifier minus what is worn in the compared slot, per column */
    bool unmet = false;
};

struct ItemInfoData {
    bool found = false;
    char name[41] = {};
    char condition[41] = {};
    char description[201] = {};
    int columns = 0;               /* 0 none, 1 one slot (or weapon + shield), 2 the two ring slots */
    char compare_with[2][41] = {}; /* the worn item each column is measured against; "" = empty */
    std::vector<ItemInfoRow> rows;
};

/* how worn an item in damage state 0..4 is, in words; "" for any other */
const char *damage_text(int damage_state);

/* what viewer is told about it: the stat rows follow the Identify order and
   show whatever the item or the compared worn items give */
ItemInfoData describe_item(Character viewer, Item it);

/* connection nr gets the answer as one ItemInfo (only request and found when it is
   not found; a table too long for a message loses its last rows) */
void send_item_info(int nr, unsigned int request, const ItemInfoData &info);

#endif
