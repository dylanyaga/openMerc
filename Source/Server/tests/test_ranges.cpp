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
 * The record and slot ranges (core/entity/ranges.h): what they visit, in
 * which order, and that a body may change the current record or slot.
 */
#include "testutil.h"

#include <vector>

#include "core/server.h"
#include "fixture.h"

TEST_CASE("ranges: Character::all is every used character from 1, in order")
{
    OpenWorld w;
    std::vector<int> want, got;

    world.chars[0].used = USE_ACTIVE;               /* 0 is never visited */
    world.chars[MAXCHARS - 1].used = USE_NONACTIVE; /* the last one counts */
    for (int n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used != USE_EMPTY) {
            want.push_back(n);
        }
    }
    for (Character co : Character::all()) {
        got.push_back(co.nr());
    }
    REQUIRE(want.size() > 100);
    CHECK(got == want);
}

TEST_CASE("ranges: Item::all is every used item from 1, in order")
{
    OpenWorld w;
    std::vector<int> want, got;

    for (int n = 1; n < MAXITEM; n++) {
        if (world.items[n].used != USE_EMPTY) {
            want.push_back(n);
        }
    }
    for (Item it : Item::all()) {
        got.push_back(it.nr());
    }
    REQUIRE(want.size() > 100);
    CHECK(got == want);
}

TEST_CASE("ranges: a character's slots, filled ones only, as slot and item")
{
    BlankWorld w;
    Character c(1);
    std::vector<std::pair<int, int>> got;

    for (int n = 0; n < MAXINV; n++) {
        c->item[n] = 0;
    }
    for (int n = 0; n < MAXWORN; n++) {
        c->worn[n] = 0;
    }
    for (int n = 0; n < MAXSPELL; n++) {
        c->spell[n] = 0;
    }
    for (int n = 0; n < MAXDEPOT; n++) {
        c->depot[n] = 0;
    }
    for (auto [slot, it] : c.inventory()) {
        got.push_back({slot, it.nr()});
    }
    CHECK(got.empty());

    c->item[0] = 5;
    c->item[7] = 9;
    c->item[MAXINV - 1] = 11;
    c->worn[WN_HEAD] = 12;
    c->spell[MAXSPELL - 1] = 13;
    for (auto [slot, it] : c.inventory()) {
        got.push_back({slot, it.nr()});
    }
    CHECK(got == std::vector<std::pair<int, int>>{{0, 5}, {7, 9}, {MAXINV - 1, 11}});
    got.clear();
    for (auto [slot, it] : c.worn()) {
        got.push_back({slot, it.nr()});
    }
    CHECK(got == std::vector<std::pair<int, int>>{{WN_HEAD, 12}});
    got.clear();
    for (auto [slot, it] : c.spells()) {
        got.push_back({slot, it.nr()});
    }
    CHECK(got == std::vector<std::pair<int, int>>{{MAXSPELL - 1, 13}});
    got.clear();
    for (auto [slot, it] : c.depot()) {
        got.push_back({slot, it.nr()});
    }
    CHECK(got.empty());
    c->depot[0] = 14;
    c->depot[MAXDEPOT - 1] = 15;
    for (auto [slot, it] : c.depot()) {
        got.push_back({slot, it.nr()});
    }
    CHECK(got == std::vector<std::pair<int, int>>{{0, 14}, {MAXDEPOT - 1, 15}});

    /* the body may empty the current slot and fill a later one: the range
       reads the record as it is at each step */
    got.clear();
    for (auto [slot, it] : c.inventory()) {
        got.push_back({slot, it.nr()});
        c->item[slot] = 0;
        if (slot == 0) {
            c->item[3] = 4;
        }
    }
    CHECK(got == std::vector<std::pair<int, int>>{{0, 5}, {3, 4}, {7, 9}, {MAXINV - 1, 11}});
}
