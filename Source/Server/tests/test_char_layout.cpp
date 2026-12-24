/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The layout of a character's own fields (core/char_layout.h): no list runs past the old data[] or text slots, a
   field's name is the owner's alone, and the fields of one owner that were in the same old slot are the ones the
   layout means to keep apart. */
#include "testutil.h"

#include <cstring>
#include <set>
#include <string>

#include "core/char_layout.h"
#include "core/server.h"

using namespace char_layout;

TEST_CASE("char layout: every field fits the old slots it came from and has its own name")
{
    std::set<std::string> names;

    for (const OldSlot &o : old_slots) {
        const std::string column = layout_column_name(o);

        CHECK(names.insert(column).second == true);
        if (o.first == NO_OLD_SLOT) {
            continue; /* younger than the slots */
        }
        CHECK(o.first >= 0);
        if (o.kind == 'i') {
            CHECK(o.first + o.count <= MAXCHDATA);
        } else {
            CHECK(o.first < MAXCHTEXT);
        }
    }
}

TEST_CASE("char layout: the old slots two fields of one owner shared are the ones kept apart on purpose")
{
    const char *const apart[][2] = {
            {"killed_by_character", "killed_by_template"},
            {"riddler", "purple_asked"},
            {"lab_player", "spawned_by"},
            {"lab_player", "candle_day"},
            {"spawned_by", "candle_day"},
            {"name_request", "afk_text"},
    };

    for (const OldSlot &a : old_slots) {
        for (const OldSlot &b : old_slots) {
            if (&a >= &b || a.owner != b.owner || a.kind != b.kind || a.first == NO_OLD_SLOT) {
                continue;
            }
            const bool overlap =
                    a.kind == 'i' ? a.first < b.first + b.count && b.first < a.first + a.count : a.first == b.first;
            bool sibling = false;

            for (const auto &pair : apart) {
                sibling = sibling || (!strcmp(pair[0], a.field) && !strcmp(pair[1], b.field)) ||
                          (!strcmp(pair[0], b.field) && !strcmp(pair[1], a.field));
            }
            const std::string who = std::string(a.field) + " and " + b.field;
            INFO(who);
            const bool fine = !overlap || sibling;

            CHECK(fine == true);
        }
    }
}
