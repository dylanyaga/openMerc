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
 * Characterisation test for the # commands (do.cpp do_command): every
 * command name, typed in full, as its shortest prefix and misspelt, with a
 * few kinds of arguments, said by each kind of speaker (player, shut-up
 * player, staff, imp, god, creator, greater god, Purple of Honour leader,
 * a usurped NPC, a plain NPC). What the speaker and a bystander are told,
 * the speaker's, the bystander's and a target NPC's records and the
 * world's globals are folded into a digest. Recorded on the code before
 * the commands moved into a table; see test_characterize.cpp for the idea.
 *
 * Left out: #save (writes a file and names its path in the reply).
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"

namespace {

void lift_char(int cn)
{
    int m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (m > 0 && m < MAPX * MAPY && world.map[m].ch == (unsigned)cn) {
        world.map[m].ch = 0;
    }
}

/* every name do_command checks, in its order (duplicates are separate checks) */
const char *const names[] = {
        "afk",       "allow",      "announce", "addban",     "bow",       "balance",    "black",       "build",
        "cap",       "caution",    "ccp",      "closenemey", "create",    "creator",    "deposit",     "depot",
        "delban",    "diffi",      "effect",   "emote",      "enemy",     "enter",      "exit",        "eras",
        "erase",     "fightback",  "follow",   "force",      "gtell",     "gold",       "golden",      "group",
        "gargoyle",  "ggold",      "give",     "goto",       "god",       "greatergod", "greaterinv",  "grolm",
        "grolminfo", "grolmstart", "help",     "ignore",     "iignore",   "iinfo",      "immortal",    "imp",
        "info",      "init",       "infrared", "invisible",  "ipshow",    "itell",      "kick",        "lag",
        "leave",     "light",      "look",     "lookdepot",  "lookinv",   "lookequip",  "looting",     "lower",
        "luck",      "listban",    "listimps", "listgolden", "listblack", "mayhem",     "mark",        "me",
        "mirror",    "noshout",    "nostaff",  "notell",     "name",      "nodesc",     "nolist",      "noluck",
        "nowho",     "npclist",    "passwor",  "password",   "poh",       "pol",        "prof",        "purple",
        "purpl",     "peras",      "perase",   "pktcnt",     "pktcl",     "rac",        "rais",        "raise",
        "recall",    "respawn",    "s",        "shout",      "safe",      "seen",       "send",        "shutup",
        "skill",     "skua",       "slap",     "sort",       "soulstone", "speedy",     "spellignore", "sprite",
        "stell",     "stat",       "staff",    "steal",      "summon",    "tell",       "tavern",      "temple",
        "thrall",    "time",       "tinfo",    "top",        "u",         "unique",     "usurp",       "who",
        "wave",      "withdraw",   "write",    "zzz",
};

enum Speaker {
    PLAYER,
    SHUTUP,
    STAFF,
    IMP,
    GOD,
    CREATOR,
    GREATERGOD,
    POH_LEADER,
    USURPED,
    MOB,
    SPEAKERS
};

const unsigned long long rank_bits =
        CF_GOD | CF_CREATOR | CF_GREATERGOD | CF_IMP | CF_STAFF | CF_USURP | CF_SHUTUP | CF_POH_LEADER | CF_PLAYER;

unsigned long long flags_of(int kind)
{
    switch (kind) {
    case PLAYER:
        return CF_PLAYER;
    case SHUTUP:
        return CF_PLAYER | CF_SHUTUP;
    case STAFF:
        return CF_PLAYER | CF_STAFF;
    case IMP:
        return CF_PLAYER | CF_IMP;
    case GOD:
        return CF_PLAYER | CF_GOD;
    case CREATOR:
        return CF_PLAYER | CF_GOD | CF_CREATOR;
    case GREATERGOD:
        return CF_PLAYER | CF_GOD | CF_CREATOR | CF_GREATERGOD;
    case POH_LEADER:
        return CF_PLAYER | CF_POH_LEADER;
    case USURPED:
        return CF_USURP;
    default:
        return 0;
    }
}

/* the record, with the password's bytes after its NUL zeroed: #password
   copies 15 bytes from an argument buffer only the start of which is set
   (legacy: stack bytes past the NUL end up in passwd) */
void fold_record(Digest &d, int cn)
{
    struct character c = world.chars[cn];
    size_t len = strnlen(c.passwd, sizeof(c.passwd));
    memset(c.passwd + len, 0, sizeof(c.passwd) - len);
    fold_bytes(d, &c, sizeof(c));
}

void fold_items_of(Digest &d, int cn)
{
    struct character &c = world.chars[cn];
    for (int n = 0; n < 40; n++) {
        unsigned int in = c.item[n];
        d.add(in);
        if (in && in < MAXITEM) {
            fold_bytes(d, &world.items[in], sizeof(struct item));
        }
    }
    d.add(c.citem);
    if (c.citem && !(c.citem & 0x80000000) && c.citem < MAXITEM) {
        fold_bytes(d, &world.items[c.citem], sizeof(struct item));
    }
}

/* one speaker kind in its own world */
unsigned long long run_speaker(int kind)
{
    OpenWorld w;
    srandom(53 + kind);
    game().item_pool.init();
    game().pathfinder.init();
    ensure_see_map();
    Digest d;
    Rng r(0xc0de + kind);

    const int dorun = 1, litan = 1352;
    std::vector<int> npcs = chars_where(is_npc, 400);
    REQUIRE(npcs.size() > 100);
    int target = npcs[50];
    int speaker = kind == USURPED || kind == MOB ? npcs[60] : dorun;

    int m = 300 + 300 * MAPX;
    stand(speaker, m % MAPX, m / MAPX);
    stand(litan, m % MAPX + 2, m / MAPX);
    lift_char(target);
    stand(target, m % MAPX + 1, m / MAPX + 2);
    for (int yy = -10; yy <= 10; yy++) {
        for (int xx = -10; xx <= 10; xx++) {
            world.map[m + xx + yy * MAPX].light = 200;
        }
    }
    /* some characters for the lists (#listblack, #listgolden, #listimps, #who) */
    for (int k = 0; k < 6; k++) {
        world.chars[npcs[100 + k]].flags |= k < 2 ? CF_BLACK : k < 4 ? CF_GOLDEN : CF_IMP;
    }
    world.chars[litan].flags |= CF_GOLDEN;
    unsigned long long base = (world.chars[speaker].flags & ~rank_bits) | flags_of(kind);
    world.chars[speaker].flags = base;
    set_old_slot(world.chars[speaker], 'a', 71, 0);

    /* an unused character slot below MAXTITEM (recorded while #shutup and #create still read past
       their arrays for bigger numbers; tests/test_god.cpp tests those) */
    int free_slot = MAXTITEM - 1;
    while (world.chars[free_slot].used != USE_EMPTY) {
        free_slot--;
    }
    char unused[16];
    snprintf(unused, sizeof(unused), " %d", free_slot);
    char target_nr[16];
    snprintf(target_nr, sizeof(target_nr), " %d", target);
    std::vector<std::string> args = {"",
                                     target_nr,
                                     " 1352",
                                     " Tomtane",
                                     std::string(target_nr) + " 5",
                                     " 12 34",
                                     " \"hello there\" 3",
                                     " Tomtane hello",
                                     " 0",
                                     unused};

    capture_stderr([&] {
        Listener ls(MAXPLAYER - 1), lb(MAXPLAYER - 2);
        ls.attach(speaker);
        lb.attach(litan);
        for (const char *name : names) {
            std::string full = name;
            std::vector<std::string> spellings = {full, full.substr(0, 1), full + "q"};
            if (full.size() > 2) {
                spellings.push_back(full.substr(0, full.size() - 1));
            }
            if (full.size() > 3) { /* decides between neighbours with the same start */
                spellings.push_back(full.substr(0, 2));
            }
            if (full.size() > 4) {
                spellings.push_back(full.substr(0, 3));
            }
            for (const std::string &cmd : spellings) {
                for (int k = 0; k < 2; k++) {
                    std::string line = cmd + args[r.next((int)args.size())];
                    world.chars[speaker].flags = (world.chars[speaker].flags & ~rank_bits) | flags_of(kind);
                    world.chars[speaker].used = USE_ACTIVE;
                    world.chars[speaker].misc_action = DR_IDLE;
                    set_old_slot(world.chars[speaker], 'a', 71, 0);
                    /* commands may move the connections (#gargoyle, #usurp, #kick, #tavern): back to the listeners */
                    ls.attach(speaker);
                    lb.attach(litan);
                    world.chars[litan].used = USE_ACTIVE;
                    char buf[200];
                    snprintf(buf, sizeof(buf), "%s", line.c_str());
                    Character(speaker).command(buf);
                    d.add((long long)line.size());
                    for (char ch : line) {
                        d.add(ch);
                    }
                    for (int cn : {speaker, litan, target}) {
                        fold_record(d, cn);
                        fold_items_of(d, cn);
                    }
                    fold_bytes(d, world.globals.data(), sizeof(struct global));
                    ls.fold(d);
                    lb.fold(d);
                }
            }
        }
    });
    return d.h;
}

} // namespace

/* one case per kind of speaker, so the parallel runner (tests/run_unit.py) runs them side by side */
static void check_speaker(int kind, unsigned long long want)
{
    game().clock.set_mode(Clock::Mode::simulated); /* #kick, #time, #who... read the clock */
    CHECK(run_speaker(kind) == want);
    game().clock.set_mode(Clock::Mode::real);
}

TEST_CASE("characterize: # commands said by a player")
{
    check_speaker(PLAYER, 11948323673872847736ULL);
}

TEST_CASE("characterize: # commands said by a shut-up player")
{
    check_speaker(SHUTUP, 5698562958203803293ULL);
}

TEST_CASE("characterize: # commands said by staff")
{
    check_speaker(STAFF, 11581109814134550649ULL);
}

TEST_CASE("characterize: # commands said by an imp")
{
    check_speaker(IMP, 4257645682623002059ULL);
}

TEST_CASE("characterize: # commands said by a god")
{
    check_speaker(GOD, 15558940589914042027ULL);
}

TEST_CASE("characterize: # commands said by a creator")
{
    check_speaker(CREATOR, 14952534828255668035ULL);
}

TEST_CASE("characterize: # commands said by a greater god")
{
    check_speaker(GREATERGOD, 8053285570026937467ULL);
}

TEST_CASE("characterize: # commands said by the Purple of Honour leader")
{
    check_speaker(POH_LEADER, 13216225164457543442ULL);
}

TEST_CASE("characterize: # commands said by a usurped NPC")
{
    check_speaker(USURPED, 17849407681323950011ULL);
}

TEST_CASE("characterize: # commands said by a plain NPC")
{
    check_speaker(MOB, 12345743957336324008ULL);
}
