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
 * The shrine of change (item_shrines.cpp, ShrineOfChangeKind): offered a
 * potion of life, a Templar or Harakim with both class attributes at 90
 * becomes an Archtemplar or Archharakim; offered a greater healing or mana
 * potion, a Mercenary with them at 60 becomes a Warrior or Sorcerer; the
 * new template depends on the sex. Every case's text and the template it
 * ends with, by race, sex, potion and each attribute just below or at its
 * need.
 */
#include "testutil.h"

#include "core/server.h"
#include "app/game.h"
#include "game/items/kinds/item_kind.h"
#include "characterize.h"

TEST_CASE("shrine of change: who becomes what, and what everyone else is told")
{
    OpenWorld w;
    srandom(1);
    game().item_pool.init();
    Listener la(MAXPLAYER - 2);
    const int pl = 1;
    la.attach(pl);
    const struct character keep = world.chars[pl];
    const int shrine = STATS_ITEM1 + 10, potion = STATS_ITEM1 + 11;
    world.items[shrine].used = USE_ACTIVE;
    world.items[shrine].driver = IDR_SHRINEOFCHANGE;
    std::string all;

    const unsigned long long races[] = {KIN_TEMPLAR, KIN_HARAKIM, KIN_MERCENARY, KIN_SEYAN_DU};
    const int potions[] = {IT_LIFEPOTION, IT_GREATERHEAL, IT_GREATERHEAL2, IT_GREATERMANA, IT_GREATERMANA2, 1, -1, 0};
    for (unsigned long long race : races) {
        for (int male = 0; male < 2; male++) {
            for (int pot : potions) {
                for (int a = 0; a < 16; a++) { /* each attribute 59, 60, 89 or 90 */
                    world.chars[pl] = keep;
                    la.attach(pl);
                    Character c(pl);
                    c->kindred = (unsigned int)(race | (male ? KIN_MALE : KIN_FEMALE));
                    const int vals[4] = {59, 60, 89, 90};
                    c->attrib[AT_AGIL][ST_BARE] = (unsigned char)vals[a & 3];
                    c->attrib[AT_STREN][ST_BARE] = (unsigned char)vals[(a >> 2) & 3];
                    c->attrib[AT_WILL][ST_BARE] = (unsigned char)vals[a & 3];
                    c->attrib[AT_INT][ST_BARE] = (unsigned char)vals[(a >> 2) & 3];
                    if (pot > 0) {
                        world.items[potion] = world.item_templates[pot];
                        world.items[potion].temp = (unsigned short)pot;
                        world.items[potion].used = USE_ACTIVE;
                        c->citem = potion;
                    } else {
                        c->citem = pot < 0 ? 0x80000000 | 100 : 0;
                    }
                    int r = item_kind(IDR_SHRINEOFCHANGE).use(c, Item(shrine));
                    all += std::to_string(r) + " " + std::to_string((int)c->temp) + " " + la.text() + "|";
                }
            }
        }
    }
    world.chars[pl] = keep;
    INFO(all.substr(0, 2000));
    CHECK(all.find("truly worthy to become a Archtemplar") != std::string::npos);
    CHECK(all.find("truly worthy to become a Sorcerer") != std::string::npos);
    CHECK(all.find("Your intuition is too low") != std::string::npos);
    Digest d;
    for (char ch : all) {
        d.add(ch);
    }
    CHECK(d.h == 17606192231969051404ULL);
}
