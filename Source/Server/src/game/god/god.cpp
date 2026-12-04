/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <string>
#include <vector>
#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>

#include "core/server.h"
#include "storage/storage.h"
#include "app/app.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/area.h"
#include "game/do.h"
#include "game/effect_kind.h"
#include "game/skills/skill_driver.h"
#include "game/god/god.h"

int god_change_pass(Character cn, Character co, char *pass)
{
    int hash, n;

    if (co.nr() < 1 || co.nr() >= MAXCHARS) {
        cn.log(0, "Character out of bounds.\n");
        return 0;
    }
    if (!pass || !*pass) {
        if (cn != co) {
            cn.log(1, "Removed %s's password.\n", co->name);
        } else {
            cn.log(1, "Removed password.\n");
        }
        chlog(cn.nr(), "Removed password");
        co->flags &= ~CF_PASSWD;
        bzero(co->passwd, sizeof(co->passwd));
        return 1;
    }
    memcpy(co->passwd, pass, 15);
    co->passwd[15] = 0;

    if (cn != co) {
        cn.log(1, "Set %s's password to \"%s\".\n", co->name, co->passwd);
    } else {
        cn.log(1, "Set your password to \"%s\".\n", co->passwd);
    }

    for (n = hash = 0; n < 15 && co->passwd[n]; n++) {
        hash ^= (co->passwd[n] << (n * 2));
    }

    chlog(cn.nr(), "Set %s's (%d) password to hash %u", co->name, co.nr(), hash);

    co->flags |= CF_PASSWD;

    return 1;
}

/* CS, 991128: GOTO n|e|s|w <nnn> */
void god_goto(Character cn, Character co, const char *cx, const char *cy)
{
    int xo, yo;

    xo = co->x;
    yo = co->y;

    if (!*cy) // GOTO to a character
    {
        int who = dbatoi(cx);
        if (!Character(who).sane() || ((Character(who)->flags & CF_GOD) && !(cn->flags & CF_GOD))) {
            cn.log(0, "Bad character: %s!\n", cx);
            return;
        } else if (co.transfer_to(Character(who)->x, Character(who)->y)) {
            chlog(cn.nr(), "IMP: transferred %s to %s (%s).", co->name, Character(who)->name,
                  get_area_m(Character(who)->x, Character(who)->y, 0));
            if (!(co->flags & CF_INVISIBLE)) {
                fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
                fx_add_effect(FX_TELEPORTMIST, 0, co->x, co->y, 0);
            }
            return;
        }
    } else // x,y coordinates
    {
        int x, y;

        x = co->x;
        y = co->y;
        if (!strcasecmp(cx, "n")) {
            x -= atoi(cy);
        } else if (!strcasecmp(cx, "e")) {
            y += atoi(cy);
        } else if (!strcasecmp(cx, "s")) {
            x += atoi(cy);
        } else if (!strcasecmp(cx, "w")) {
            y -= atoi(cy);
        } else {
            x = atoi(cx);
            y = atoi(cy);
        }
        if (!SANEXY(x, y)) {
            cn.log(0, "Bad coordinates(%d %d)\n", x, y);
            return;
        }
        if (co.transfer_to(x, y)) {
            chlog(cn.nr(), "IMP: transferred %s to %d,%d (%s).", co->name, x, y, get_area_m(x, y, 0));
            if (!(co->flags & CF_INVISIBLE)) {
                fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
                fx_add_effect(FX_TELEPORTMIST, 0, co->x, co->y, 0);
            }
            return;
        }
    }
    cn.log(0, "GOTO failed. Dykstra was right (Elrac will explain this comment if you ask nicely).\n");
    return;
}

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

    if ((co->flags & CF_GOD) && !(cn->flags & CF_GOD)) {
        cn.log(0, "Access denied.\n");
        return;
    }

    cn.char_info(co);
    /* CS, 991127: No position for invis Imps, no char num to staff */
    if (cn.is_imp() || cn.is_usurp()) {
        sprintf(cnum_str, " (%d)", co.nr());
    } else {
        cnum_str[0] = '\0';
    }
    pos_x = co->x;
    pos_y = co->y;
    if (!cn.is_imp() && !cn.is_usurp() &&
        ((co->flags & (CF_INVISIBLE | CF_NOWHO)) && co.invis_level() > cn.invis_level())) {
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
    cn.log(2, "HP=%d/%d, End=%d/%d, Mana=%d/%d.\n", co->a_hp / 1000, co->hp[5], co->a_end / 1000, co->end[5],
           co->a_mana / 1000, co->mana[5]);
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
               co->current_online_time / (TICKS * 60 * 60 * 24), co->current_online_time / (TICKS * 60 * 60) % 24,
               co->current_online_time / (TICKS * 60) % 60, co->current_online_time / (TICKS) % 60,
               co->total_online_time / (TICKS * 60 * 60 * 24), co->total_online_time / (TICKS * 60 * 60) % 24,
               co->total_online_time / (TICKS * 60) % 60, co->total_online_time / (TICKS) % 60);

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

    cn.item_info(Item(in), 0);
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

    cn.item_info(Item(in), 0);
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
    int n, in;

    for (n = 0; n < 60; n++) {
        owner[n] = 0;
    }

    for (in = 1; in < MAXITEM; in++) {
        if (Item(in)->used == USE_EMPTY) {
            continue;
        }
        for (n = 0; n < 60; n++) {
            if (Item(in)->temp == unique[n]) {
                owner[n] = Item(in)->carried;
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
    for (n = 1; n < MAXCHARS; n++) {
        if (!Character(n).active()) {
            continue;
        } else if (!Character(n).is_player()) {
            if (!Character(n).is_usurp()) {
                continue;
            }
            if (!(cn.is_god() || cn.is_imp())) {
                continue;
            }
            font = 3; // Usurped mobs are blue for imps
        } else if (Character(n).is_invisible()) {
            if (cn.invis_level() < Character(n).invis_level()) {
                continue;
            }
            font = 0; // Invisible chars are red for highers
        } else if (Character(n)->flags & CF_NOWHO) {
            if (!(cn->flags & (CF_IMP | CF_GOD))) {
                continue;
            }
            // only imps below this point
            font = 3; // NOWHO'd chars are blue for imps
        } else if (Character(n).is_staff() || Character(n).is_god()) {
            // staff and gods are green for everyone
            font = 2;
        } else {
            font = 1; // all others yellow
        }
        players++;

        showarea = 1;
        if ((Character(n)->flags & CF_GOD) && !(cn->flags & CF_GOD)) {
            showarea = 0;
        }
        if ((Character(n)->kindred & KIN_PURPLE) && !(cn->flags & (CF_GOD | CF_IMP | CF_USURP))) {
            showarea = 0;
        }

        cn.log(font, "%4d: %-10.10s%c%c%c %-8.8s %.18s\n", n, Character(n)->name, Character(n).is_purple() ? '*' : ' ',
               (Character(n)->flags & CF_POH) ? '+' : ' ', (Character(n)->flags & CF_POH_LEADER) ? '+' : ' ',
               int2str(Character(n)->points_tot), !showarea ? "--------" : Character(n).area_name(0));
    }
    /* list player's GC and thralls, if any */
    for (n = 1; n < MAXCHARS; n++) {
        if (Character(n)->flags & (CF_PLAYER)) {
            continue;
        }
        if (Character(n)->data[CHD_MASTER] != cn.nr()) {
            continue;
        }
        cn.log(3, "%.5s %-10.10s%c%c%c %.23s\n", who_rank_name[Character(n).rank()], Character(n)->name,
               Character(n).is_purple() ? '*' : ' ', (Character(n)->flags & CF_POH) ? '+' : ' ',
               (Character(n)->flags & CF_POH_LEADER) ? '+' : ' ', Character(n).area_name(0));
    }
    cn.log(3, "-----------------------------------------------\n");
    cn.log(1, "%3d player%s online.\n", players, (players > 1) ? "s" : "");
}

void god_implist(Character cn)
{
    int n, players, showarea;

    players = 0;
    cn.log(3, "-----------------------------------------------\n");
    for (n = 1; n < MAXCHARS; n++) {
        if (!Character(n).used()) {
            continue;
        }
        if (!Character(n).is_player()) {
            continue;
        }
        if (!Character(n).is_imp()) {
            continue;
        }
        players++;

        showarea = 1;
        if ((Character(n)->flags & CF_GOD) && !(cn->flags & CF_GOD)) {
            showarea = 0;
        }
        if ((Character(n)->kindred & KIN_PURPLE) && !(cn->flags & (CF_GOD | CF_IMP | CF_USURP))) {
            showarea = 0;
        }

        cn.log(1, "%4d: %-10.10s%c%c%c %-8.8s %.18s\n", n, Character(n)->name, Character(n).is_purple() ? '*' : ' ',
               (Character(n)->flags & CF_POH) ? '+' : ' ', (Character(n)->flags & CF_POH_LEADER) ? '+' : ' ',
               int2str(Character(n)->points_tot), !showarea ? "--------" : Character(n).area_name(0));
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
        if (!(Character(n)->flags & (CF_PLAYER))) {
            continue;
        }
        if (Character(n)->used != USE_ACTIVE || (Character(n)->flags & (CF_INVISIBLE | CF_NOWHO))) {
            continue;
        }
        players++;
        /* color staff and gods green */
        font = (Character(n).is_staff() || Character(n).is_god()) ? 2 : 1;

        showarea = 1;
        if ((Character(n)->flags & CF_GOD) && !(cn->flags & CF_GOD)) {
            showarea = 0;
        }
        if ((Character(n)->kindred & KIN_PURPLE) && !(cn->flags & (CF_GOD | CF_IMP | CF_USURP))) {
            showarea = 0;
        }

        cn.log(font, "%.5s %-10.10s%c%c%c %.23s\n", who_rank_name[Character(n).rank()], Character(n)->name,
               Character(n).is_purple() ? '*' : ' ', (Character(n)->flags & CF_POH) ? '+' : ' ',
               (Character(n)->flags & CF_POH_LEADER) ? '+' : ' ', !showarea ? "--------" : Character(n).area_name(0));
    }
    if ((gc = cn->data[CHD_COMPANION]) && Character(gc).sane()) {
        cn.log(3, "%4d: %-10.10s@ %-8.8s %.20s\n", gc, Character(gc)->name, int2str(Character(gc)->points_tot),
               Character(gc).area_name(0));
    }
    cn.log(1, "-----------------------------------------------\n");
    cn.log(1, "%3d player%s online.\n", players, (players > 1) ? "s" : "");
}

void god_top(Character cn)
{
    cn.log(1, "Only partially implemented.\n");

    cn.log(1, "Today is the %d%s%s%s%s day of the Year %d. It is %d:%02d Astonian Standard Time.\n", globals()->mdday,
           globals()->mdday == 1 ? "st" : "", globals()->mdday == 2 ? "nd" : "", globals()->mdday == 3 ? "rd" : "",
           globals()->mdday > 3 ? "th" : "", globals()->mdyear, globals()->mdtime / 3600,
           (globals()->mdtime / 60) % 60);

    if ((globals()->mdday % 28) + 1 == 1) {
        cn.log(1, "New Moon tonight!\n");
    } else if ((globals()->mdday % 28) + 1 < 14) {
        cn.log(1, "The Moon is growing.\n");
    } else if ((globals()->mdday % 28) + 1 == 15) {
        cn.log(1, "Full Moon tonight!\n");
    } else {
        cn.log(1, "The moon is dwindling.\n");
    }
}

void god_create(Character cn, int x)
{
    int in;

    if (x == 0) {
        cn.log(0, "No such item.\n");
        return;
    } else if (!ItemTemplate(x).sane()) {
        cn.log(0, "Bad item number: %d.\n", x);
        return;
    }
    if (!(ItemTemplate(x)->flags & IF_TAKE)) {
        cn.log(0, "item is not take-able.\n");
        return;
    }
    in = Item::create(x).nr();
    if (in == 0) {
        cn.log(0, "god_create_item() failed.\n");
        return;
    }
    if (!cn.take(Item(in))) {
        cn.log(0, "Your inventory is full!\n");
        return;
    }
    cn.log(1, "created one %s.\n", Item(in)->name);
    chlog(cn.nr(), "IMP: created one %s.", Item(in)->name);
    return;
}

int find_next_char(int startcn, char *spec1, char *spec2)
{
    int n;
    int rank;

    if (isdigit(*spec2)) {
        rank = atoi(spec2);
    } else {
        rank = -1;
    }
    for (n = startcn + 1; n < MAXCHARS; n++) {
        if (!Character(n).used()) {
            continue;
        }
        if (!strstr(Character(n)->name, spec1)) {
            continue;
        }
        if (rank == -1) {
            if (strstr(Character(n)->name, spec2)) {
                return n;
            }
        } else {
            if (Character(n).rank() == rank) {
                return n;
            }
        }
    }
    return 0;
}

int invis(int looker, int target)
{
    if (!(Character(target)->flags & CF_INVISIBLE)) {
        return 0;
    }
    if (Character(looker).invis_level() >= Character(target).invis_level()) {
        return 0;
    }

    return 1;
}

void god_summon(Character cn, char *spec1, char *spec2, char *spec3)
{
    int co;
    int x, y, xo, yo;
    int which = 1, count = 0;

    if (!*spec1) // no arguments
    {
        cn.log(0, "summon whom?\n");
        return;
    }
    if (!*spec2) // only one arg
    {
        co = dbatoi(spec1);
        if (!Character(co).sane_used() || invis(cn.nr(), co)) // bad character number
        {
            cn.log(0, "No such character.\n");
            return;
        }
        if (Character(co)->flags & CF_BODY) // dead character
        {
            cn.log(0, "Character recently deceased; try %d.\n", Character(co)->data[CHD_CORPSEOWNER]);
            return;
        }
        if (co == cn.nr()) // self
        {
            cn.log(0, "You can't summon yourself!\n");
            return;
        }
    } else // at least 2 args
    {
        co = 0;
        if (isdigit(*spec2)) {
            if (atoi(spec2) < 0 || atoi(spec2) >= RANKS) {
                cn.log(0, "No such rank: %s\n", spec2);
                return;
            }
        } else {
            titlecase_str(spec2);
        }
        titlecase_str(spec1);
        if (*spec3) // 3 args
        {
            which = max(atoi(spec3), 1);
        }
        while (count < which) {
            co = find_next_char(co, spec1, spec2);
            if (co == 0) {
                break;
            }
            if (co == cn.nr()) {
                continue; // ignore self
            }
            if (Character(co)->flags & CF_BODY) {
                continue; // ignore bodies
            }
            if (Character(co).is_player() && !Character(co).active()) {
                continue; // ignore sleeping players
            }
            if (invis(cn.nr(), co)) {
                continue; // ignore whom we cant see
            }
            count++;
        }
        if (co == 0) {
            if (!isdigit(*spec2)) {
                if (count == 0) {
                    cn.log(0, "Couldn't find a %s %s.\n", spec1, spec2);
                } else {
                    cn.log(0, "Only found %d %s %s.\n", count, spec1, spec2);
                }
            } else {
                if (count == 0) {
                    cn.log(0, "Couldn't find a %s %s.\n", spec1, rank_name[atoi(spec2)]);
                } else {
                    cn.log(0, "Only found %d %s %s.\n", count, spec1, rank_name[atoi(spec2)]);
                }
            }
            return;
        }
    }

    x = cn->x;
    y = cn->y;
    /* try to transfer char to in front of summoner */
    switch (cn->dir) {
    case DX_RIGHT:
        x++;
        break;
    case DX_RIGHTUP:
        x++;
        y--;
        break;
    case DX_UP:
        y--;
        break;
    case DX_LEFTUP:
        x--;
        y--;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_LEFTDOWN:
        x--;
        y++;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_RIGHTDOWN:
        y++;
        x++;
        break;
    }

    xo = Character(co)->x;
    yo = Character(co)->y;

    if (!Character(co).transfer_to(x, y)) {
        cn.log(0, "god_transfer_char() failed.\n");

        fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
        fx_add_effect(FX_TELEPORTMIST, 0, Character(co)->x, Character(co)->y, 0);

        return;
    }
    cn.log(1, "%s was summoned.\n", Character(co)->name);
    chlog(cn.nr(), "IMP: summoned %s.", Character(co)->name);
    return;
}

/*   creates a mirror-enemy in front of the target (*spec1) with the skills of target
     with a skillbonus of (*spec2) , no equipment, same spells active              */

void god_mirror(Character cn, char *spec1, char *spec2)
{
    int cc, co, i, hand, bonus = 0;

    co = dbatoi(spec1);
    if (!*spec1) // no arguments
    {
        cn.log(0, "create mirror-enemy of whom?\n");
        return;
    }
    // the checks hold with or without a bonus (they used to run only without
    // one, so "#mirror nobody 5" copied and changed the empty record 0)
    if (!Character(co).sane_used()) // bad character number
    {
        cn.log(0, "No such character.\n");
        return;
    }
    if (Character(co)->flags & CF_BODY) // dead character
    {
        cn.log(0, "Character recently deceased. \n");
        return;
    }
    if (!Character(co).is_player()) // only mirror players (should we allow usurps?)
    {
        cn.log(0, "%s is not a player, and you can't mirror monsters!\n", Character(co)->name);
        return;
    }
    if (co == cn.nr()) // self
    {
        cn.log(0, "You want an enemy? Here it is...!\n");
    }
    if (isdigit(*spec2)) {
        bonus = atoi(spec2);
    }

    //	cc=pop_create_char(968,0);
    if (!(cc = Character::create(968, 0).nr())) {
        cn.log(0, "god_create_char() failed.\n");
        return;
    }

    strcpy(Character(cc)->name, Character(co)->name);
    Character(cc)->sprite = Character(co)->sprite;
    for (i = 0; i < MAXATTRIB; i++) {
        Character(cc)->attrib[i][0] = Character(co)->attrib[i][0];
    }
    Character(cc)->hp[0] = Character(co)->hp[0];
    Character(cc)->end[0] = Character(co)->end[0];
    Character(cc)->mana[0] = Character(co)->mana[0];
    for (i = 1; i < 35; i++) {
        Character(cc)->skill[i][0] = Character(co)->skill[i][0];
    }

    // the mirror fights bare-handed: its hand to hand becomes the target's
    // weapon skill plus the bonus, and it gets the god's weapon and armour
    // values (as bonuses: the recompute rebuilds weapon/armor from them).
    // These used to be written to the target player, whose hand to hand
    // skill was replaced for good, and the mirror got neither.
    hand = Character(cc)->skill[SK_HAND][0];
    if (Character(co)->kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR | KIN_SEYAN_DU)) // TH -> hand2hand (str,str,agi)
    {
        hand = Character(co)->skill[SK_TWOHAND][0] + bonus +
               (Character(co)->attrib[AT_STREN][0] - Character(co)->attrib[AT_BRAVE][0]) / 5;
    } else if (Character(co)->kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM)) // Dag-> hand2hand (wil,agi,int)
    {
        hand = Character(co)->skill[SK_DAGGER][0] + bonus +
               (Character(co)->attrib[AT_INT][0] - Character(co)->attrib[AT_STREN][0]) / 5;
    } else if (Character(co)->kindred & (KIN_MERCENARY | KIN_SORCERER | KIN_WARRIOR)) // Swo-> hand2hand (wil,agi,str)
    {
        hand = Character(co)->skill[SK_SWORD][0] + bonus;
    }
    Character(cc)->skill[SK_HAND][0] = max(0, min(hand, 250));

    Character(cc)->weapon_bonus = min((int)cn->weapon, 250);
    Character(cc)->armor_bonus = min((int)cn->armor, 250);
    Character(cc).update();

    Character(cc).place_near(cn->x,
                             cn->y); // to be replaced later by: _fuzzy(cc,Character(co)->x,Character(co)->y);
    //        if (!god_transfer_char(cc, cn->x, cn->y))  {
    //                do_char_log(cn,0,"god_transfer_char() failed.\n");
    //                return;
    //        }

    Character(cc).make_enemy(Character(co), 1);
    cn.log(0, "Mirror of %s active (bonus: %s) \n", spec1, spec2);
    chlog(cn.nr(), "IMP: created mirror against %s.", Character(co)->name);
    return;
}

int god_thrall(Character cn, char *spec1, char *spec2)
{
    int co, ct, x, y, n, in;

    if (!*spec1) // no arguments
    {
        cn.log(0, "enthrall whom?\n");
        return 0;
    }
    if (!*spec2) // only one arg
    {
        co = dbatoi(spec1);
        if (!Character(co).sane_used()) // bad character number
        {
            cn.log(0, "No such character.\n");
            return 0;
        }
        if (Character(co)->flags & CF_BODY) // dead character
        {
            cn.log(0, "Character recently deceased; try %d.\n", Character(co)->data[CHD_CORPSEOWNER]);
            return 0;
        }
        if (co == cn.nr()) // self
        {
            cn.log(0, "You can't enthrall yourself!\n");
            return 0;
        }
    } else // at least 2 args
    {
        co = 0;
        if (isdigit(*spec2)) {
            if (atoi(spec2) < 0 || atoi(spec2) >= RANKS) {
                cn.log(0, "No such rank: %s\n", spec2);
                return 0;
            }
        } else {
            titlecase_str(spec2);
        }
        titlecase_str(spec1);
        while (1) {
            co = find_next_char(co, spec1, spec2);
            if (co == 0) {
                break;
            }
            if (co == cn.nr()) {
                continue; // ignore self
            }
            if (Character(co)->flags & CF_BODY) {
                continue; // ignore bodies
            }
            break;
        }
        if (co == 0) {
            if (!isdigit(*spec2)) {
                cn.log(0, "Couldn't find a %s %s.\n", spec1, spec2);
            } else {
                cn.log(0, "Couldn't find a %s %s.\n", spec1, rank_name[atoi(spec2)]);
            }
            return 0;
        }
    }

    if (Character(co).is_player()) {
        cn.log(0, "%s is a player, and you can't enthrall players!\n", Character(co)->name);
        return 0;
    }

    if (Character(co).is_companion()) {
        cn.log(0, "%s is a companion/thrall, and you can't enthrall them!\n", Character(co)->name);
        return 0;
    }

    x = cn->x;
    y = cn->y;
    /* try to transfer char to in front of summoner */
    switch (cn->dir) {
    case DX_RIGHT:
        x++;
        break;
    case DX_RIGHTUP:
        x++;
        y--;
        break;
    case DX_UP:
        y--;
        break;
    case DX_LEFTUP:
        x--;
        y--;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_LEFTDOWN:
        x--;
        y++;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_RIGHTDOWN:
        y++;
        x++;
        break;
    }

    if (!(ct = Character::create(Character(co)->temp, 1).nr())) {
        cn.log(0, "god_create_char() failed.\n");
        return 0;
    }

    strcpy(Character(ct)->name, Character(co)->name);
    strcpy(Character(ct)->reference, Character(co)->reference);
    strcpy(Character(ct)->description, Character(co)->description);

    /* tricky: make thrall act like a ghost companion */
    Character(ct)->temp = CT_COMPANION;
    Character(ct)->data[NPD_DIEAT] = globals()->ticker + 7 * 24 * 3600 * TICKS; // die in one week if not otherwise
    Character(ct)->data[CHD_GROUP] = 65536 + cn.nr();                           // set group
    Character(ct)->data[NPD_HELPGROUP] = 65536 + cn.nr(); // protect all other members of this group

    /* make thrall harmless */
    Character(ct)->data[NPD_FIGHTMODE] = 0;      // do not interfere in fights
    Character(ct)->data[NPD_FRUST] = 0;          // no walking around
    Character(ct)->data[NPD_ATTACKGROUP1ST] = 0; // don't attack anyone
    Character(ct)->data[CHD_ENEMY1ST] = 0;       // no enemies
    Character(ct)->data[CHD_MASTER] = cn.nr();   // obey and protect enthraller

    Character(ct)->flags |= CF_SHUTUP | CF_THRALL;

    for (n = 0; n < MAXWORN; n++) {
        if ((in = Character(ct)->worn[n]) && (Item(in)->flags & IF_LABYDESTROY)) {
            Item(in)->used = 0;
            Character(ct)->worn[n] = 0;
        }
    }

    for (n = 0; n < MAXINV; n++) {
        if ((in = Character(ct)->item[n]) && (Item(in)->flags & IF_LABYDESTROY)) {
            Item(in)->used = 0;
            Character(ct)->item[n] = 0;
        }
    }

    if ((in = Character(ct)->citem) && (Item(in)->flags & IF_LABYDESTROY)) {
        Item(in)->used = 0;
        Character(ct)->citem = 0;
    }

    if (!Character(ct).place_near(x, y)) {
        cn.log(0, "god_drop_char_fuzzy() called from god_thrall() failed.\n");
        Character(ct).destroy_items();
        Character(ct)->used = USE_EMPTY;
        return 0;
    }
    cn.log(1, "%s was enthralled.\n", Character(co)->name);
    chlog(cn.nr(), "IMP: enthralled %s.", Character(co)->name);
    return ct;
}

void god_tavern(Character cn)
{
    // DB: tavern does nothing to NPCs... But better be safe than sorry ;-)
    if (cn.is_usurp()) {
        cn.log(0, "Not with NPCs!\n");
        return;
    }
    if (cn.is_building()) {
        god_build(cn, 0);
    }
    cn->tavern_x = cn->x;
    cn->tavern_y = cn->y;
    chlog(cn.nr(), "Entered tavern");
    game().login.log_out(cn, cn->player, LO_TAVERN);
}

int god_build_start(Character cn)
{
    int co, n, in;

    if ((co = cn->data[CHD_COMPANION])) {
        cn.log(0, "Get rid of %s first.\n", Character(co)->name);
        return 0;
    }
    /* Create char to hold inventory */
    co = Character::create(1, 0).nr();
    if (!co) {
        cn.log(0, "Could not create item holder for you.\n");
        return 0;
    }
    cn->data[CHD_COMPANION] = co;

    /* Transfer inventory */
    for (n = 0; n < MAXINV; n++) {
        in = cn->item[n];
        if (in) {
            Character(co)->item[n] = in;
            cn->item[n] = 0;
            Item(in)->carried = co;
        }
    }
    Character(co)->citem = cn->citem;
    cn->citem = 0;

    {
        // was sprintf, which ran past name[40] into reference for names over
        // 30 chars; the same for shorter names, cut to 30 chars otherwise
        char owner[sizeof(cn->name) + 1];

        snprintf(owner, sizeof(owner), "%.*s", (int)sizeof(cn->name), cn->name);
        snprintf(Character(co)->name, sizeof(Character(co)->name), "%.30s's holder", owner);
    }
    Character(co).place_at(10, 10);

    /* Set build mode flag */
    cn->flags |= CF_BUILDMODE;
    cn.update();

    return 1;
}

void god_build_stop(Character cn)
{
    int co, n, in;

    /* Empty builder's inventory */
    for (n = 0; n < MAXINV; n++) {
        cn->item[n] = 0;
    }
    cn->citem = 0;

    /* Reset build mode */
    cn->flags &= ~(CF_BUILDMODE);
    cn->misc_action = DR_IDLE;
    cn.log(3, "Now out of build mode.\n");

    /* Retrieve inventory from item holder */
    co = cn->data[CHD_COMPANION];
    if (!co) {
        cn.log(0, "Could not find your item holder!\n");
        return;
    }

    /* Transfer inventory */
    for (n = 0; n < MAXINV; n++) {
        in = Character(co)->item[n];
        if (in) {
            cn->item[n] = in;
            Character(co)->item[n] = 0;
            Item(in)->carried = cn.nr();
        }
    }
    cn->citem = Character(co)->citem;
    Character(co)->citem = 0;

    /* Destroy item holder */
    game().map.remove(Character(co));
    Character(co)->used = USE_EMPTY;
    cn->data[CHD_COMPANION] = 0;

    cn.update();
}

void god_build_equip(Character cn, int x)
{
    int n, m;

    m = 0;
    switch (x) {
    case 0:
        cn->item[m++] = 0x40000000 | MF_MOVEBLOCK;
        cn->item[m++] = 0x40000000 | MF_SIGHTBLOCK;
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x40000000 | MF_ARENA;
        cn->item[m++] = 0x40000000 | MF_NOMONST;
        cn->item[m++] = 0x40000000 | MF_BANK;
        cn->item[m++] = 0x40000000 | MF_TAVERN;
        cn->item[m++] = 0x40000000 | MF_NOMAGIC;
        cn->item[m++] = 0x40000000 | MF_DEATHTRAP;
        cn->item[m++] = 0x40000000 | MF_UWATER;
        cn->item[m++] = 0x40000000 | MF_NOLAG;
        cn->item[m++] = 0x40000000 | MF_NOFIGHT;
        cn->item[m++] = 0x40000000 | MF_NOEXPIRE;

        cn->item[m++] = 0x20000000 | SPR_TUNDRA_GROUND;
        cn->item[m++] = 0x20000000 | SPR_DESERT_GROUND;
        cn->item[m++] = 0x20000000 | SPR_GROUND1;
        cn->item[m++] = 0x20000000 | SPR_WOOD_GROUND;
        cn->item[m++] = 0x20000000 | SPR_TAVERN_GROUND;
        cn->item[m++] = 0x20000000 | SPR_STONE_GROUND1;
        cn->item[m++] = 0x20000000 | SPR_STONE_GROUND2;
        cn->item[m++] = 0x20000000 | 1100;
        cn->item[m++] = 0x20000000 | 1099;
        cn->item[m++] = 0x20000000 | 1109;
        cn->item[m++] = 0x20000000 | 1118;
        cn->item[m++] = 0x20000000 | 1141;
        cn->item[m++] = 0x20000000 | 1158;
        cn->item[m++] = 0x20000000 | 1145;
        cn->item[m++] = 0x20000000 | 1014;
        cn->item[m++] = 0x20000000 | 1003;
        cn->item[m++] = 0x20000000 | 1005;
        cn->item[m++] = 0x20000000 | 1006;
        cn->item[m++] = 0x20000000 | 1007;
        cn->item[m++] = 0x20000000 | 402;
        cn->item[m++] = 0x20000000 | 500;
        cn->item[m++] = 0x20000000 | 558;
        cn->item[m++] = 0x20000000 | 596;
        break;
    case 1:
        cn->item[m++] = 0x20000000 | 520;
        cn->item[m++] = 0x20000000 | 521;
        cn->item[m++] = 0x20000000 | 522;
        cn->item[m++] = 0x20000000 | 523;
        cn->item[m++] = 0x20000000 | 524;
        cn->item[m++] = 0x20000000 | 525;
        cn->item[m++] = 0x20000000 | 526;
        cn->item[m++] = 0x20000000 | 527;
        cn->item[m++] = 0x20000000 | 528;
        cn->item[m++] = 0x20000000 | 529;
        cn->item[m++] = 0x20000000 | 530;
        cn->item[m++] = 0x20000000 | 531;
        cn->item[m++] = 0x20000000 | 532;
        cn->item[m++] = 0x20000000 | 533;
        cn->item[m++] = 0x20000000 | 534;
        cn->item[m++] = 0x20000000 | 535;
        cn->item[m++] = 0x20000000 | 536;
        cn->item[m++] = 0x20000000 | 537;
        cn->item[m++] = 0x20000000 | 538;
        cn->item[m++] = 0x20000000 | 539;
        cn->item[m++] = 0x20000000 | 540;
        cn->item[m++] = 0x20000000 | 541;
        break;
    case 2:
        cn->item[m++] = 0x20000000 | 542;
        cn->item[m++] = 0x20000000 | 543;
        cn->item[m++] = 0x20000000 | 544;
        cn->item[m++] = 0x20000000 | 545;
        cn->item[m++] = 0x20000000 | 546;
        cn->item[m++] = 0x20000000 | 547;
        cn->item[m++] = 0x20000000 | 548;
        cn->item[m++] = 0x20000000 | 549;
        cn->item[m++] = 0x20000000 | 550;
        cn->item[m++] = 0x20000000 | 551;
        cn->item[m++] = 0x20000000 | 552;
        cn->item[m++] = 0x20000000 | 553;
        cn->item[m++] = 0x20000000 | 554;
        break;
    case 3:
        cn->item[m++] = 0x20000000 | 130;
        cn->item[m++] = 0x20000000 | 131;
        cn->item[m++] = 0x20000000 | 132;
        cn->item[m++] = 0x20000000 | 133;
        cn->item[m++] = 0x20000000 | 134;
        cn->item[m++] = 0x20000000 | 135;
        cn->item[m++] = 0x20000000 | 136;
        cn->item[m++] = 0x20000000 | 137;
        cn->item[m++] = 0x20000000 | 138;
        cn->item[m++] = 0x20000000 | 139;
        cn->item[m++] = 0x20000000 | 140;
        cn->item[m++] = 0x20000000 | 141;
        cn->item[m++] = 0x20000000 | 142;
        cn->item[m++] = 0x20000000 | 143;
        cn->item[m++] = 0x20000000 | 144;
        cn->item[m++] = 0x20000000 | 145;
        break;
    case 4:
        cn->item[m++] = 0x20000000 | 170;
        cn->item[m++] = 0x20000000 | 171;
        cn->item[m++] = 0x20000000 | 172;
        cn->item[m++] = 0x20000000 | 173;
        cn->item[m++] = 0x20000000 | 174;
        cn->item[m++] = 0x20000000 | 175;
        break;
    case 331:
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 116;
        cn->item[m++] = 0x20000000 | 117;
        cn->item[m++] = 0x20000000 | 118;

        cn->item[m++] = 0x20000000 | 704;
        /*cn->item[m++]=0x20000000|705;
		   cn->item[m++]=0x20000000|706;
		   cn->item[m++]=0x20000000|707;
		   cn->item[m++]=0x20000000|708;
		   cn->item[m++]=0x20000000|709;
		   cn->item[m++]=0x20000000|710;
		   cn->item[m++]=0x20000000|711;
		   cn->item[m++]=0x20000000|712;
		   cn->item[m++]=0x20000000|713;
		   cn->item[m++]=0x20000000|714;
		   cn->item[m++]=0x20000000|715;
		   cn->item[m++]=0x20000000|716;
		   cn->item[m++]=0x20000000|717;
		   cn->item[m++]=0x20000000|718;
		   cn->item[m++]=0x20000000|719;
		   cn->item[m++]=0x20000000|720;
		   cn->item[m++]=0x20000000|721;
		   cn->item[m++]=0x20000000|722;
		   cn->item[m++]=0x20000000|723;
		   cn->item[m++]=0x20000000|724;
		   cn->item[m++]=0x20000000|725;
		   cn->item[m++]=0x20000000|726;
		   cn->item[m++]=0x20000000|727;
		   cn->item[m++]=0x20000000|728;*/
        break;
    case 700: // black stronghold
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 950;
        cn->item[m++] = 0x20000000 | 959;
        cn->item[m++] = 0x20000000 | 16652;
        cn->item[m++] = 0x20000000 | 16653;
        cn->item[m++] = 0x20000000 | 16654;
        cn->item[m++] = 0x20000000 | 16655;
        break;
    case 701:
        for (n = 0; n < MAXINV; n++) {
            cn->item[m++] = 0x20000000 | (n + 16430);
        }
        break;
    case 702:
        for (n = 40; n < 78; n++) {
            cn->item[m++] = 0x20000000 | (n + 16430);
        }
        break;
    case 703:
        for (n = 16584; n < 16599; n++) {
            cn->item[m++] = 0x20000000 | n;
        }
        break;
    case 704:
        for (n = 985; n < 989; n++) {
            cn->item[m++] = 0x20000000 | n;
        }
        break;
    case 705:
        cn->item[m++] = 0x20000000 | 1118;
        cn->item[m++] = 0x20000000 | 989;
        for (n = 16634; n < 16642; n++) {
            cn->item[m++] = 0x20000000 | n;
        }
        break;
    case 819:
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 16728;
        break;
    case 900:                               // graveyard quest
        cn->item[m++] = 0x20000000 | 16933; // lost souls tile
        cn->item[m++] = 0x20000000 | 16934; // grave
        cn->item[m++] = 0x20000000 | 16937; // grave, other dir
        break;
    case 1000:
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 1014;
        cn->item[m++] = 0x20000000 | 704;
        //cn->item[m++]=150;
        //cn->item[m++]=171;
        //cn->item[m++]=152;
        //cn->item[m++]=153;
        //cn->item[m++]=154;
        //cn->item[m++]=155;
        //cn->item[m++]=156;
        //cn->item[m++]=157;
        //cn->item[m++]=520;
        //cn->item[m++]=521;
        //cn->item[m++]=504;
        //cn->item[m++]=505;
        //cn->item[m++]=506;
        //cn->item[m++]=507;
        cn->item[m++] = 508;
        cn->item[m++] = 509;
        cn->item[m++] = 510;
        cn->item[m++] = 511;
        cn->item[m++] = 512;
        cn->item[m++] = 513;
        cn->item[m++] = 514;
        cn->item[m++] = 515;
        cn->item[m++] = 516;
        cn->item[m++] = 517;
        cn->item[m++] = 518;
        cn->item[m++] = 519;
        cn->item[m++] = 522;
        break;
    case 1001:
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 1118;
        cn->item[m++] = 16;
        cn->item[m++] = 17;
        cn->item[m++] = 45;
        cn->item[m++] = 47;
        cn->item[m++] = 19;
        cn->item[m++] = 20;
        cn->item[m++] = 48;
        cn->item[m++] = 49;
        cn->item[m++] = 606;
        cn->item[m++] = 607;
        cn->item[m++] = 608;
        cn->item[m++] = 609;
        cn->item[m++] = 611;
        break;
    case 1002: // ice penta
        cn->item[m++] = 0x40000000 | MF_INDOORS;
        cn->item[m++] = 0x20000000 | 16670;
        cn->item[m++] = 800;
        cn->item[m++] = 801;
        cn->item[m++] = 802;
        cn->item[m++] = 803;
        cn->item[m++] = 804;
        cn->item[m++] = 805;
        cn->item[m++] = 806;
        cn->item[m++] = 807;
        cn->item[m++] = 808;
        cn->item[m++] = 809;
        cn->item[m++] = 810;
        cn->item[m++] = 811;
        cn->item[m++] = 812;
        break;
    case 1003:
        cn->item[m++] = 0x20000000 | 16980;
        break;
    case 1140:
        cn->item[m++] = 0x20000000 | 17064;
        cn->item[m++] = 0x20000000 | 17065;
        cn->item[m++] = 0x20000000 | 17066;
        cn->item[m++] = 0x20000000 | 17067;
        break;
    }

    if (x < 1) {
        x = 1;
    }

    /* fill inventory with other stuff upward from last item */
    for (n = x; n < MAXTITEM && m < 40; n++) {
        if (ItemTemplate(n)->used == USE_EMPTY) {
            continue;
        }
        if (ItemTemplate(n)->flags & IF_TAKE) {
            continue;
        }
        if (ItemTemplate(n)->driver == IDR_MINEWALL && ItemTemplate(n)->data[IDD_MINE_REBUILD] == 0) {
            continue;
        }
        if (ItemTemplate(n)->driver == IDR_STONEPILE) {
            continue;
        }
        cn->item[m] = n;
        m++;
    }

    chlog(cn.nr(), "Now in build mode %d", x);
    cn.log(3, "Build mode %d\n", x);
}

void god_build(Character cn, int x)
{
    if (!cn.is_building()) {
        // build from non-build mode: start
        if (god_build_start(cn)) {
            god_build_equip(cn, x);
        }
    } else if (!x) {
        // build 0 from build mode: stop
        god_build_stop(cn);
    } else {
        // switch to mode x
        god_build_equip(cn, x);
    }
}

void god_raise_char(Character cn, Character co, int v)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (v < 0) {
        cn.log(0, "Raising by a negative amount??\n");
        return;
    }
    co->points += v;
    co->points_tot += v;

    cn.log(1, "Raised %s by %d.\n", co->name, v);
    chlog(cn.nr(), "IMP: Raised %s by %d.", co->name, v);
    co.log(0, "You have been rewarded by the gods. You received %d experience points.\n", v);

    co.check_new_level();
}

void god_lower_char(Character cn, Character co, int v)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (v < 0) {
        cn.log(0, "Lowering by a negative amount??\n");
        return; // went on and raised the character, unlike #raise
    }
    co->points_tot -= v;
    co->points -= v;

    cn.log(1, "Lowered %s by %d.\n", co->name, v);
    chlog(cn.nr(), "IMP: Lowered %s by %d.", co->name, v);
    co.log(0, "You have been punished by the gods. You lost %d experience points.\n", v);
}

/* CS, 991127: Now takes either <silver> or <gold> <silver> */
void god_gold_char(Character cn, Character co, int v, char *silver)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (v < 0) {
        cn.log(0, "Handing out negative gold?\n");
        return;
    } else if (*silver && (atoi(silver) < 0)) {
        cn.log(0, "Handing out negative silver?\n");
        return;
    }
    if (*silver) {
        v = v * 100 + atoi(silver);
    }
    co->gold += v;

    cn.log(1, "Added %dG %dS to %s.\n", v / 100, v % 100, co->name);
    chlog(cn.nr(), "IMP: Added %dG %dS to %s.", v / 100, v % 100, co->name);
    co.log(0, "You have been rewarded by the gods. You received %dG %dS.\n", v / 100, v % 100);

    co.update();
}

void god_erase(Character cn, Character co, int erase_player)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (!co.used()) {
        cn.log(0, "Character %d is unused anyway.\n", co.nr());
        return;
    }

    if ((co->flags & (CF_PLAYER | CF_USURP)) && !erase_player) {
        cn.log(0, "%-.20s is a player or QM; use #PERASE if you insist.\n", co->name);
        return;
    }
    if (erase_player && !(co->flags & (CF_PLAYER | CF_USURP))) {
        cn.log(0, "%-.20s is not a player; use #ERASE for NPCs.\n", co->name);
        return;
    }
    if (erase_player) {
        if (co->player) {
            game().login.log_out(co, co->player, LO_SHUTDOWN);
        }
        co->used = USE_EMPTY;
        chlog(cn.nr(), "IMP: Erased player %d (%-.20s).", co.nr(), co->name);
        cn.log(1, "Player %d (%-.20s) is no more.\n", co.nr(), co->name);
    } else {
        co.die(Character());
        chlog(cn.nr(), "IMP: Erased NPC %d (%-.20s).", co.nr(), co->name);
        cn.log(1, "NPC %d (%-.20s) is no more.\n", co.nr(), co->name);
    }
}

void god_kick(Character cn, Character co)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (!co.used() || !co.is_player()) {
        cn.log(0, "Character %d is not a player!\n", co.nr());
        return;
    }
    game().login.log_out(co, co->player, LO_IDLE);
    cn.log(1, "Kicked %s.\n", co->name);
    chlog(cn.nr(), "IMP: kicked %s (%d)", co->name, co.nr());
    co->flags |= CF_KICKED;
}

void god_skill(Character cn, Character co, int n, int val)
{
    if (n == -1) // bad skill number
    {
        return;
    } else if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (!co.used()) {
        cn.log(0, "Character %d is not in the game!\n", co.nr());
        return;
    } else if (!SANESKILL(n)) {
        cn.log(0, "Skill number %d out of range.\n", n);
        return;
    } else if (val < 0 || val > 199) {
        cn.log(0, "Skill amount %d out of range.\n", val);
        return;
    }
    co->skill[n][0] = val;
    co.update();

    cn.log(1, "Set %s of %s to %d.\n", skilltab[n].name, co->name, val);
    chlog(cn.nr(), "IMP: Set %s of %s to %d.", skilltab[n].name, co->name, val);
}

void god_donate_item(int in, int place)
{
    static int don_x[] = {497, 560}; // Temple of Skua
    static int don_y[] = {512, 542}; // Temple of the Purple One
    int x, y;

    if (!Item(in).sane_used()) {
        xlog("Attempt to god_donate_item %d", in);
        return;
    }
    if (place < 1 || place > 2) {
        place = RANDOM(2) + 1;
    }

    x = don_x[place - 1];
    y = don_y[place - 1];

    if (!Item(in).drop_near(x, y)) {
        Item(in)->used = USE_EMPTY;
    }
}

void god_set_flag(Character cn, Character co, unsigned long long flag)
{
    const char *ptr = "unknown";

    if (!co || !co.sane()) {
        cn.log(0, "Character %d does not exist, dude!\n", co.nr());
        return;
    }

    co->flags ^= flag;

    switch (flag) {
    case CF_IMMORTAL:
        ptr = "immortal";
        break;
    case CF_GOD:
        ptr = "god";
        break;
    case CF_CREATOR:
        ptr = "creator";
        break;
    case CF_BUILDMODE:
        ptr = "buildmode";
        break;
    case CF_RESPAWN:
        ptr = "respawn";
        break;
    case CF_PLAYER:
        ptr = "player";
        break;
    case CF_CCP:
        ptr = "ccp";
        break;
    case CF_NEWUSER:
        ptr = "newuser";
        break;
    case CF_NOTELL:
        ptr = "notell";
        break;
    case CF_NOSHOUT:
        ptr = "noshout";
        break;
    case CF_MERCHANT:
        ptr = "merchant";
        break;
    case CF_STAFF:
        ptr = "staff";
        break;
    case CF_NOHPREG:
        ptr = "nohpreg";
        break;
    case CF_NOENDREG:
        ptr = "noendreg";
        break;
    case CF_NOMANAREG:
        ptr = "nomanareg";
        break;
    case CF_INVISIBLE:
        ptr = "invisible";
        fx_add_effect(FX_TELEPORTMIST, 0, co->x, co->y, 0);
        break;
    case CF_INFRARED:
        ptr = "infrared";
        break;
    case CF_BODY:
        ptr = "body";
        break;
    case CF_UNDEAD:
        ptr = "undead";
        break;
    case CF_NOMAGIC:
        ptr = "nomagic";
        break;
    case CF_STONED:
        ptr = "stoned";
        break;
    case CF_USURP:
        ptr = "usurp";
        break;
    case CF_IMP:
        ptr = "imp";
        break;
    case CF_SHUTUP:
        ptr = "shutup";
        break;
    case CF_NODESC:
        ptr = "nodesc";
        break;
    case CF_PROF:
        ptr = "prof";
        break;
    case CF_NOLIST:
        ptr = "nolist";
        break;
    case CF_NOWHO:
        ptr = "nowho";
        break;
    case CF_SAFE:
        ptr = "safe";
        break;
    case CF_POH:
        ptr = "purple of honor";
        break;
    case CF_POH_LEADER:
        ptr = "poh leader";
        break;
    case CF_GOLDEN:
        ptr = "golden list";
        break;
    case CF_BLACK:
        ptr = "black list";
        break;
    case CF_GREATERGOD:
        ptr = "greater god";
        break;
    case CF_GREATERINV:
        ptr = "greater inv";
        if (cn->flags & CF_GREATERINV) {
            cn->flags |= CF_INVISIBLE;
            ptr = "greater inv & invisible";
        }
        break;

    default:
        ptr = "unknown";
        break;
    }

    chlog(cn.nr(), "IMP: set %s (%llX) on %s (%d) to %s", ptr, flag, co->name, co.nr(),
          (co->flags & flag) ? "on" : "off");
    cn.log(3, "Set %s on %s to %s.\n", ptr, co->name, (co->flags & flag) ? "on" : "off");

    if (flag == CF_STAFF) {
        if (co->kindred & KIN_PURPLE) {
            co->temple_x = co->tavern_x = 558;
            co->temple_y = co->tavern_y = 542;
        } else if (co->flags & CF_STAFF) {
            co->temple_x = co->tavern_x = 813;
            co->temple_y = co->tavern_y = 165;
        } else {
            co->temple_x = co->tavern_x = 512;
            co->temple_y = co->tavern_y = 512;
        }
    }
}

void god_set_gflag(Character cn, int flag)
{
    const char *ptr = "unknown";

    globals()->flags ^= flag;

    switch (flag) {
    case GF_LOOTING:
        ptr = "looting";
        break;
    case GF_MAYHEM:
        ptr = "mayhem";
        break;
    case GF_CAP:
        ptr = "cap";
        break;
    case GF_SPEEDY:
        ptr = "speedy";
        break;
    case GF_CLOSEENEMY:
        ptr = "close enemy";
        break;

    default:
        ptr = "unknown";
        break;
    }

    chlog(cn.nr(), "IMP: set %s (%X) to %s", ptr, flag, (globals()->flags & flag) ? "on" : "off");
    cn.log(3, "Set %s to %s.\n", ptr, (globals()->flags & flag) ? "on" : "off");
}

/* toggle purple (PK) status */
void god_set_purple(Character cn, Character co)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    }
    co->kindred ^= KIN_PURPLE;
    cn.log(1, "%s purple: %s.\n", co->name, (co.is_purple()) ? "on" : "off");
    chlog(cn.nr(), "IMP: Set purple status of %s to %s.", co->name, (co.is_purple()) ? "on" : "off");
    /* CS, 000209: Reset last kill time and victim */
    if (!co.is_purple()) {
        co->data[CHD_ATTACKTIME] = 0;
        co->data[CHD_ATTACKVICT] = 0;
        co->temple_x = 512;
        co->temple_y = 512;
    } else {
        co->temple_x = 558;
        co->temple_y = 542;
    }
}

void god_racechange(Character co, int temp)
{
    int n;
    struct character old;

    if (!co.sane_used() || !co.is_player()) {
        return;
    }

    co.destroy_items();

    old = co.rec();

    co.rec() = CharTemplate(temp).rec();

    co->temp = temp;
    co->pass1 = old.pass1;
    co->pass2 = old.pass2;
    co->gold = old.gold;

    strcpy(co->name, old.name);
    strcpy(co->reference, old.name);
    strcpy(co->description, old.description);

    co->dir = old.dir;

    co->temple_x = co->tavern_x = HOME_MERCENARY_X;
    co->temple_y = co->tavern_y = HOME_MERCENARY_Y;

    co->creation_date = old.creation_date;
    co->login_date = old.login_date;
    co->flags = old.flags;
    if (old.kindred & KIN_PURPLE) {
        co->kindred |= KIN_PURPLE;
        co->temple_x = 558;
        co->temple_y = 542;
    }
    co->total_online_time = old.total_online_time;
    co->current_online_time = old.current_online_time;
    co->comp_volume = old.comp_volume;
    co->raw_volume = old.raw_volume;
    co->idle = old.idle;

    co->a_end = 1000000;
    co->a_hp = 1000000;
    co->a_mana = 1000000;

    co->x = old.x;
    co->y = old.y;
    co->tox = old.tox;
    co->toy = old.toy;
    co->frx = old.frx;
    co->fry = old.fry;

    co->mode = old.mode;
    co->used = USE_ACTIVE;
    co->player = old.player;
    co->alignment = 0;
    co->luck = old.luck;
    co->light = old.light;
    co->status = old.status;
    co->status2 = old.status2;

    for (n = 0; n < MAXINV; n++) {
        co->item[n] = 0;
    }

    for (n = 0; n < MAXWORN; n++) {
        co->worn[n] = 0;
    }

    for (n = 0; n < MAXSPELL; n++) {
        co->spell[n] = 0;
    }

    for (n = 0; n < MAXCHDATA; n++) {
        co->data[n] = old.data[n];
    }

    co->data[CHD_PENTEXP] = 0;      // pentagram experience
    co->data[CHD_GORGE] = 0;        // highest gorge solved
    co->data[CHD_SEYANSHRINES] = 0; // seyan'du sword bits
    co->data[CHD_ARENAMONSTER] = 0; // arena monster reset
    co->data[CHD_RANKBONUS] = 0;    // current rank

    for (n = 0; n < MAXDEPOT; n++) {
        co->depot[n] = old.depot[n];
    }

    co.update();
}

/* #save <player>: export the player's login file <export_dir>/<name>.moa
   (export_dir in server.conf, default .save), the file the client loads
   with "Load" - for account recovery */
int god_save(Character cn, Character co)
{
    int handle;
    char buf[300];
    const char *dir = app().config.get("export_dir", ".save");

    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return 0;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return 0;
    } else if (!co.is_player()) {
        cn.log(0, "Character %d is not a player.\n", co.nr());
        return 0;
    }

    if (mkdir(dir, 0700) == -1 && errno != EEXIST) {
        cn.log(0, "Could not create the export directory.\n");
        xlog("god_save: mkdir(%s): %s", dir, strerror(errno));
        return 0;
    }
    snprintf(buf, sizeof(buf), "%s/%.40s.moa", dir, co->name);
    handle = open(buf, O_WRONLY | O_TRUNC | O_CREAT, 0600);
    if (handle == -1) {
        cn.log(0, "Could not open file.\n");
        perror(buf);
        return 0;
    }
    xwrite(handle, &co, 4);
    xwrite(handle, &co->pass1, 4);
    xwrite(handle, &co->pass2, 4);
    xwrite(handle, co->name, 40);
    xwrite(handle, (char *)&co.rec() + offsetof(struct character, temp),
           4); // 2-byte temp + next 2 bytes, as the file always had
    close(handle);
    cn.log(1, "Saved as %s.\n", buf);
    chlog(cn.nr(), "IMP: Saved %s as %s.", co->name, buf);

    return 1;
}

void god_slap(Character cn, Character co)
{
    // DB: why else ... else .. else ?
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (!co.used()) {
        cn.log(0, "Character %d is not active.\n", co.nr());
        return;
    } else if (!co.active() || co.is_god()) {
        cn.log(0, "%s is not available to feel your punishment.\n", co->name);
        return;
    }

    if (co->a_hp > 10000) {
        co->a_hp -= 5000;
    }
    if (co->a_end > 10000) {
        co->a_end -= 5000;
    }
    if (co->a_mana > 10000) {
        co->a_mana -= 5000;
    }

    if (cn) {
        cn.log(1, "Slapped %s.\n", co->reference);
    }
    co.log(0, "A god reaches down and slaps you in the face.\n");
    game().map.area_log(cn, co, co->x, co->y, 1, "A god reaches down and slaps %s in the face.\n", co->reference);
    chlog(cn.nr(), "IMP: slapped %s (%d)", co->name, co.nr());
}

void god_spritechange(Character cn, Character co, int sprite)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (!co.used()) {
        cn.log(0, "Character %d is not active.\n", co.nr());
        return;
    } else if (sprite > 31 || sprite < 0) {
        cn.log(0, "Sprite base out of bounds.\n");
        return;
    } else if (sprite == 14) {
        // set 14's image block (16336-17359) is world graphics (mine walls,
        // doors, furniture), not a character: docs/original-notes/README.md
        cn.log(0, "Sprite base 14 is not a character (world graphics).\n");
        return;
    } else if ((co->flags & CF_PLAYER) && !(cn->flags & CF_GOD)) {
        cn.log(0, "Sorry, you cannot change a player's sprite.\n");
        return;
    }

    chlog(cn.nr(), "IMP: changed sprite of %s (%d) from %d to %d", co->name, co.nr(), (co->sprite - 2000) / 1024,
          sprite);
    cn.log(0, "%s former sprite base was %d.\n", co->name, (co->sprite - 2000) / 1024);
    co->sprite = sprite * 1024 + 2000;
}

void god_luck(Character cn, Character co, int val)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (!co.is_player()) {
        cn.log(0, "Character %d is not a player.\n", co.nr());
        return;
    }
    co->luck = val;

    cn.log(2, "Set %s luck to %d.\n", co->name, val);
    chlog(cn.nr(), "IMP: Set %s luck to %d.", co->name, val);
}

void god_reset_description(Character cn, Character co)
{
    char old_desc[LENDESC];

    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (!co.is_player() && !co.is_usurp()) {
        cn.log(0, "Character %d is not a player.\n", co.nr());
        return;
    }

    if (co->flags & CF_NODESC) // is currently hindered from describing self
    {
        co->flags &= ~CF_NODESC;
        cn.log(2, "%s is again able to change his/her description.\n", co->name);
        co.log(0, "The gods have restored your ability to describe yourself.\n");
        chlog(cn.nr(), "IMP: reset NODESC flag on %s", co->name);
    } else {
        strncpy(old_desc, co->description, LENDESC);
        sprintf(co->description, "%s chose an indecent description and it was removed by the gods.", co->name);
        co->flags |= CF_NODESC;
        cn.log(2, "Reset description of %s (%d).\n", co->name, co.nr());
        co.log(0, "A god has removed your inappropriate description.\n");
        chlog(cn.nr(), "IMP: reset description of %s (%d)", co->name, co.nr());
        chlog(co.nr(), "previous description: %-.*s", LENDESC, old_desc);
    }
}

void god_set_name(Character cn, Character co, char *name)
{
    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (!cn.is_god() && co->data[CHD_MASTER] != cn.nr()) {
        cn.log(0, "Character %d isn't one of your thralls.\n", co.nr());
        return;
    }

    if (!name || strlen(name) < 3 || strlen(name) > 35) {
        cn.log(0, "Name too short or long.\n");
        return;
    }
    //titlecase_str(name);

    chlog(cn.nr(), "IMP: changed name %s (%d) to %s", co->name, co.nr(), name);

    strcpy(co->name, name);
    strcpy(co->reference, name);
    cn.log(1, "Done.\n");

    co.update();
}

void god_usurp(Character cn, Character co)
{
    int nr;

    if (co.nr() == 0) {
        cn.log(0, "No such character.\n");
        return;
    } else if (!co.sane()) {
        cn.log(0, "Bad character number: %d\n", co.nr());
        return;
    } else if (!co.used() || !(co.sane() && !co.is_player())) {
        cn.log(0, "Character %d is not an NPC.\n", co.nr());
        return;
    }

    chlog(cn.nr(), "IMP: Usurping %s (%d, t=%d)", co->name, co.nr(), co->temp);

    co->flags |= CF_USURP;
    nr = cn->player;

    co->player = nr;
    game().net.connection(nr).usnr = co.nr();

    if (cn->flags & CF_USURP) {
        co->data[CHD_USURP] = cn->data[CHD_USURP];
        cn->data[CHD_USURP] = 0;
    } else {
        co->data[CHD_USURP] = cn.nr();
        cn->flags |= CF_CCP;
    }

    if (cn->flags & (CF_PLAYER)) {
        cn->tavern_x = cn->x;
        cn->tavern_y = cn->y;
        cn.transfer_to(10, 10);
        if (!cn->data[CHD_AFK]) {
            cn.toggle_afk(NULL);
        }
    }
    game().login.log_out(cn, nr, LO_USURP);

    co.update();
}

void god_exit_usurp(Character cn)
{
    int co, nr;

    cn->flags &= ~(CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR);
    co = cn->data[CHD_USURP];
    Character(co)->flags &= ~CF_CCP;

    nr = cn->player;

    Character(co)->player = nr;
    game().net.connection(nr).usnr = co;
    Character(co).transfer_to(512, 512); // simulate recall
    Character(co).toggle_afk(NULL);

    cn.update();
}

void god_grolm(Character cn)
{
    int co;

    co = Npc::spawn(CT_GROLM, 1).nr();
    if (co) {
        chlog(cn.nr(), "IMP: is now playing %s (%d)", Character(co)->name, co);
        god_usurp(cn, Character(co));
    }
}

void god_grolm_info(Character cn)
{
    static const char *states[3] = {"at_home", "moving_out", "moving_in"};
    int co;

    for (co = 1; co < MAXCHARS; co++) {
        if (Character(co)->temp == CT_GROLMY) {
            break;
        }
    }

    if (co == MAXCHARS || Character(co)->used != USE_ACTIVE || (Character(co)->flags & CF_BODY)) {
        cn.log(1, "Grolmy is dead.\n");
        return;
    }

    cn.log(2, "Current state=%s, runs=%d, timer=%2.2fm, id=%d.\n",
           (Character(co)->data[SR_STATE] >= 0 && Character(co)->data[SR_STATE] <= 2)
                   ? states[Character(co)->data[SR_STATE]]
                   : "unknown",
           Character(co)->data[SR_RUNS],
           (double)(globals()->ticker - Character(co)->data[SR_HOMETIME]) / (TICKS * 60.0), co);
}

void god_grolm_start(Character cn)
{
    int co;

    for (co = 1; co < MAXCHARS; co++) {
        if (Character(co)->temp == CT_GROLMY) {
            break;
        }
    }

    if (co == MAXCHARS || Character(co)->used != USE_ACTIVE || (Character(co)->flags & CF_BODY)) {
        cn.log(1, "Grolmy is dead.\n");
        return;
    }

    if (Character(co)->data[SR_STATE] != 0) {
        cn.log(1, "Grolmy is already moving.\n");
        return;
    }

    Character(co)->data[SR_STATE] = 1;
}

void god_gargoyle(Character cn)
{
    int co;

    co = Npc::spawn(CT_GARGOYLE, 1).nr();
    if (co) {
        chlog(cn.nr(), "is now playing %s (%d)", Character(co)->name, co);
        god_usurp(cn, Character(co));
    }
}

void god_minor_racechange(Character cn,
                          int t) // note: cannot deal with values which are already higher than the new max!
{
    int n;

    if (!cn.sane() || !CharTemplate(t).sane()) {
        return;
    }

    chlog(cn.nr(), "Changed into %s", CharTemplate(t)->name);

    cn->hp[1] = CharTemplate(t)->hp[1];
    cn->hp[2] = CharTemplate(t)->hp[2];
    cn->hp[3] = CharTemplate(t)->hp[3];

    cn->end[1] = CharTemplate(t)->end[1];
    cn->end[2] = CharTemplate(t)->end[2];
    cn->end[3] = CharTemplate(t)->end[3];

    cn->mana[1] = CharTemplate(t)->mana[1];
    cn->mana[2] = CharTemplate(t)->mana[2];
    cn->mana[3] = CharTemplate(t)->mana[3];

    cn->sprite = CharTemplate(t)->sprite;

    if (cn->kindred & KIN_PURPLE) {
        cn->kindred = CharTemplate(t)->kindred | KIN_PURPLE;
    } else {
        cn->kindred = CharTemplate(t)->kindred;
    }

    cn->temp = t;
    cn->weapon_bonus = CharTemplate(t)->weapon_bonus;
    cn->armor_bonus = CharTemplate(t)->armor_bonus;
    cn->gethit_bonus = CharTemplate(t)->gethit_bonus;

    // character flags??

    for (n = 0; n < MAXATTRIB; n++) {
        cn->attrib[n][1] = CharTemplate(t)->attrib[n][1];
        cn->attrib[n][2] = CharTemplate(t)->attrib[n][2];
        cn->attrib[n][3] = CharTemplate(t)->attrib[n][3];
    }

    for (n = 0; n < MAXSKILL; n++) {
        if (cn->skill[n][0] == 0 && CharTemplate(t)->skill[n][0]) {
            cn->skill[n][0] = CharTemplate(t)->skill[n][0];
            xlog("added %s to %s", skilltab[n].name, cn->name);
        }
        cn->skill[n][1] = CharTemplate(t)->skill[n][1];
        cn->skill[n][2] = CharTemplate(t)->skill[n][2];
        cn->skill[n][3] = CharTemplate(t)->skill[n][3];
    }

    cn->data[CHD_RANKBONUS] = 0; // reset level
    cn.check_new_level();
}

void god_force(Character cn, char *whom, char *text)
{
    int co;

    if (cn.nr() <= 0) {
        return;
    }

    if (!*whom) {
        cn.log(0, "#FORCE whom?\n");
        return;
    }
    co = cn.char_from_arg(whom);
    if (co <= 0) {
        cn.log(0, "No such character.\n");
        return;
    }
    if (!Character(co).used()) {
        cn.log(0, "Character is not active.\n");
        return;
    }
    if (Character(co).is_player() && !cn.is_god()) {
        cn.log(0, "Not allowed to #FORCE players.\n");
        return;
    }
    if (!text || !*text) {
        cn.log(0, "#FORCE %s to what?\n", Character(co)->name);
        return;
    }
    chlog(cn.nr(), "IMP: Forced %s (%d) to \"%s\"", Character(co)->name, co, text);
    Character(co).say(text);
    cn.log(2, "%s was forced.\n", Character(co)->name);
}

/* CS, 991205: #ENEMY <NPC> <char> */
void do_enemy(Character cn, char *npc, char *victim)
{
    int co, cv;

    if (!*npc) {
        cn.log(0, "Make whom the enemy of whom?\n");
        return;
    }
    co = dbatoi(npc);
    if (co == 0) {
        cn.log(0, "No such character: '%s'.\n", npc);
        return;
    }
    if (!Character(co).used()) {
        cn.log(0, "That character is currently not in use.\n");
        return;
    }
    if (Character(co).is_player()) {
        cn.log(0, "#ENEMY only works on NPCs; %s is a player.\n", Character(co)->name);
        return;
    }
    if (!*victim) {
        Character(co).tell_enemies(cn);
        return;
    }
    cv = dbatoi(victim);
    if (cv == 0) {
        cn.log(0, "No such character: '%s'.\n", victim);
        return;
    }
    if (!Character(cv).used()) {
        cn.log(0, "That character is currently not in use.\n");
        return;
    }
    if (Character(co).has_enemy(Character(cv))) {
        if (!Character(co).remove_enemy(cv)) {
            cn.log(0, "Can't remove %s from %s's enemy list!\n", Character(cv)->name, Character(co)->name);
            xlog("#ENEMY failed to remove %s from %s's enemy list.", Character(cv)->name, Character(co)->name);
        } else {
            cn.log(0, "Removed %s from %s's enemy list.\n", Character(cv)->name, Character(co)->name);
            chlog(cn.nr(), "IMP: Removed %s from %s's enemy list.\n", Character(cv)->name, Character(co)->name);
        }
        return;
    }
    if (Character(co)->data[CHD_GROUP] == Character(cv)->data[CHD_GROUP]) {
        cn.log(0, "%s refuses to fight %s.\n", Character(co)->name, Character(cv)->name);
        return;
    }
    if (!Character(co).make_enemy(Character(cv), 1)) {
        cn.log(0, "%s can't handle any more enemies.\n", Character(co)->name);
        return;
    }
    if (cn->text[1][0]) {
        Character(co).speak(Character(co)->text[1], Character(cv)->name);
    }
    chlog(cn.nr(), "IMP: Made %s an enemy of %s", Character(cv)->name, Character(co)->name);
    chlog(co, "Added %s to kill list (#ENEMY by %s)", Character(cv)->name, cn->name);
    cn.log(2, "%s is now an enemy of %s.\n", Character(cv)->name, Character(co)->name);
}

int god_add_single_ban(Character cn, Character co, unsigned int addr)
{
    BanList &bans = game().bans;
    int n;

    for (n = 0; n < bans.size(); n++) {
        if ((bans.at(n).addr & 0x00ffffff) == (addr & 0x00ffffff)) {
            cn.log(2, "%s is already banned\n", co->name);
            return 1;
        }
    }
    for (n = 0; n < bans.size(); n++) {
        if (!bans.at(n).addr) {
            break;
        }
    }
    if (n + 1 == MAXBAN) {
        cn.log(2, "Sorry, ban list is full.\n");
        return 1;
    }
    bans.set(n, cn->name, co->name, addr);

    cn.log(2, "Banned %s (%d.%d.%d.%d)\n", co->name, addr & 255, (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24);

    return 1;
}

void god_add_ban(Character cn, Character co)
{
    int n;

    for (n = 80; n < 90; n++) {
        if (co->data[n]) {
            if (!god_add_single_ban(cn, co, co->data[n])) {
                break;
            }
        }
    }

    chlog(cn.nr(), "IMP: banned %s (%d)", co->name, co.nr());

    storage().save_bans();
}

void god_del_ban(Character cn, int nr)
{
    BanList &bans = game().bans;

    if (nr > bans.size() || !bans.at(nr).addr) {
        cn.log(2, "Number out of bounds.\n");
        return;
    }
    bans.unban(nr);
    cn.log(2, "Done.\n");

    storage().save_bans();
}

void god_list_ban(Character cn)
{
    const BanList &bans = game().bans;
    int n;

    for (n = 0; n < bans.size(); n++) {
        const struct ban &b = bans.at(n);

        if (!b.addr) {
            continue;
        }
        cn.log(2, "%03d: %-10.10s %d.%d.%d.%d (%s)\n", n, b.victim, b.addr & 255, (b.addr >> 8) & 255,
               (b.addr >> 16) & 255, b.addr >> 24, b.creator);
    }
}

/* ---- the ban list for the server console (the god commands above talk to
   a god character instead) ---- */

static std::string ban_addr_str(unsigned int addr)
{
    char buf[32];

    snprintf(buf, sizeof(buf), "%u.%u.%u.%u", addr & 255, (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24);
    return buf;
}

/* ban every class C net character co was seen logging in from */
int ban_character(const char *creator, int co, std::string &msg)
{
    int n, added = 0, r;

    msg.clear();
    for (n = CHD_NET1ST; n <= CHD_NETLAST; n++) {
        if (!Character(co)->data[n]) {
            continue;
        }
        r = game().bans.add(creator, Character(co)->name, (unsigned int)Character(co)->data[n]);
        if (r < 0) {
            msg += "The ban list is full. ";
            break;
        }
        if (r > 0) {
            msg += "Banned " + ban_addr_str((unsigned int)Character(co)->data[n]) + " (class C). ";
            added++;
        }
    }
    if (!added && msg.empty()) {
        msg = std::string(Character(co)->name) + ": no new networks to ban (none known, or all banned already).";
    }
    storage().save_bans();
    return added;
}

/* ban the class C net of an address */
int ban_address(const char *creator, unsigned int addr, std::string &msg)
{
    int r = game().bans.add(creator, "(address)", addr);

    msg = r > 0    ? "Banned " + ban_addr_str(addr) + " (class C)."
          : r == 0 ? ban_addr_str(addr) + " is already banned."
                   : std::string("The ban list is full.");
    storage().save_bans();
    return r > 0;
}

bool ban_remove(int nr)
{
    BanList &bans = game().bans;

    if (nr < 0 || nr >= bans.size() || !bans.at(nr).addr) {
        return false;
    }
    bans.unban(nr);
    storage().save_bans();
    return true;
}

std::vector<std::string> ban_list(void)
{
    const BanList &bans = game().bans;
    std::vector<std::string> out;
    char buf[300];
    int n;

    for (n = 0; n < bans.size(); n++) {
        const struct ban &b = bans.at(n);

        if (b.addr) {
            snprintf(buf, sizeof(buf), "%3d: %-20.20s %-15.15s (by %.79s)", n, b.victim, ban_addr_str(b.addr).c_str(),
                     b.creator);
            out.push_back(buf);
        }
    }
    return out;
}

void god_shutup(Character cn, Character co)
{
    god_set_flag(cn, co, CF_SHUTUP);
    if (co.nr() < 0 || co.nr() >= MAXCHARS) { /* refused by god_set_flag; there is no record to name */
        return;
    }
    if (cn->flags & (CF_IMP | CF_GOD)) {
        return;
    }

    game().announcer.imps(2, "%s set %s %s shutup (just for info).\n", cn->name, co->name,
                          (co->flags & CF_SHUTUP) ? "on" : "off");
}

// DEBUG ADDED: JC 07/11/2001
void god_look_depot(Character cn, const char *cv)
{
    int in, m;
    int count = 0;

    Character co(dbatoi(cv));
    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    }
    cn.log(1, "Depot contents for : %s\n", co->name);
    cn.log(1, "-----------------------------------\n");

    for (m = 0; m < MAXDEPOT; m++) {
        if ((in = co->depot[m]) != 0) {
            cn.log(1, "%6d: %s\n", in, Item(in)->name);
            count++;
        }
    }

    cn.log(1, " \n");
    cn.log(1, "Total : %d items.\n", count);
}

void god_look_inventory(Character cn, const char *cv)
{
    int n, in;
    int count = 0;

    Character co(dbatoi(cv));
    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    }
    cn.log(1, "Inventory contents for : %s\n", co->name);
    cn.log(1, "-----------------------------------\n");

    for (n = 0; n < MAXINV; n++) {
        if ((in = co->item[n]) != 0) {
            cn.log(1, "%6d: %s\n", in, Item(in)->name);
            count++;
        }
    }

    cn.log(1, " \n");
    cn.log(1, "Total : %d items.\n", count);
}

void god_look_equipment(Character cn, const char *cv)
{
    int n, in;
    int count = 0;

    Character co(dbatoi(cv));
    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    }
    cn.log(1, "Equipment for : %s\n", co->name);
    cn.log(1, "-----------------------------------\n");

    for (n = 0; n < MAXWORN; n++) {
        if ((in = co->worn[n]) != 0) {
            cn.log(1, "%6d: %s\n", in, Item(in)->name);
            count++;
        }
    }

    cn.log(1, " \n");
    cn.log(1, "Total : %d items.\n", count);
}

void god_steal(Character cn, const char *cv, const char *ci)
{
    int n;
    int i_index = 0;
    char found_i = 0;
    char found_d = 0;
    char found_e = 0;

    Character co(dbatoi(cv));
    int in = atoi(ci);

    if (!co.sane()) {
        cn.log(0, "Bad character: %s!\n", cv);
        return;
    } else if (in == 0) {
        return;
    }

    //look through depot and inventory for this item
    for (n = 0; n < MAXINV; n++) {
        if ((unsigned int)in == co->item[n]) {
            i_index = n;
            found_i = !(0);
            break;
        }
    }

    if (!found_i) {
        for (n = 0; n < MAXDEPOT; n++) {
            if ((unsigned int)in == co->depot[n]) {
                i_index = n;
                found_d = !(0);
                break;
            }
        }
    }

    if (!found_i && !found_d) {
        for (n = 0; n < MAXWORN; n++) {
            if ((unsigned int)in == co->worn[n]) {
                i_index = n;
                found_e = !(0);
                break;
            }
        }
    }

    if (found_i | found_d | found_e) {
        if (cn.take(Item(in))) {
            if (found_i) {
                co->item[i_index] = 0;
            } else if (found_d) {
                co->depot[i_index] = 0;
            } else if (found_e) {
                co->worn[i_index] = 0;
            }

            cn.log(1, "You stole %s from %s.\n", Item(in)->reference, co->name);
        } else {
            cn.log(0, "You cannot take the %s because your inventory is full.\n", Item(in)->reference);
        }
    } else {
        cn.log(0, "Item not found.\n");
    }
}
