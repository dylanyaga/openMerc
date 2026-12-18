/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The layout that will replace data[] and text[]: every named slot of core/char_slots.h has a field, no two fields of
   one owner share an old slot (except the pairs the layout splits), and no list runs past data[]. */
#include "testutil.h"

#include <cstring>
#include <map>
#include <string>

#include "core/char_layout.h"
#include "core/server.h"

using namespace char_layout;

static const OldSlot *find(const char *name)
{
    for (const OldSlot &o : old_slots) {
        if (!strcmp(o.field, name)) {
            return &o;
        }
    }
    return nullptr;
}

TEST_CASE("char layout: every named slot has a field of its own kind or is renamed on purpose")
{
    /* old accessor -> where it went (a split, a move to the corpse, or gone) */
    const std::map<std::string, std::string> renamed = {
            {"killed_by", "killed_by_character"},
            {"corpse_owner", "owner"},
            {"corpse_age", "age"},
            {"corpse_was_player", "was_player"},
            {"no_sleep", "awake"},
            {"db_number", ""},
            {"save_index", ""},
    };
    std::string missing;
#define X(name, slot)                                                                                                  \
    if (!find(#name) && !renamed.count(#name)) {                                                                       \
        missing += std::string(#name) + " ";                                                                           \
    }
    CHAR_SLOTS(X)
#undef X
    CHECK(missing == "");
    for (const auto &[from, to] : renamed) {
        bool known = to.empty() || find(to.c_str()) != nullptr;
        CHECK(known == true);
    }
}

TEST_CASE("char layout: lists stay inside data[] and an owner's fields do not overlap")
{
    const std::map<std::string, std::string> split = {
            {"killed_by_character", "killed_by_template"}, {"riddler", "purple_asked"}, {"arena_fight", "kills_below"}};
    for (const OldSlot &a : old_slots) {
        CHECK(a.first >= 0);
        CHECK(a.first + a.count <= MAXCHDATA);
        for (const OldSlot &b : old_slots) {
            if (&a >= &b || a.owner != b.owner) {
                continue;
            }
            bool overlap = a.first < b.first + b.count && b.first < a.first + a.count;
            bool sibling = false;
            for (const auto &[x, y] : split) {
                sibling = sibling || (x == a.field && y == b.field) || (x == b.field && y == a.field);
            }
            INFO(a.field << " and " << b.field);
            bool fine = !overlap || sibling;
            CHECK(fine == true);
        }
    }
}
