/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The groups a record's form is folded into, so a form shows a few headings and not sixty fields at once. A field
   is in one group by its name (and, for the many npc_* and state_* ones, its prefix); a field nobody named is in
   "Other", so a new field is never lost. */
#ifndef STUDIO_FIELD_GROUPS_H
#define STUDIO_FIELD_GROUPS_H

#include <string>
#include <vector>
#include "world/field_labels.h"

enum class FieldGroup {
    Identity,
    Look,
    WhatItDoes, /* an item's driver, its data and the numbers that go with it */
    Place,
    Stats,
    Bonuses, /* what an item adds to its wearer */
    Inventory,
    Flags,
    WearAndAge,
    Speech,
    Behaviour,
    State,   /* what a computer-run character remembers while it plays */
    Player,  /* what only a player's record holds, and a body's */
    Runtime, /* what the game keeps while it runs: times, targets, actions */
    Other
};

FieldGroup field_group(RecordKind kind, const std::string &key);
/* the groups a kind's form shows, in order (Other last) */
const std::vector<FieldGroup> &group_order(RecordKind kind);
const char *group_title(FieldGroup g);
/* whether the form starts with the group open */
bool group_starts_open(FieldGroup g);

#endif
