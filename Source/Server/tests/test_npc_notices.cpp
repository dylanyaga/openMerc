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
 * An NPC's notices (npc_brain.h): NpcBrain::msg turns an NT_ message into
 * the handler for its type, with the message's data as typed arguments;
 * handlers a brain doesn't override do nothing.
 */
#include "testutil.h"

#include <string.h>

#include <string>

#include "core/server.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/brains/stunrun_brain.h"
#include "game/npc/brains/generic_brain.h"
#include "game/npc/brains/city_attack_brain.h"
#include "game/npc/brains/malte_brain.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/sights/city_guard_sight.h"

namespace {

/* records which handler ran with what */
class RecordingBrain final : public NpcBrain {
  public:
    mutable std::string got;

    int high(Npc) const override
    {
        return 0;
    }
    void low(Npc) const override
    {}
    int on_got_hit(Npc npc, Character attacker, int damage) const override
    {
        return note("got_hit", npc, attacker.nr(), damage);
    }
    int on_got_miss(Npc npc, Character attacker) const override
    {
        return note("got_miss", npc, attacker.nr());
    }
    int on_did_hit(Npc npc, Character victim, int damage) const override
    {
        return note("did_hit", npc, victim.nr(), damage);
    }
    int on_did_miss(Npc npc, Character victim) const override
    {
        return note("did_miss", npc, victim.nr());
    }
    int on_did_kill(Npc npc, Character victim) const override
    {
        return note("did_kill", npc, victim.nr());
    }
    int on_got_exp(Npc npc, int exp) const override
    {
        return note("got_exp", npc, exp);
    }
    int on_see_kill(Npc npc, Character killer, Character victim) const override
    {
        return note("see_kill", npc, killer.nr(), victim.nr());
    }
    int on_see_hit(Npc npc, Character attacker, Character victim) const override
    {
        return note("see_hit", npc, attacker.nr(), victim.nr());
    }
    int on_see_miss(Npc npc, Character attacker, Character victim) const override
    {
        return note("see_miss", npc, attacker.nr(), victim.nr());
    }
    int on_give(Npc npc, Character giver, int in, int money) const override
    {
        return note("give", npc, giver.nr(), in, money);
    }
    int on_see(Npc npc, Character other) const override
    {
        return note("see", npc, other.nr());
    }
    int on_died(Npc npc, Character killer) const override
    {
        return note("died", npc, killer.nr());
    }
    int on_shout(Npc npc, Character shouter, int code, int x, int y) const override
    {
        return note("shout", npc, shouter.nr(), code, x, y);
    }
    int on_hit_me(Npc npc, Character other) const override
    {
        return note("hit_me", npc, other.nr());
    }

  private:
    int note(const char *what, Character npc, int a = 0, int b = 0, int c = 0, int d = 0) const
    {
        got = std::string(what) + " " + std::to_string(npc.nr()) + " " + std::to_string(a) + " " + std::to_string(b) +
              " " + std::to_string(c) + " " + std::to_string(d);
        return 1;
    }
};

/* overrides nothing: every handler is the default */
class QuietBrain final : public NpcBrain {
  public:
    int high(Npc) const override
    {
        return 0;
    }
    void low(Npc) const override
    {}
};

} // namespace

TEST_CASE("npc notices: each NT_ message reaches its handler with its data")
{
    OpenWorld w;
    RecordingBrain b;
    Npc npc = Character(first_npc()).as_npc();
    REQUIRE(npc);
    const std::string n = std::to_string(npc.nr());
    struct {
        int type, d1, d2, d3, d4;
        std::string want;
    } rows[] = {
            {NT_GOTHIT, 7, 12, 0, 0, "got_hit " + n + " 7 12 0 0"},
            {NT_GOTMISS, 7, 0, 0, 0, "got_miss " + n + " 7 0 0 0"},
            {NT_DIDHIT, 8, 13, 0, 0, "did_hit " + n + " 8 13 0 0"},
            {NT_DIDMISS, 8, 0, 0, 0, "did_miss " + n + " 8 0 0 0"},
            {NT_DIDKILL, 9, 0, 0, 0, "did_kill " + n + " 9 0 0 0"},
            {NT_GOTEXP, 500, 0, 0, 0, "got_exp " + n + " 500 0 0 0"},
            {NT_SEEKILL, 3, 4, 0, 0, "see_kill " + n + " 3 4 0 0"},
            {NT_SEEHIT, 3, 4, 0, 0, "see_hit " + n + " 3 4 0 0"},
            {NT_SEEMISS, 3, 4, 0, 0, "see_miss " + n + " 3 4 0 0"},
            {NT_GIVE, 5, 1234, 77, 0, "give " + n + " 5 1234 77 0"},
            {NT_SEE, 6, 0, 0, 0, "see " + n + " 6 0 0 0"},
            {NT_DIED, 2, 0, 0, 0, "died " + n + " 2 0 0 0"},
            {NT_SHOUT, 11, 3, 500, 501, "shout " + n + " 11 3 500 501"},
            {NT_HITME, 10, 0, 0, 0, "hit_me " + n + " 10 0 0 0"},
    };
    for (const auto &r : rows) {
        b.got.clear();
        INFO(r.want);
        CHECK(b.msg(npc, r.type, r.d1, r.d2, r.d3, r.d4) == 1);
        CHECK(b.got == r.want);
    }
}

TEST_CASE("npc notices: the default handlers do nothing; an unknown type is logged")
{
    OpenWorld w;
    QuietBrain q;
    Npc npc = Character(first_npc()).as_npc();
    REQUIRE(npc);

    for (int type : {NT_GOTHIT, NT_GOTMISS, NT_DIDHIT, NT_DIDMISS, NT_DIDKILL, NT_GOTEXP, NT_SEEKILL, NT_SEEHIT,
                     NT_SEEMISS, NT_GIVE, NT_SEE, NT_DIED, NT_SHOUT, NT_HITME}) {
        CHECK(q.msg(npc, type, 1, 2, 3, 4) == 0);
    }
    std::string text = logged([&] { CHECK(q.msg(npc, 99, 1, 2, 3, 4) == 0); });
    CHECK(text.find("Unknown NPC message for " + std::to_string(npc.nr())) != std::string::npos);
    CHECK(text.find(": 99") != std::string::npos);
}

TEST_CASE("npc notices: a dead NPC (its corpse during the death mist) reacts to nothing")
{
    /* the corpse lies on its tile for the death mist's first 9 ticks; seeing a player
       there marked it awake and could make it add enemies or speak */
    OpenWorld w;
    const int litan = 1344;
    Character npc;
    for (Character c : Character::all()) {
        if (!c.is_player() && !c.is_body() && c.data(NPD_SPECIAL) == NSP_NONE && c->used == USE_ACTIVE) {
            npc = c;
            break;
        }
    }
    REQUIRE(npc);

    npc.set_data(NPD_NOSLEEP, 0);
    npc.notify(NT_SEE, litan, 0, 0, 0);
    CHECK(npc.data(NPD_NOSLEEP) != 0); /* alive: it noticed the player */

    npc->flags |= CF_BODY;
    npc.set_data(NPD_NOSLEEP, 0);
    struct character before = npc.rec();
    npc.notify(NT_SEE, litan, 0, 0, 0);
    CHECK(memcmp(&before, &npc.rec(), sizeof(before)) == 0);
}
