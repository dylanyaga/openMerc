/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What a god, staff member or player is told: #info, #iinfo, #tinfo, #who, #unique, the character looks (GodLook). */

#include "core/server.h"
#include "core/helper.h"
#include "game/characters/do.h"
#include "game/god/god.h"

void god_info(Character cn, Character co)
{
    int t;
    /* CS, 991128: Support for different levels of #INFO */
    char cnum_str[20], pos_str[30], temp_str[20], need_str[20];
    int pos_x, pos_y;
    int pts;

    if (!co.sane()) {
        cn.log(0, "There's no such character.\n");
        return;
    }

    if ((co.sane() && !co.is_player()) && !(cn.is_god() || cn.is_imp() || cn.is_usurp())) {
        cn.log(0, "Access denied.\n");
        return;
    }

    if (co.is_god() && !cn.is_god()) {
        cn.log(0, "Access denied.\n");
        return;
    }

    co.identify_to(cn);
    /* CS, 991127: No position for invis Imps, no char num to staff */
    if (cn.is_imp() || cn.is_usurp()) {
        sprintf(cnum_str, " (%d)", co.nr());
    } else {
        cnum_str[0] = '\0';
    }
    pos_x = co->x;
    pos_y = co->y;
    if (!cn.is_imp() && !cn.is_usurp() && (co.has(CF_INVISIBLE | CF_NOWHO) && co.invis_level() > cn.invis_level())) {
        pos_x = pos_y = 0;
    }
    if (pos_x != 0 || pos_y != 0) {
        sprintf(pos_str, " Pos=%d,%d.", pos_x, pos_y);
    } else {
        pos_str[0] = '\0';
    }
    /* CS, 991127: Display exp/exp to next level or template number */
    pts = co->points_tot;
    strcpy(need_str, int2str(Ranks::to_next(pts)));
    if (co.is_player()) {
        cn.log(2, "%s %s%s%s Pts/need=%s/%s.\n", who_rank_name[Ranks::rank_of(pts)], co->name, cnum_str, pos_str,
               int2str(pts), need_str);
    } else {
        if (cn.is_imp() || cn.is_usurp()) {
            sprintf(temp_str, " Temp=%d", co->temp);
        } else {
            temp_str[0] = '\0';
        }
        cn.log(2, "%s %s%s%s%s.\n", who_rank_name[Ranks::rank_of(pts)], co->name, cnum_str, pos_str, temp_str);
    }
    cn.log(2, "HP=%d/%d, End=%d/%d, Mana=%d/%d.\n", co->a_hp / 1000, co->hp[ST_TOTAL], co->a_end / 1000,
           co->end[ST_TOTAL], co->a_mana / 1000, co->mana[ST_TOTAL]);
    cn.log(2, "Speed=%d. Gold=%d.%02dG (%d.%02dG).\n", co->speed, co->gold / 100, co->gold % 100,
           co->data[CHD_BANK] / 100, co->data[CHD_BANK] % 100);
    if (co.is_player() && co.is_purple() && co->data[CHD_ATTACKTIME]) {
        if (cn.is_imp() &&
            (Character(co.data(CHD_ATTACKVICT)).sane() && Character(co.data(CHD_ATTACKVICT)).is_player())) {
            cn.log(0, "Last PvP attack: %s, against %s.\n", ago_string(globals()->ticker - co->data[CHD_ATTACKTIME]),
                   Character(co->data[CHD_ATTACKVICT])->name);
        } else {
            cn.log(0, "Last PvP attack: %s.\n", ago_string(globals()->ticker - co->data[CHD_ATTACKTIME]));
        }
    }
    if (cn.is_imp() || cn.is_usurp()) {
        if (co.is_player()) {
            cn.log(3, "Killed %d NPCs below rank, %d NPCs at rank, %d NPCs above rank.\n", co->data[CHD_KILLS_BELOW],
                   co->data[CHD_KILLS_AT], co->data[CHD_KILLS_ABOVE]);
            cn.log(3, "Killed %d players outside arena, killed %d shopkeepers.\n", co->data[CHD_PLAYERKILLS],
                   co->data[CHD_SHOPKILLS]);
            cn.log(3, "BS: Killed %d NPCs below rank, %d NPCs at rank, %d NPCs above rank, %d candles returned.\n",
                   co->data[CHD_BSKILLS_BELOW], co->data[CHD_BSKILLS_AT], co->data[CHD_BSKILLS_ABOVE],
                   co->data[CHD_CANDLES]);
        }
        cn.log(3, "Armor=%d, Weapon=%d. Alignment=%d.\n", co->armor, co->weapon, co->alignment);
        cn.log(3, "Group=%d (%d), Single Awake=%d, Spells=%d.\n", co->data[CHD_GROUP], co.group_active(),
               co->data[CHD_AWAKE], co->data[CHD_QUEUEDSPELLS]);
        cn.log(3, "Luck=%d, Gethit_Dam=%d.\n", co->luck, co->gethit_dam);
        cn.log(3, "Current Online Time: %dd %dh %dm %ds, Total Online Time: %dd %dh %dm %ds.\n",
               co->current_online_time / hours(24), co->current_online_time / hours(1) % 24,
               co->current_online_time / minutes(1) % 60, co->current_online_time / (TICKS) % 60,
               co->total_online_time / hours(24), co->total_online_time / hours(1) % 24,
               co->total_online_time / minutes(1) % 60, co->total_online_time / (TICKS) % 60);

        if ((co.sane() && !co.is_player()) && co->data[NPD_DIEAT]) {
            t = co->data[NPD_DIEAT] - globals()->ticker;
            t /= TICKS;
            cn.log(3, "Will self destruct in %dm %ds.\n", t / 60, t % 60);
        }
    }
    return;
}

void god_iinfo(Character cn, int in)
{
    if (!Item(in).sane()) {
        cn.log(0, "Argument out of bounds.\n");
        return;
    }
    if (!Item(in).used()) {
        cn.log(0, "There's no such item.\n");
        return;
    }

    Item(in).identify_to(cn, 0);
    cn.log(1, "Owner: %s (%d), Position %d,%d.\n", Character(Item(in)->carried)->name, Item(in)->carried, Item(in)->x,
           Item(in)->y);
    return;
}

void god_tinfo(Character cn, int temp)
{
    int in;

    if (!ItemTemplate(temp).sane() || !ItemTemplate(temp)->used) {
        cn.log(0, "There's no such item.\n");
        return;
    }

    for (in = 1; in < MAXITEM; in++) {
        if (Item(in)->used == USE_EMPTY) {
            continue;
        }
        if (Item(in)->temp == temp) {
            break;
        }
    }

    if (in == MAXITEM) {
        cn.log(1, "No %s is in the game.\n", ItemTemplate(temp)->name);
        return;
    }

    Item(in).identify_to(cn, 0);
    cn.log(1, "Owner: %s (%d), Position %d,%d (%d).\n", Character(Item(in)->carried)->name, Item(in)->carried,
           Item(in)->x, Item(in)->y, in);
}

void god_unique(Character cn)
{
    static int unique[60] = {280, 281, 282, 283, 284, 285, 286, 287, 288, 289, 290, 291, 292, 525, 526,
                             527, 528, 529, 530, 531, 532, 533, 534, 535, 536, 537, 538, 539, 540, 541,
                             542, 543, 544, 545, 546, 547, 548, 549, 550, 551, 552, 553, 554, 555, 556,
                             572, 573, 574, 575, 576, 577, 578, 579, 580, 581, 582, 583, 584, 585, 586};
    int owner[60];
    int n;

    for (n = 0; n < 60; n++) {
        owner[n] = 0;
    }

    for (Item it : Item::all()) {
        for (n = 0; n < 60; n++) {
            if (it->temp == unique[n]) {
                owner[n] = it->carried;
            }
        }
    }

    for (n = 0; n < 60; n++) {
        cn.log(2, "%-25.25s: %.10s (%d)\n", ItemTemplate(unique[n])->name, Character(owner[n])->name, owner[n]);
    }
}

char *int2str(int val)
{
    static char buf[256];

    if (val < 99 * 1000) {
        sprintf(buf, "%d", val);
    } else if (val < 99 * 1000 * 1000) {
        sprintf(buf, "%dK", val / 1000);
    } else {
        sprintf(buf, "%dM", val / 1000000);
    }

    return buf;
}

void god_who(Character cn)
{
    int n, players, font, showarea;

    players = 0;
    cn.log(3, "-----------------------------------------------\n");
    for (Character co : Character::all()) {
        if (!co.active()) {
            continue;
        } else if (!co.is_player()) {
            if (!co.is_usurp()) {
                continue;
            }
            if (!(cn.is_god() || cn.is_imp())) {
                continue;
            }
            font = 3; // Usurped mobs are blue for imps
        } else if (co.is_invisible()) {
            if (cn.invis_level() < co.invis_level()) {
                continue;
            }
            font = 0; // Invisible chars are red for highers
        } else if (co.has(CF_NOWHO)) {
            if (!cn.has(CF_IMP | CF_GOD)) {
                continue;
            }
            // only imps below this point
            font = 3; // NOWHO'd chars are blue for imps
        } else if (co.is_staff() || co.is_god()) {
            // staff and gods are green for everyone
            font = 2;
        } else {
            font = 1; // all others yellow
        }
        players++;

        showarea = 1;
        if (co.is_god() && !cn.is_god()) {
            showarea = 0;
        }
        if ((co->kindred & KIN_PURPLE) && !cn.has(CF_GOD | CF_IMP | CF_USURP)) {
            showarea = 0;
        }

        cn.log(font, "%4d: %-10.10s%c%c%c %-8.8s %.18s\n", co.nr(), co->name, co.is_purple() ? '*' : ' ',
               co.has(CF_POH) ? '+' : ' ', co.has(CF_POH_LEADER) ? '+' : ' ', int2str(co->points_tot),
               !showarea ? "--------" : co.area_name(0));
    }
    /* list player's GC and thralls, if any */
    for (n = 1; n < MAXCHARS; n++) {
        if (Character(n).is_player()) {
            continue;
        }
        if (Character(n)->data[CHD_MASTER] != cn.nr()) {
            continue;
        }
        cn.log(3, "%.5s %-10.10s%c%c%c %.23s\n", who_rank_name[Character(n).rank()], Character(n)->name,
               Character(n).is_purple() ? '*' : ' ', Character(n).has(CF_POH) ? '+' : ' ',
               Character(n).has(CF_POH_LEADER) ? '+' : ' ', Character(n).area_name(0));
    }
    cn.log(3, "-----------------------------------------------\n");
    cn.log(1, "%3d player%s online.\n", players, (players > 1) ? "s" : "");
}

void god_implist(Character cn)
{
    int players, showarea;

    players = 0;
    cn.log(3, "-----------------------------------------------\n");
    for (Character co : Character::all()) {
        if (!co.is_player()) {
            continue;
        }
        if (!co.is_imp()) {
            continue;
        }
        players++;

        showarea = 1;
        if (co.is_god() && !cn.is_god()) {
            showarea = 0;
        }
        if ((co->kindred & KIN_PURPLE) && !cn.has(CF_GOD | CF_IMP | CF_USURP)) {
            showarea = 0;
        }

        cn.log(1, "%4d: %-10.10s%c%c%c %-8.8s %.18s\n", co.nr(), co->name, co.is_purple() ? '*' : ' ',
               co.has(CF_POH) ? '+' : ' ', co.has(CF_POH_LEADER) ? '+' : ' ', int2str(co->points_tot),
               !showarea ? "--------" : co.area_name(0));
    }
    cn.log(3, "-----------------------------------------------\n");
    cn.log(1, "%3d imp%s.\n", players, (players > 1) ? "s" : "");
}

void user_who(Character cn)
{
    int n, players, gc, font, showarea;

    cn.log(1, "-----------------------------------------------\n");
    players = 0;
    /* list players */
    for (n = 1; n < MAXCHARS; n++) {
        if (!Character(n).is_player()) {
            continue;
        }
        if (Character(n)->used != USE_ACTIVE || Character(n).has(CF_INVISIBLE | CF_NOWHO)) {
            continue;
        }
        players++;
        /* color staff and gods green */
        font = (Character(n).is_staff() || Character(n).is_god()) ? 2 : 1;

        showarea = 1;
        if (Character(n).is_god() && !cn.is_god()) {
            showarea = 0;
        }
        if ((Character(n)->kindred & KIN_PURPLE) && !cn.has(CF_GOD | CF_IMP | CF_USURP)) {
            showarea = 0;
        }

        cn.log(font, "%.5s %-10.10s%c%c%c %.23s\n", who_rank_name[Character(n).rank()], Character(n)->name,
               Character(n).is_purple() ? '*' : ' ', Character(n).has(CF_POH) ? '+' : ' ',
               Character(n).has(CF_POH_LEADER) ? '+' : ' ', !showarea ? "--------" : Character(n).area_name(0));
    }
    if ((gc = cn->data[CHD_COMPANION]) && Character(gc).sane()) {
        cn.log(3, "%4d: %-10.10s@ %-8.8s %.20s\n", gc, Character(gc)->name, int2str(Character(gc)->points_tot),
               Character(gc).area_name(0));
    }
    cn.log(1, "-----------------------------------------------\n");
    cn.log(1, "%3d player%s online.\n", players, (players > 1) ? "s" : "");
}

// DEBUG ADDED: JC 07/11/2001
void GodLook::show(Character cn, const char *cv) const
{
    Character co(dbatoi(cv));
    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    }
    cn.log(1, "%s : %s\n", title, co->name);
    cn.log(1, "-----------------------------------\n");

    int count = list(cn, co);

    cn.log(1, " \n");
    cn.log(1, "Total : %d items.\n", count);
}

void GodLook::line(Character cn, Item it)
{
    cn.log(1, "%6d: %s\n", it.nr(), it->name);
}

const GodLook depot_look{"Depot contents for", [](Character cn, Character co) -> int {
                             int count = 0;
                             for (auto [slot, it] : co.depot()) {
                                 GodLook::line(cn, it);
                                 count++;
                             }
                             return count;
                         }};

const GodLook inventory_look{"Inventory contents for", [](Character cn, Character co) -> int {
                                 int count = 0;
                                 for (auto [slot, it] : co.inventory()) {
                                     GodLook::line(cn, it);
                                     count++;
                                 }
                                 return count;
                             }};

const GodLook equipment_look{"Equipment for", [](Character cn, Character co) -> int {
                                 int count = 0;
                                 for (auto [slot, it] : co.worn()) {
                                     GodLook::line(cn, it);
                                     count++;
                                 }
                                 return count;
                             }};
