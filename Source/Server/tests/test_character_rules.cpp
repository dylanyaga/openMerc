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
 * What differs between the five sorts of character: a player, an NPC a god
 * usurps, a usurped companion ("usurp wins": it is treated as any usurped
 * NPC), a companion and any other NPC. One record is turned into each in turn.
 */
#include "testutil.h"

#include <stdio.h>
#include <string.h>

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "app/app.h"
#include "net/connection.h"
#include "game/characters/character_rules.h"
#include "game/skills/skill_driver.h"

#include "characterize.h"

namespace {

enum Sort {
    PLAYER,
    USURPED,
    USURPED_COMPANION,
    COMPANION,
    NPC
};
const char *const sort_names[] = {"player", "usurped", "usurped companion", "companion", "npc"};

struct Cast {
    int cn;     /* the record that becomes each sort */
    int master; /* a player */
    int god;    /* whose body a usurped NPC gives the connection back to */
    struct character plain;

    Cast()
    {
        const std::vector<int> npcs = chars_where(is_npc, 3);
        cn = npcs.at(0);
        god = npcs.at(1);
        master = 1344;
        stand(master, 400, 400);
        stand(cn, 400, 400);
        plain = world.chars[cn];
        plain.flags &= ~(unsigned long long)(CF_PLAYER | CF_USURP | CF_LABKEEPER | CF_STONED | CF_UNDEAD);
        plain.temp = 1;
        plain.npc_state.master = master;
        plain.npc.die_at = 0;
        plain.luck = -1000;
        plain.alignment = 10000;
        plain.used = USE_ACTIVE;
    }
    Character become(Sort s) const
    {
        struct character &c = world.chars[cn];
        const int player = c.connection;
        c = plain;
        c.connection = player;
        if (s == PLAYER) {
            c.flags |= CF_PLAYER;
        }
        if (s == USURPED || s == USURPED_COMPANION) {
            c.flags |= CF_USURP;
        }
        if (s == USURPED_COMPANION || s == COMPANION) {
            c.temp = CT_COMPANION;
        }
        return Character(cn);
    }
};

} // namespace

TEST_CASE("character rules: fights, experience and looks, for each sort of character")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    Cast cast;

    struct Row {
        bool pvp, weapon_wears, armor_wears, exp_when_hit, serves_master, angers_gods, announces_looks,
                fights_as_master, answers_as_master;
        int mayhem, luck;
    };
    const Row expected[] = {
            /* player */ {true, true, true, false, false, false, true, false, false, 0, -5},
            /* usurped */ {false, false, false, true, true, true, false, false, false, 10, 0},
            /* usurped companion */ {false, false, false, true, true, true, false, false, false, 10, 0},
            /* companion */ {false, false, false, true, true, true, false, true, true, 10, 0},
            /* npc */ {false, false, false, true, true, true, false, false, false, 10, 0},
    };
    for (Sort s : {PLAYER, USURPED, USURPED_COMPANION, COMPANION, NPC}) {
        INFO(sort_names[s]);
        Character c = cast.become(s), master(cast.master);
        const CharacterRules &r = c.rules();
        const Row got = {r.fight.pvp,
                         r.fight.weapon_wears,
                         r.fight.armor_wears,
                         r.fight.gives_exp_when_hit,
                         r.fight.serves(c, master),
                         r.death.angers_gods(c),
                         r.look.announces_looks,
                         r.fight.fights_for(c) == master,
                         r.fight.answers_for(c) == master,
                         r.fight.mayhem_bonus,
                         r.fight.luck_penalty(c)};
        const Row &e = expected[s];
        CHECK(got.pvp == e.pvp);
        CHECK(got.weapon_wears == e.weapon_wears);
        CHECK(got.armor_wears == e.armor_wears);
        CHECK(got.exp_when_hit == e.exp_when_hit);
        CHECK(got.serves_master == e.serves_master);
        CHECK(got.angers_gods == e.angers_gods);
        CHECK(got.announces_looks == e.announces_looks);
        CHECK(got.fights_as_master == e.fights_as_master);
        CHECK(got.answers_as_master == e.answers_as_master);
        CHECK(got.mayhem == e.mayhem);
        CHECK(got.luck == e.luck);
    }
}

TEST_CASE("character rules: regeneration, a spell running out, speech and death, for each sort of character")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    Cast cast;
    Listener own(MAXPLAYER - 1), masters(MAXPLAYER - 2);
    own.attach(cast.cn);
    masters.attach(cast.master);
    globals()->fullmoon = 1;

    for (Sort s : {PLAYER, USURPED, USURPED_COMPANION, COMPANION, NPC}) {
        INFO(sort_names[s]);
        const bool played = s == PLAYER || s == USURPED || s == USURPED_COMPANION;

        /* the full moon speeds only a player's healing */
        Character c = cast.become(s);
        c->status = 0;
        c->stunned = 0;
        c->hp[ST_TOTAL] = 100;
        c->a_hp = 5000;
        c->skill[SK_REGEN][ST_BARE] = 0;
        c->worn[WN_NECK] = 0;
        for (int n = 0; n < MAXSPELL; n++) {
            c->spell[n] = 0;
        }
        c.regenerate();
        CHECK((int)c->a_hp == (s == PLAYER ? 5080 : 5040));

        /* only a player drowns */
        const int m = XY2M(c->x, c->y);
        world.map[m].flags |= MF_UWATER;
        c->a_hp = 5000;
        c.regenerate();
        world.map[m].flags &= ~(unsigned long long)MF_UWATER;
        CHECK((c->a_hp < 5000) == (s == PLAYER));

        /* a spell with 30 seconds left: told to whoever plays, or by a companion to its master */
        struct item &bless = world.items[STATS_ITEM1];
        memset(&bless, 0, sizeof(bless));
        bless.used = USE_ACTIVE;
        bless.temp = SK_BLESS;
        strcpy(bless.name, "Bless");
        bless.active = seconds(30) + 1;
        c->spell[0] = STATS_ITEM1;
        own.text();
        masters.text();
        capture_stderr([&] { c.regenerate(); });
        CHECK((own.text().find("is about to run out") != std::string::npos) == played);
        CHECK((masters.text().find("is running out") != std::string::npos) == (s == COMPANION));
        c->spell[0] = 0;

        /* speech: logged for whoever plays */
        char line[] = "hello there";
        c->player.say_count = 0;
        const std::string said = logged([&] { c.say(line); });
        CHECK((said.find("Says") != std::string::npos) == played);

        /* death: a usurped NPC hands the connection back to the god's own body */
        c->any.usurped_by = s == USURPED || s == USURPED_COMPANION ? cast.god : 0;
        world.chars[cast.god].connection = 0;
        world.chars[cast.god].used = USE_ACTIVE;
        const int nr = c->connection;
        capture_stderr([&] { c.die(Character()); });
        CHECK((int)world.chars[cast.god].connection == (s == USURPED || s == USURPED_COMPANION ? nr : 0));
        if (s == PLAYER) {
            CHECK(c.is_player()); /* alive again, at the temple */
        } else {
            CHECK(c.is_body());
        }
        stand(cast.cn, 400, 400);
        own.attach(cast.cn);
    }
}
