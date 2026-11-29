/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <malloc.h>
#include <string.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <fcntl.h>
#include <stdarg.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include "core/server.h"
#include "app/game.h"
#include "game/items/items.h"

int Character::identity() const
{
    int id = 0, n;
    unsigned int part;

    for (n = 0; n < 40; n += sizeof(int)) {
        memcpy(&part, &rec().name[n], sizeof part);
        id ^= part;
    }

    id ^= rec().pass1;
    id ^= rec().pass2;

    return id;
}

/* CS, 991128: Ranks rearranged for clarity */
const char *rank_name[RANKS] = {
        "Private",
        "Private First Class",
        "Lance Corporal", // 0 1 2
        "Corporal",
        "Sergeant",
        "Staff Sergeant", // 3 4 5
        "Master Sergeant",
        "First Sergeant",
        "Sergeant Major", // 6 7 8
        "Second Lieutenant",
        "First Lieutenant",
        "Captain", // 9 10 11

        "Major",
        "Lieutenant Colonel",
        "Colonel", // 12 13 14
        "Brigadier General",
        "Major General",
        "Lieutenant General", // 15 16 17
        "General",
        "Field Marshal",
        "Knight of openMerc", // 18 19 20
        "Baron of openMerc",
        "Earl of openMerc",
        "Warlord of openMerc" // 21 22 23
};

const char *who_rank_name[RANKS] = {
        " Pvt ",
        " PFC ",
        " LCp ",
        " Cpl ",
        " Sgt ",
        " SSg ",
        " MSg ",
        " 1Sg ",
        " SgM ",
        "2Lieu",
        "1Lieu",
        "Captn",

        "Major",
        "LtCol",
        "Colnl",
        "BrGen",
        "MaGen",
        "LtGen",
        "Genrl",
        "FDMAR",
        "KNIGT",
        //"BARON",                "EARLA",                "WARLD",	// SH 04.04.2000
        "BARON",
        " EARL",
        "WARLD", // SH 04.04.2000
};

int create_special_item(int temp)
{
    int in, mul = 1, spr;
    const char *pref, *suffix;
    char name[60];

    in = Item::create(temp).nr();
    if (!in) {
        return 0;
    }

    world.items[in].temp = 0;

    switch (RANDOM(8)) {
    case 0:
        pref = "Shining ";
        world.items[in].light[0] += 10;
        break;
    case 1:
        pref = "Godly ";
        mul = 2;
        break;
    default:
        pref = "";
        break;
    }
    switch (RANDOM(8)) // SH 04.04.2000
    {                  //        switch(RANDOM(7)) {
    case 0:
        suffix = " of the Lion";
        world.items[in].attrib[AT_BRAVE][0] += 4 * mul;
        break;
    case 1:
        suffix = " of the Snake";
        world.items[in].attrib[AT_WILL][0] += 4 * mul;
        break;
    case 2:
        suffix = " of the Owl";
        world.items[in].attrib[AT_INT][0] += 4 * mul;
        break;
    case 3:
        suffix = " of the Weasel";
        world.items[in].attrib[AT_AGIL][0] += 4 * mul;
        break;
    case 4:
        suffix = " of the Bear";
        world.items[in].attrib[AT_STREN][0] += 4 * mul;
        break;
    case 5:
        suffix = " of Magic";
        world.items[in].mana[0] += 10 * mul;
        break;
    case 6:
        suffix = " of Life";
        world.items[in].hp[0] += 10 * mul;
        break;
        /* Added by SoulHunter 04.04.2000 */
    case 7:
        suffix = " of Defence";
        world.items[in].armor[0] += 2 * mul;
        break;
        /* --end */
    default:
        suffix = "";
        break; // not reached!
    }

    switch (temp) {
    case IT_BRONZE_HELMET:
        spr = 840;
        break;
    case IT_BRONZE_ARMOR:
        spr = 845;
        break;
    case IT_STEEL_HELMET:
        spr = 830;
        break;
    case IT_STEEL_ARMOR:
        spr = 835;
        break;
    case IT_GOLDEN_HELMET:
        spr = 870;
        break;
    case IT_GOLDEN_ARMOR:
        spr = 875;
        break;
    case IT_CRYSTAL_HELMET:
        spr = 850;
        break;
    case IT_CRYSTAL_ARMOR:
        spr = 855;
        break;
    case IT_TITANIUM_HELMET:
        spr = 860;
        break;
    case IT_TITANIUM_ARMOR:
        spr = 865;
        break;
    case IT_EMERALD_HELMET:
        spr = 16860;
        break; // DY - Fix Special Emerald Helm
    case IT_EMERALD_ARMOR:
        spr = 16865;
        break; // DY - Special Emerald Armor
    default:
        spr = world.items[in].sprite[0];
        break;
    }

    world.items[in].sprite[0] = spr;
    world.items[in].max_damage = 0;

    strcpy(name, world.items[in].name);
    /* cut to the fields (a prefix, a long template name and a suffix can be more than 39 characters) */
    Item it(in);
    snprintf(it->name, sizeof(it->name), "%s%s%s", pref, name, suffix);
    snprintf(it->reference, sizeof(it->reference), "%s%s%s", pref, name, suffix);
    snprintf(it->description, sizeof(it->description), "A %s%s%s.", pref, name, suffix);
    world.items[in].name[0] = toupper(world.items[in].name[0]);

    return in;
}

struct npc_class {
    const char *name;
};

struct npc_class npc_class[] = {{""},                         // 0
                                {"Weak Thief"},               // 1
                                {"Thief"},                    // 2
                                {"Ghost"},                    // 3
                                {"Weak Skeleton"},            // 4
                                {"Strong Skeleton"},          // 5
                                {"Skeleton"},                 // 6
                                {"Outlaw"},                   // 7
                                {"Grolm Fighter"},            // 8
                                {"Grolm Warrior"},            // 9
                                {"Grolm Knight"},             // 10
                                {"Lizard Youngster"},         // 11
                                {"Lizard Youth"},             // 12
                                {"Lizard Worker"},            // 13
                                {"Lizard Fighter"},           // 14
                                {"Lizard Warrior"},           // 15
                                {"Lizard Mage"},              // 16
                                {"Ratling"},                  // 17
                                {"Ratling Fighter"},          // 18
                                {"Ratling Warrior"},          // 19
                                {"Ratling Knight"},           // 20
                                {"Ratling Baron"},            // 21
                                {"Ratling Count"},            // 22
                                {"Ratling Duke"},             // 23
                                {"Ratling Prince"},           // 24
                                {"Ratling King"},             // 25
                                {"Spellcaster"},              // 26
                                {"Knight"},                   // 27
                                {"Weak Golem"},               // 28
                                {"Captain Gargoyle"},         // 29
                                {"Undead"},                   // 30
                                {"Very Strong Ice Gargoyle"}, // 31
                                {"Strong Outlaw"},            // 32
                                {"Private Grolm"},            // 33
                                {"PFC Grolm"},                // 34
                                {"Lance Corp Grolm"},         // 35
                                {"Corporal Grolm"},           // 36
                                {"Sergeant Grolm"},           // 37
                                {"Staff Sergeant Grolm"},     // 38
                                {"Master Sergeant Grolm"},    // 39
                                {"First Sergeant Grolm"},     // 40
                                {"Sergeant Major Grolm"},     // 41
                                {"2nd Lieutenant Grolm"},     // 42
                                {"1st Lieutenant Grolm"},     // 43
                                {"Major Gargoyle"},           // 44
                                {"Lt. Colonel Gargoyle"},     // 45
                                {"Colonel Gargoyle"},         // 46
                                {"Brig. General Gargoyle"},   // 47
                                {"Major General Gargoyle"},   // 48
                                {"Lieutenant Gargoyle"},      // 49
                                {"Weak Spider"},              // 50
                                {"Spider"},                   // 51
                                {"Strong Spider"},            // 52
                                {"Very Strong Outlaw"},       // 53
                                {"Lizard Knight"},            // 54
                                {"Lizard Archmage"},          // 55
                                {"Undead Lord"},              // 56
                                {"Undead King"},              // 57
                                {"Very Weak Ice Gargoyle"},   // 58
                                {"Strong Golem"},             // 59
                                {"Strong Ghost"},             // 60
                                {"Shiva"},                    // 61
                                {"Flame"},                    // 62
                                {"Weak Ice Gargoyle"},        // 63
                                {"Ice Gargoyle"},             // 64
                                {"Strong Ice Gargoyle"},      // 65
                                {"Greenling"},                // 66
                                {"Greenling Fighter"},        // 67
                                {"Greenling Warrior"},        // 68
                                {"Greenling Knight"},         // 69
                                {"Greenling Baron"},          // 70
                                {"Greenling Count"},          // 71
                                {"Greenling Duke"},           // 72
                                {"Greenling Prince"},         // 73
                                {"Greenling King"},           // 74
                                {"Strong Thief"},             // 75
                                {"Major Grolm"}};             // 76

int killed_class(int cn, int val)
{
    int bit, tmp;

    if (val < 32) {
        bit = 1 << (val);
        tmp = world.chars[cn].data[CHD_KILLFLAGS1ST] & bit;
        world.chars[cn].data[CHD_KILLFLAGS1ST] |= bit;
        return tmp;
    } else if (val < 64) {
        bit = 1 << (val - 32);
        tmp = world.chars[cn].data[CHD_KILLFLAGS1ST + 1] & bit;
        world.chars[cn].data[CHD_KILLFLAGS1ST + 1] |= bit;
        return tmp;
    } else if (val < 96) {
        bit = 1 << (val - 64);
        tmp = world.chars[cn].data[CHD_KILLFLAGS1ST + 2] & bit;
        world.chars[cn].data[CHD_KILLFLAGS1ST + 2] |= bit;
        return tmp;
    } else {
        bit = 1 << (val - 96);
        tmp = world.chars[cn].data[CHD_KILLFLAGS1ST + 3] & bit;
        world.chars[cn].data[CHD_KILLFLAGS1ST + 3] |= bit;
        return tmp;
    }
}

const char *get_class_name(int nr)
{
    /* CS, 991128: Check for out-of-bounds on class number */
    if (nr < 0) {
        xlog("error: get_class_name(%d)", nr);
        return "err... nothing";
    } else if (nr >= (int)ARRAYSIZE(npc_class)) {
        xlog("error: get_class_name(%d)", nr);
        return "umm... whatzit";
    }
    return npc_class[nr].name;
}

/* Convert case in str as for a proper name: 1st is capital, others lower.
   BEWARE, this function changes its argument! */
void titlecase_str(char *str)
{
    if (*str) {
        *str = toupper(*str);
        for (str++; *str; str++) {
            *str = tolower(*str);
        }
    }
}

/* Returns 1 if the <abbr> is an abbreviation of <name> */
int prefix(const char *abbr, const char *name)
{
    if (!*abbr) {
        return 0;
    }
    for (; *abbr; abbr++, name++) {
        if (*abbr != *name) {
            return 0;
        }
    }
    return 1;
}

/* Convert a time difference in ticks to a number of months, days, hours, minutes */
/* NOTE: The time string returned is a shared static, so it will not keep fresh
   if someone else calls this function. */
char *ago_string(int dt)
{
    int minutes, hours, days, months;
    static char when_string[100];

    minutes = dt / (60 * TICKS);
    if (minutes <= 0) {
        strcpy(when_string, "just now");
    } else if (minutes < 60) {
        sprintf(when_string, "%d minutes ago", minutes);
    } else {
        hours = minutes / 60;
        if (hours <= 36) {
            sprintf(when_string, "%d hours ago", hours);
        } else {
            days = hours / 24;
            if (days <= 61) {
                sprintf(when_string, "%d days ago", days);
            } else {
                months = days / 30; // This is sloppy, I know.
                sprintf(when_string, "%d months ago", months);
            }
        }
    }
    return when_string;
}

int use_labtransfer(int cn, int nr, int exp)
{
    int x, y, co;

    for (y = 159; y < 179; y++) {
        for (x = 164; x <= 184; x++) {
            if ((co = world.map[x + y * MAPX].ch) && (world.chars[co].flags & (CF_PLAYER | CF_LABKEEPER))) {
                Character(cn).log(0, "Sorry, the area is still busy. %s is there.\n", world.chars[co].name);
                chlog(cn, "Sorry, the area is still busy. %s is there", world.chars[co].name);
                return 0;
            }
        }
    }

    switch (nr) {
    case 1:
        co = Npc::spawn(CT_GROLMWARRIOR, 0).nr();
        break; // grolms
    case 2:
        co = Npc::spawn(CT_LIZARDWARRIOR, 0).nr();
        break; // lizard
    case 3:
        co = Npc::spawn(CT_SPELLCASTER, 0).nr();
        break; // spellcaster
    case 4:
        co = Npc::spawn(CT_KNIGHT, 0).nr();
        break; // knight
    case 5:
        co = Npc::spawn(CT_UNDEAD, 0).nr();
        break; // undead
    case 6:
        co = Npc::spawn(CT_SKELETON, 0).nr();
        break; // light&dark
    case 7:
        co = Npc::spawn(CT_GOLEM_LAB7, 0).nr();
        break; // underwater
    case 8:
        co = Npc::spawn(CT_GOLEM_LAB8, 0).nr();
        break; // forest / golem
    case 9:
        co = Npc::spawn(CT_LIBRARIAN, 0).nr();
        break; // riddle
    case 10:
        co = Npc::spawn(CT_ICEGARGOYLE, 0).nr();
        break; // seasons
    default:
        Character(cn).log(0, "Sorry, could not determine which enemy to send you.\n");
        chlog(cn, "Sorry, could not determine which enemy to send you");
        return 0;
    }

    if (!co) {
        Character(cn).log(0, "Sorry, could not create your enemy.\n");
        chlog(cn, "Sorry, could not create your enemy");
        return 0;
    }

    if (!Character(co).place_at(174, 172)) {
        Character(cn).log(0, "Sorry, could not place your enemy.\n");
        chlog(cn, "Sorry, could not place your enemy");
        Character(co).destroy_items();
        world.chars[co].used = USE_EMPTY;
        return 0;
    }

    world.chars[co].data[NPD_DIEAT] = world.globals->ticker + 5 * 60 * TICKS; // die in two minutes if not otherwise
    world.chars[co].data[NPD_FIGHTMODE] = 0;                                  // do not interfere in fights
    world.chars[co].data[NPD_FRUST] = 0;                                      // no walking around
    world.chars[co].data[NPD_ATTACKGROUP1ST] = 0;                             // don't attack anyone
    world.chars[co].data[CHD_ENEMY1ST] = 0;                                   // no enemies

    world.chars[co].data[0] = cn;  // person to make solve
    world.chars[co].data[1] = nr;  // labnr
    world.chars[co].data[2] = exp; // exp plr is supposed to get
    world.chars[co].flags |= CF_LABKEEPER | CF_NOSLEEP;
    world.chars[co].flags &= ~CF_RESPAWN;

    npc_add_enemy(co, cn, 1); // make him attack the solver

    if (!Character(cn).transfer_to(174, 166)) {
        Character(cn).log(0, "Sorry, could not transfer you to your enemy.\n");
        chlog(cn, "Sorry, could not transfer you to your enemy");
        Character(co).destroy_items();
        world.chars[co].used = USE_EMPTY;
        return 0;
    }
    chlog(cn, "Entered Labkeeper room");

    return 1;
}

void use_labtransfer2(int cn, int co)
{
    int cc;

    if (IS_COMPANION(cn) && (cc = world.chars[cn].data[CHD_MASTER]) == world.chars[co].data[0]) {
        Character(cc).log(0, "Your Companion killed your enemy.\n");
        finish_laby_teleport(cc, world.chars[co].data[1], world.chars[co].data[2]);
        Character(cn).transfer_to(512, 512);
        chlog(cc, "Labkeeper room solved by GC");
        return;
    }
    if (world.chars[co].data[0] != cn) {
        Character(cn).log(0, "Sorry, this killing does not count, as you're not the designated killer.\n");
        chlog(cn, "Sorry, this killing does not count, as you're not the designated killer");
        return;
    }
    finish_laby_teleport(cn, world.chars[co].data[1], world.chars[co].data[2]);
    chlog(cn, "Solved Labkeeper Room");

    if ((cc = world.chars[cn].data[CHD_COMPANION]) && IS_SANENPC(cc) && IS_COMPANION(cc)) // transfer GC as well
    {
        Character(cc).transfer_to(512, 512);
    }
}

//----------------------

// checks for "bad" words in player talking and mutes them
void player_analyser(int cn, char *text)
{
    if (world.chars[cn].flags & CF_SHUTUP) {
        return;
    }

    if (game().names.is_bad_word(text)) {
        world.chars[cn].data[CHD_BADWORDS] += TICKS * 50;
        if (world.chars[cn].data[CHD_BADWORDS] > TICKS * 120) {
            Character(cn).log(0, "Don't say I didn't warn you. Now I'll shut your mouth for you!\n");
            world.chars[cn].flags |= CF_SHUTUP;
            chlog(cn, "Auto-Shutup for \"%s\" (%d)", text, world.chars[cn].data[CHD_BADWORDS] / TICKS);
        } else if (world.chars[cn].data[CHD_BADWORDS] > TICKS * 80) {
            Character(cn).log(0, "My, what a filthy mouth you have. You'd better keep it closed for a while!\n");
            chlog(cn, "Bad-Mouth warning for \"%s\" (%d)", text, world.chars[cn].data[CHD_BADWORDS] / TICKS);
        }
    }
}

void show_time(int cn)
{
    int hour, minute, day, month, year;

    hour = world.globals->mdtime / (60 * 60);
    minute = (world.globals->mdtime / 60) % 60;
    day = world.globals->mdday % 28 + 1;
    month = world.globals->mdday / 28 + 1;
    year = world.globals->mdyear;

    Character(cn).log(1, "It's %d:%02d on the %d%s%s%s%s%s%s%s of the %d%s%s%s%s month of the year %d.\n", hour, minute,
                      day, day == 1 ? "st" : "", day == 2 ? "nd" : "", day == 3 ? "rd" : "", day == 21 ? "st" : "",
                      day == 22 ? "nd" : "", day == 23 ? "rd" : "", (day > 3 && day < 21) || day > 23 ? "th" : "",
                      month, month == 1 ? "st" : "", month == 2 ? "nd" : "", month == 3 ? "rd" : "",
                      month > 3 ? "th" : "", year);
}

void scprintf(char *dst, const char *format, ...)
{
    va_list va;

    while (*dst) {
        dst++;
    }

    va_start(va, format);
    vsprintf(dst, format, va);
    va_end(va);
}

void effectlist(int cn)
{
    int n;
    char buf[256];

    for (n = 1; n < MAXEFFECT; n++) {
        if (!world.effects[n].used) {
            continue;
        }

        sprintf(buf, "%3d: ", n);

        switch (world.effects[n].type) {
        case 1:
            scprintf(buf, "REMINJ ");
            break;
        case 2:
            scprintf(buf, "RSPAWN (%d,%d t=%d)", world.effects[n].data[FXD_X], world.effects[n].data[FXD_Y],
                     world.effects[n].data[FXD_TEMPLATE]);
            break;
        case 3:
            scprintf(buf, "DTMIST ");
            break;
        case 4:
            scprintf(buf, "TSTONE ");
            break;
        case 5:
            scprintf(buf, "IMAGIC ");
            break;
        case 6:
            scprintf(buf, "GMAGIC ");
            break;
        case 7:
            scprintf(buf, "CMAGIC ");
            break;
        case 8:
            scprintf(buf, "RSMIST ");
            break;
        case 9:
            scprintf(buf, "MCREAT ");
            break;
        case 10:
            scprintf(buf, "RSOBJT ");
            break;
        case 11:
            scprintf(buf, "RQUEUE ");
            break;
        case 12:
            scprintf(buf, "TRMIST ");
            break;
        default:
            scprintf(buf, "?????? ");
            break;
        }
        scprintf(buf, "\n");
        Character(cn).log(0, "%s", buf);
    }
}

#define CAP (world.globals->cap)

void set_cap(int cn, int nr)
{
    if (!nr) {
        world.globals->flags &= ~GF_CAP;
        Character(cn).log(2, "Removed cap, old setting was at %d\n", CAP);
    } else {
        world.globals->flags |= GF_CAP;
        world.globals->cap = nr;
        Character(cn).log(2, "Enabled cap, setting to %d\n", CAP);
    }
}

int cap(int cn, int nr)
{
    int n, place, qsize = 0;

    if (!(world.globals->flags & GF_CAP)) {
        return 0; // no cap if feature is turned off
    }
    if (cn && (world.chars[cn].flags & (CF_GOD))) {
        return 0; // always allow gods to come in all the time
    }
    if (cn) {
        for (n = 1; n < MAXCHARS; n++) // find body for possible grave retrieval
        {
            if (!world.chars[n].used) {
                continue;
            }
            if (!(world.chars[n].flags & CF_BODY)) {
                continue;
            }

            if (world.chars[n].data[CHD_CORPSEOWNER] == cn) {
                return 0; // always allow corpse retrieval
            }
        }
    }

    player[nr].prio += 10;

    if (cn && (world.chars[cn].flags & CF_IMP)) {
        player[nr].prio += 25;
    }; // imps are preferred a lot

    if (cn && (world.chars[cn].flags & CF_STAFF)) {
        player[nr].prio += 10;
    }; // staff is preferred

    if (cn && (world.chars[cn].flags & CF_GOLDEN)) {
        player[nr].prio += 10; // golden list players are preferred
    }
    if (cn && (world.chars[cn].flags & CF_BLACK)) {
        player[nr].prio -= 5; // not blacklisted player get disadvantage
    }
    for (n = place = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        if (n == nr) {
            continue;
        }
        if (player[n].state == LoginState::normal || player[n].state == LoginState::exit) {
            continue;
        }
        if (player[n].prio >= player[nr].prio) {
            place++;
        }
        qsize++;
    }

    world.globals->queuesize = qsize + world.globals->players_online - CAP;

    if (world.globals->players_online + place <= CAP) {
        return 0;
    }

    return place;
}

int soultransform(int cn, int in, int in2, int temp)
{
    Character(cn).release(Item(in));
    Character(cn).release(Item(in2));

    world.items[in].used = USE_EMPTY;
    world.items[in2].used = USE_EMPTY;

    in = Item::create(temp).nr();
    Character(cn).take(Item(in));

    return in;
}

int soulrepair(int cn, int in, int in2)
{
    Character(cn).release(Item(in));
    world.items[in].used = USE_EMPTY;

    world.items[in2] = world.item_templates[world.items[in2].temp];
    world.items[in2].carried = cn;
    world.items[in2].flags |= IF_UPDATE;
    world.items[in2].temp = 0;

    return in2;
}

void souldestroy(int cn, int in)
{
    Character(cn).release(Item(in));
    world.items[in].used = USE_EMPTY;
}

#define over_add(a, b) a = (((int)(a) + (int)(b) > 120) ? (120) : ((a) + (b)))

void soultrans_equipment(int cn, int in, int in2)
{
    int stren, rank, ran;

    rank = world.items[in].data[IDD_SOUL_RANK];

    while (rank) {
        stren = RANDOM(rank + 1);
        rank -= stren;

        if (world.items[in].flags & IF_WEAPON) {
            ran = RANDOM(27);
        } else {
            ran = RANDOM(26);
        }

        switch (ran) {
        case 0:
            world.items[in2].hp[2] += stren * 25;
            world.items[in2].hp[0] += stren * 5;
            break;
        case 1:
            world.items[in2].mana[2] += stren * 25;
            world.items[in2].mana[0] += stren * 5;
            break;

        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
            over_add(world.items[in2].attrib[ran - 2][2], stren * 3);
            world.items[in2].attrib[ran - 2][0] += stren / 2;
            break;

        case 7:
            over_add(world.items[in2].skill[SK_DAGGER][2], stren * 5);
            world.items[in2].skill[SK_DAGGER][0] += stren;
            break;
        case 8:
            over_add(world.items[in2].skill[SK_SWORD][2], stren * 5);
            world.items[in2].skill[SK_SWORD][0] += stren;
            break;
        case 9:
            over_add(world.items[in2].skill[SK_TWOHAND][2], stren * 5);
            world.items[in2].skill[SK_TWOHAND][0] += stren;
            break;
        case 10:
            over_add(world.items[in2].skill[SK_STEALTH][2], stren * 5);
            world.items[in2].skill[SK_STEALTH][0] += stren;
            break;
        case 11:
            over_add(world.items[in2].skill[SK_MSHIELD][2], stren * 5);
            world.items[in2].skill[SK_MSHIELD][0] += stren;
            break;
        case 12:
            over_add(world.items[in2].skill[SK_PROTECT][2], stren * 5);
            world.items[in2].skill[SK_PROTECT][0] += stren;
            break;
        case 13:
            over_add(world.items[in2].skill[SK_ENHANCE][2], stren * 5);
            world.items[in2].skill[SK_ENHANCE][0] += stren;
            break;
        case 14:
            over_add(world.items[in2].skill[SK_STUN][2], stren * 5);
            world.items[in2].skill[SK_STUN][0] += stren;
            break;
        case 15:
            over_add(world.items[in2].skill[SK_CURSE][2], stren * 5);
            world.items[in2].skill[SK_CURSE][0] += stren;
            break;
        case 16:
            over_add(world.items[in2].skill[SK_BLESS][2], stren * 5);
            world.items[in2].skill[SK_BLESS][0] += stren;
            break;
        case 17:
            over_add(world.items[in2].skill[SK_RESIST][2], stren * 5);
            world.items[in2].skill[SK_RESIST][0] += stren;
            break;
        case 18:
            over_add(world.items[in2].skill[SK_BLAST][2], stren * 5);
            world.items[in2].skill[SK_BLAST][0] += stren;
            break;
        case 19:
            over_add(world.items[in2].skill[SK_HEAL][2], stren * 5);
            world.items[in2].skill[SK_HEAL][0] += stren;
            break;
        case 20:
            over_add(world.items[in2].skill[SK_GHOST][2], stren * 5);
            world.items[in2].skill[SK_GHOST][0] += stren;
            break;
        case 21:
            over_add(world.items[in2].skill[SK_IMMUN][2], stren * 5);
            world.items[in2].skill[SK_IMMUN][0] += stren;
            break;
        case 22:
            over_add(world.items[in2].skill[SK_SURROUND][2], stren * 5);
            world.items[in2].skill[SK_SURROUND][0] += stren;
            break;
        case 23:
            over_add(world.items[in2].skill[SK_CONCEN][2], stren * 5);
            world.items[in2].skill[SK_CONCEN][0] += stren;
            break;
        case 24:
            over_add(world.items[in2].skill[SK_WARCRY][2], stren * 5);
            world.items[in2].skill[SK_WARCRY][0] += stren;
            break;
        case 25:
            world.items[in2].armor[0] += stren / 2;
            break;
        case 26:
            world.items[in2].weapon[0] += stren / 2;
            break;
        default:
            xlog("should never happen in soultrans_equipment()");
            break;
        }
    }

    world.items[in2].temp = 0;
    world.items[in2].flags |= IF_UPDATE | IF_IDENTIFIED | IF_NOREPAIR | IF_SOULSTONE;

    world.items[in2].min_rank = max(world.items[in].data[IDD_SOUL_RANK], (unsigned int)world.items[in2].min_rank);

    if (!world.items[in2].max_damage) {
        world.items[in2].max_damage = 60000;
    }

    souldestroy(cn, in);

    sprintf(world.items[in2].description, "A %s enhanced by a rank %d soulstone.", world.items[in2].name,
            world.items[in].data[IDD_SOUL_RANK]);
}

int SoulstoneKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int in2, rank;

    if (!IS_SANECHAR(cn)) {
        return 0;
    }
    if (!IS_SANEITEM(in)) {
        return 0;
    }

    if (!(in2 = world.chars[cn].citem)) {
        Character(cn).log(1,
                          "Try using something with the soulstone. That is, click on the stone with an item under your "
                          "cursor.\n");
        return 0;
    }

    if (!IS_SANEITEM(in2)) {
        return 0;
    }

    if (world.items[in2].driver == IDR_SOULSTONE) {
        world.items[in].data[IDD_SOUL_EXP] += RANDOM(world.items[in2].data[IDD_SOUL_EXP] + 1);
        rank = Ranks::rank_of(world.items[in].data[IDD_SOUL_EXP]);
        world.items[in].data[IDD_SOUL_RANK] = rank;
        sprintf(world.items[in].description, "Level %d soulstone, holding %d exp.", rank,
                world.items[in].data[IDD_SOUL_EXP]);

        if (rank > 20) {
            Character(cn).log(1, "That's as high as they go.\n");
        }

        souldestroy(cn, in2);

        return 1;
    }

    switch (world.items[in2].temp) {
    case 18:
        in = soultransform(cn, in, in2, 101);
        world.items[in].hp[0] += 10;
        return 1; // red flower
    case 46:
        in = soultransform(cn, in, in2, 102);
        world.items[in].mana[0] += 10;
        return 1; // purple flower
    case 91:
        in = soulrepair(cn, in, in2);
        world.items[in].max_age[1] *= 4;
        return 1; // torch
    case 100:
        in = soultransform(cn, in, in2, 102);
        return 1; // flask

    case 101:
        souldestroy(cn, in);
        world.items[in].hp[0] += 10;
        return 1; // healing potion
    case 102:
        souldestroy(cn, in);
        world.items[in].mana[0] += 10;
        return 1; // mana potion

    case 27:
    case 28:
    case 29:
    case 30:
    case 31:
    case 32:
    case 33:
    case 34:
    case 35:
    case 36:
    case 37:
    case 38:
    case 39:
    case 40:
    case 41:
    case 42:
    case 43:
    case 44:
    case 51:
    case 52:
    case 53:
    case 54:
    case 55:
    case 56:
    case 57:
    case 58:
    case 59:
    case 60:
    case 61:
    case 62:
    case 63:
    case 64:
    case 65:
    case 66:
    case 67:
    case 68:
    case 69:
    case 70:
    case 71:
    case 72:
    case 73:
    case 74:
    case 75:
    case 76:
    case 77:
    case 78:
    case 79:
    case 80:
    case 94:
    case 95:
    case 96:
    case 97:
    case 98:
    case 99:
    case 116:
    case 125:
    case 158:
    case 501:
    case 502:
    case 503:
    case 523:
    case 524:
    case 813:
    case 981:
    case 982:
    case 983:
    case 984:
    case 985:
    case 986:
        soultrans_equipment(cn, in, in2);
        return 1;
    default:
        Character(cn).log(1, "Nothing happened.\n");
        return 0;
    }
}

/*
 #define SIZE 50

   void test_filesend(int nr,int size)
   {
        static char buf[16384];
        int n,trans;
        static int sent=0;

        for (n=0; n<sizeof(buf); n++) buf[n]=RANDOM(256);

        sent+=size/3;

        trans=(SIZE*player[nr].rtick)-sent;

        if (trans<5) return;

        trans=min(1024,trans);

        plog(nr,"trans=%d, allow=%d, sent=%d",trans,(SIZE*player[nr].rtick),sent);

        buf[0]=SV_IGNORE;
 *(unsigned int*)(buf+1)=trans;
        xsend(nr,buf,trans);
        sent+=trans;

   }*/

/* read()/write() with the result checked: one call, exactly like the plain
   function (the callers handled no errors), but a failed or short transfer
   is logged instead of silently ignored */
ssize_t xread(int fd, void *buf, size_t len)
{
    ssize_t ret = read(fd, buf, len);

    if (ret != (ssize_t)len) {
        xlog("read(%d, %zu bytes) returned %zd: %s", fd, len, ret, ret < 0 ? strerror(errno) : "short read");
    }
    return ret;
}

ssize_t xwrite(int fd, const void *buf, size_t len)
{
    ssize_t ret = write(fd, buf, len);

    if (ret != (ssize_t)len) {
        xlog("write(%d, %zu bytes) returned %zd: %s", fd, len, ret, ret < 0 ? strerror(errno) : "short write");
    }
    return ret;
}
