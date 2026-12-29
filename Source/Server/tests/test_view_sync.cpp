/**************************************************************************

This file is part of 'Mercenaries of Astonia v2'
Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
All rights reserved.

openMerc, the 2026 modernization: Dylan Yaga.
If you use this version, please credit both: "based on the Mercenaries
of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * What a client is told (game/session/view_sync.cpp): its own values and
 * slots, the tiles around it, and only what changed. Each case builds a
 * player on a blank world, lets the first update tell it everything (as at
 * login), changes one thing and reads the messages.
 */
#include "testutil.h"

#include <string.h>

#include <map>
#include <optional>
#include <vector>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "game/quests/quests.h"
#include "core/helper.h"
#include "game/session/view_sync.h"
#include "game/actions/action.h"
#include "game/motions/motion.h"
#include "Common/daylight.h"
#include "Common/envelope.h"
#include "Common/tile_flags.h"

#include "fixture.h"

namespace {

using Messages = std::vector<merc_Envelope>;

struct Rig {
    BlankWorld world_;
    Character me;
    Listener ear{MAXPLAYER - 1};

    explicit Rig(const CharSpec &spec = {})
    {
        me = make_player(spec);
        ear.attach(me.nr());
        Connection &c = ear.c;
        memset(&c.cpl, 0, sizeof(c.cpl));
        memset(c.cmap, 0, sizeof(c.cmap));
        memset(c.smap, 0, sizeof(c.smap));
        memset(c.xmap, 0, sizeof(c.xmap));
        memset(c.visi, 0, sizeof(c.visi));
        c.vx = c.vy = 0;
        c.state = LoginState::normal;
        step(); /* the login: everything is told once */
    }
    /* one update and one send_changes, with the character due for a full comparison */
    Messages step()
    {
        me->flags |= CF_UPDATE;
        game().view.update(ear.c);
        game().view.send_changes(ear.c);
        return listen();
    }
    /* the same, as on a tick when the character has no reason to be looked at (CF_UPDATE off) */
    Messages step_plain()
    {
        me->flags &= ~CF_UPDATE;
        game().view.update(ear.c);
        game().view.send_changes(ear.c);
        return listen();
    }
    /* the brightness of a map tile as the client was last told (for a window that has not moved): 0 bright to 15 dark,
       + 16 * the level of the lamps alone; how many tiles the last step told about */
    std::vector<unsigned> lights = std::vector<unsigned>(TILEX * TILEY);
    int lights_told = 0;

    int light(int mx, int my) const
    {
        return (int)(lights[(size_t)index_of(mx, my)] & 15);
    }
    Messages listen()
    {
        Messages m = messages(ear);

        lights_told = 0;
        for (const merc_Envelope &e : m) {
            if (e.which_body != merc_Envelope_tile_lights_tag) {
                continue;
            }
            const merc_TileLights &l = e.body.tile_lights;
            size_t n = 0;

            REQUIRE(l.run_count % 3 == 0);
            for (unsigned k = 0; k < l.run_count; k += 3) {
                n += l.run[k];
                REQUIRE(n + l.run[k + 1] <= lights.size());
                std::fill_n(lights.begin() + (long)n, l.run[k + 1], l.run[k + 2]);
                n += l.run[k + 1];
                lights_told += (int)l.run[k + 1];
            }
        }
        return m;
    }
    /* the window index of a map tile, and the tile message about it (the last one) */
    int index_of(int mx, int my) const
    {
        return (my - (me->y - TILEY / 2)) * TILEX + (mx - (me->x - TILEX / 2));
    }
    /* a copy: the messages may be a temporary */
    std::optional<merc_Tile> tile(const Messages &m, int mx, int my) const
    {
        std::optional<merc_Tile> found;

        for (const merc_Envelope &e : m) {
            if (e.which_body == merc_Envelope_tiles_tag) {
                for (unsigned k = 0; k < e.body.tiles.tile_count; k++) {
                    if ((int)e.body.tiles.tile[k].index == index_of(mx, my)) {
                        found = e.body.tiles.tile[k];
                    }
                }
            }
        }
        return found;
    }
};

/* the first message of a kind (a copy: the list it came from may be a temporary) */
std::optional<merc_Envelope> body(const Messages &m, pb_size_t tag)
{
    for (const merc_Envelope &e : m) {
        if (e.which_body == tag) {
            return e;
        }
    }
    return std::nullopt;
}

int count(const Messages &m, pb_size_t tag)
{
    int n = 0;

    for (const merc_Envelope &e : m) {
        n += e.which_body == tag;
    }
    return n;
}

/* the slots messages of a kind, flattened */
std::map<int, merc_Slot> slots_of(const Messages &m, merc_Slots_Kind kind)
{
    std::map<int, merc_Slot> out;

    for (const merc_Envelope &e : m) {
        if (e.which_body == merc_Envelope_slots_tag && e.body.slots.kind == kind) {
            for (unsigned k = 0; k < e.body.slots.slot_count; k++) {
                out[(int)e.body.slots.slot[k].index] = e.body.slots.slot[k];
            }
        }
    }
    return out;
}

std::optional<merc_Status> status_of(const Messages &m)
{
    std::optional<merc_Envelope> e = body(m, merc_Envelope_status_tag);

    if (!e) {
        return std::nullopt;
    }
    return e->body.status;
}

} // namespace

TEST_CASE("view sync: a character on a tile is told again when it steps to another frame group, not within one")
{
    Rig rig;
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 3, .y = ARENA_Y});

    rat->status = 16; /* walking up */
    rig.step();
    rat->status = 20; /* still walking up */
    Messages same = rig.step();
    CHECK_FALSE(rig.tile(same, ARENA_X + 3, ARENA_Y).has_value());

    rat->status = 24; /* walking down */
    Messages other = rig.step();
    std::optional<merc_Tile> t = rig.tile(other, ARENA_X + 3, ARENA_Y);

    REQUIRE(t);
    REQUIRE(t->has_character);
    CHECK(t->character.status == 24);
}

TEST_CASE("view sync: an item's animation frame is told only when its group changes")
{
    Rig rig;
    Item lamp = make_item({.name = "lamp", .flags = IF_USE, .status = 2, .x = ARENA_X + 2, .y = ARENA_Y});

    rig.step();
    lamp->status[0] = 4; /* frames 2..5 are one group */
    CHECK_FALSE(rig.tile(rig.step(), ARENA_X + 2, ARENA_Y).has_value());
    lamp->status[0] = 6; /* 6 and 7 */
    std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(t);
    CHECK(t->has_it_status);
    CHECK(t->it_status == 6);
}

TEST_CASE("view sync: backpack slots: the picture and where the item fits, the lit picture when active, once")
{
    Rig rig;
    Item sword = make_item(
            {.name = "sword", .placement = PL_WEAPON, .sprite = 300, .sprite_active = 301, .carrier = rig.me});
    int slot = -1;

    for (auto [n, it] : rig.me.inventory()) {
        if (it.nr() == sword.nr()) {
            slot = n;
        }
    }
    REQUIRE(slot >= 0);
    std::map<int, merc_Slot> told_now = slots_of(rig.step(), merc_Slots_Kind_BACKPACK);

    REQUIRE(told_now.count(slot));
    CHECK(told_now[slot].sprite == 300);
    CHECK(told_now[slot].placement == PL_WEAPON);
    CHECK(slots_of(rig.step(), merc_Slots_Kind_BACKPACK).empty()); /* nothing changed: not told again */

    sword->active = 100; /* switched on: its other picture, told once */
    told_now = slots_of(rig.step(), merc_Slots_Kind_BACKPACK);
    // active changes are told only with IF_UPDATE: the flag asks for the slot again
    CHECK(told_now.empty());
    sword->flags |= IF_UPDATE;
    told_now = slots_of(rig.step(), merc_Slots_Kind_BACKPACK);
    REQUIRE(told_now.count(slot));
    CHECK(told_now[slot].sprite == 301);
    CHECK((sword->flags & IF_UPDATE) == 0u); /* the flag is used up */
    CHECK(slots_of(rig.step(), merc_Slots_Kind_BACKPACK).empty());

    rig.me->item[slot] = 0; /* gone: an empty slot is told */
    told_now = slots_of(rig.step(), merc_Slots_Kind_BACKPACK);
    REQUIRE(told_now.count(slot));
    CHECK(told_now[slot].sprite == 0);
}

TEST_CASE("view sync: worn slots: the picture and where the item fits, once, again when asked to, and when it is gone")
{
    Rig rig;
    Item helmet = carry_item(rig.me, Carried::worn, WN_HEAD, {.name = "helmet", .placement = PL_HEAD, .sprite = 300});
    std::map<int, merc_Slot> told_now = slots_of(rig.step(), merc_Slots_Kind_WORN);

    REQUIRE(told_now.size() == 1);
    REQUIRE(told_now.count(WN_HEAD));
    CHECK(told_now[WN_HEAD].sprite == 300);
    CHECK(told_now[WN_HEAD].placement == PL_HEAD);
    CHECK(slots_of(rig.step(), merc_Slots_Kind_WORN).empty()); /* nothing changed: not told again */

    helmet->sprite[0] = 302;
    helmet->flags |= IF_UPDATE;
    told_now = slots_of(rig.step(), merc_Slots_Kind_WORN);
    REQUIRE(told_now.count(WN_HEAD));
    CHECK(told_now[WN_HEAD].sprite == 302);
    CHECK_FALSE(helmet.has(IF_UPDATE)); /* the flag is used up */
    CHECK(slots_of(rig.step(), merc_Slots_Kind_WORN).empty());

    rig.me->worn[WN_HEAD] = 0;
    told_now = slots_of(rig.step(), merc_Slots_Kind_WORN);
    REQUIRE(told_now.count(WN_HEAD));
    CHECK(told_now[WN_HEAD].sprite == 0);
    CHECK(slots_of(rig.step(), merc_Slots_Kind_WORN).empty());
}

TEST_CASE("view sync: a picture with a high number arrives whole: in the pack, worn, on a spell and in the hand")
{
    Rig rig;

    carry_item(rig.me, Carried::pack, 2, {.name = "sword", .sprite = 40000});
    carry_item(rig.me, Carried::worn, WN_HEAD, {.name = "helmet", .sprite = 40001});
    carry_item(rig.me, Carried::hand, 0, {.name = "stick", .sprite = 40002});
    Item spell = carry_item(rig.me, Carried::pack, 0, {.name = "bless"});
    rig.me->item[0] = 0;
    rig.me->spell[3] = (unsigned)spell.nr();
    spell->sprite[1] = 65535;
    spell->active = spell->duration = 1000;
    const Messages m = rig.step();

    CHECK(slots_of(m, merc_Slots_Kind_BACKPACK)[2].sprite == 40000);
    CHECK(slots_of(m, merc_Slots_Kind_WORN)[WN_HEAD].sprite == 40001);
    CHECK(slots_of(m, merc_Slots_Kind_SPELL)[3].sprite == 65535);
    const auto hand = body(m, merc_Envelope_hand_tag);
    REQUIRE(hand.has_value());
    CHECK(hand->body.hand.sprite == 40002);
}

TEST_CASE("view sync: a spell and what is in the hand are told again when asked to, once")
{
    Rig rig;
    Item held = carry_item(rig.me, Carried::hand, 0, {.name = "stick", .sprite = 40});
    Item spell = carry_item(rig.me, Carried::pack, 0, {.name = "bless"});

    rig.me->item[0] = 0;
    rig.me->spell[3] = (unsigned)spell.nr();
    spell->sprite[1] = 88;
    spell->active = spell->duration = 1000;
    rig.step();
    for (Item it : {held, spell}) {
        it->flags |= IF_UPDATE;
    }
    Messages m = rig.step();
    CHECK(body(m, merc_Envelope_hand_tag).has_value());
    CHECK(slots_of(m, merc_Slots_Kind_SPELL).count(3) == 1);
    CHECK_FALSE(held.has(IF_UPDATE));
    CHECK_FALSE(spell.has(IF_UPDATE));
}

TEST_CASE("view sync: a quest taken on is told with the next changes")
{
    Rig rig;
    Quest q;

    q.number = 1;
    q.title = "Rats";
    q.objectives = {{.goal = QuestGoal::kill, .text = "Rats", .count = 2, .kinds = {5}}};
    game().quests->book = QuestBook({q});
    CHECK_FALSE(body(rig.step(), merc_Envelope_quest_log_entry_tag).has_value());
    game().quests->log.entry(rig.me, 1).underway = true;
    CHECK(body(rig.step(), merc_Envelope_quest_log_entry_tag).has_value());
    CHECK_FALSE(body(rig.step(), merc_Envelope_quest_log_entry_tag).has_value());
}

TEST_CASE("view sync: the name, an attribute, a skill and the pools are told once each time they change")
{
    Rig rig;
    const auto news = [&rig] {
        const Messages m = rig.step();

        return count(m, merc_Envelope_char_name_tag) + count(m, merc_Envelope_stats_tag);
    };

    rig.step();
    CHECK(news() == 0);
    copy_text(rig.me->name, "Anna");
    CHECK(news() == 1);
    CHECK(news() == 0);
    rig.me->attrib[AT_AGIL][ST_MAX]++;
    CHECK(news() == 1);
    CHECK(news() == 0);
    rig.me->skill[SK_SWORD][ST_MAX]++;
    CHECK(news() == 1);
    CHECK(news() == 0);
    for (auto *pool : {rig.me->hp, rig.me->end, rig.me->mana}) {
        pool[ST_MAX]++;
        CHECK(news() == 1);
        CHECK(news() == 0);
    }
}

TEST_CASE("view sync: the cursor: a picture for how much money is held, or the item's")
{
    Rig rig;
    struct Purse {
        unsigned amount;
        Picture picture;
    };
    static const Purse purses[] = {
            {1, Picture::silver_1},         {9, Picture::silver_1},        {10, Picture::silver_10},
            {99, Picture::silver_10},       {100, Picture::gold_1},        {999, Picture::gold_1},
            {1000, Picture::gold_10},       {9999, Picture::gold_10},      {10000, Picture::gold_100},
            {99999, Picture::gold_100},     {100000, Picture::gold_1000},  {999999, Picture::gold_1000},
            {1000000, Picture::gold_10000}, {5000000, Picture::gold_10000}};

    for (const Purse &p : purses) {
        INFO("amount ", p.amount);
        rig.me->citem = 0x80000000 | p.amount;
        std::optional<merc_Envelope> e = body(rig.step(), merc_Envelope_hand_tag);

        REQUIRE(e);
        CHECK(e->body.hand.money == p.amount);
        CHECK(e->body.hand.sprite == game().sprites.number(p.picture));
    }

    Item gem = make_item({.name = "gem", .placement = PL_NECK, .sprite = 55, .sprite_active = 56, .carrier = rig.me});
    rig.me->citem = (unsigned)gem.nr();
    rig.me->item[0] = rig.me->item[1] = 0; /* the gem is held, not in the backpack */
    for (auto [n, it] : rig.me.inventory()) {
        if (it.nr() == gem.nr()) {
            rig.me->item[n] = 0;
        }
    }
    std::optional<merc_Envelope> held = body(rig.step(), merc_Envelope_hand_tag);

    REQUIRE(held);
    CHECK(held->body.hand.sprite == 55);
    CHECK(held->body.hand.placement == PL_NECK);
    CHECK(held->body.hand.money == 0);
    CHECK_FALSE(body(rig.step(), merc_Envelope_hand_tag).has_value()); /* the same cursor: not told again */

    rig.me->citem = 0;
    held = body(rig.step(), merc_Envelope_hand_tag);
    REQUIRE(held);
    CHECK(held->body.hand.sprite == 0);
}

TEST_CASE("view sync: the server's load goes to a god every 32 ticks")
{
    Rig god({.flags = CF_GOD});

    world.globals->load = 4242;
    world.globals->ticker = 64;
    std::optional<merc_Status> s = status_of(god.step());

    REQUIRE(s);
    CHECK(s->has_load);
    CHECK(s->load == 4242);

    world.globals->ticker = 65; /* not due */
    s = status_of(god.step());
    const bool told_load = s && s->has_load;
    CHECK_FALSE(told_load);

    world.globals->ticker = 96;
    s = status_of(god.step());
    REQUIRE(s);
    CHECK(s->has_load);
}

TEST_CASE("view sync: the server's load is not told to a player")
{
    Rig plain;

    world.globals->load = 4242;
    world.globals->ticker = 64;
    std::optional<merc_Status> s = status_of(plain.step());

    const bool told_load = s && s->has_load;
    CHECK_FALSE(told_load);
}

TEST_CASE("view sync: the window scrolls one step in the direction the character moved")
{
    struct Step {
        int dx, dy;
        unsigned direction;
    };
    /* 0 right, 1 left, 2 down, 3 up, 4 left-up, 5 left-down, 6 right-up, 7 right-down */
    static const Step steps[] = {{1, 0, 0},   {-1, 0, 1}, {0, 1, 2},  {0, -1, 3},
                                 {-1, -1, 4}, {-1, 1, 5}, {1, -1, 6}, {1, 1, 7}};

    for (const Step &s : steps) {
        Rig rig;
        INFO("step ", s.dx, ",", s.dy);
        world.map[rig.me->x + rig.me->y * MAPX].ch = 0;
        rig.me->x = rig.me->tox = (short)(rig.me->x + s.dx);
        rig.me->y = rig.me->toy = (short)(rig.me->y + s.dy);
        world.map[rig.me->x + rig.me->y * MAPX].ch = (unsigned)rig.me.nr();
        Messages m = rig.step();
        std::optional<merc_Envelope> e = body(m, merc_Envelope_scroll_tag);

        REQUIRE(e);
        CHECK(e->body.scroll.direction == s.direction);
        CHECK(count(m, merc_Envelope_scroll_tag) == 1);
    }
}

TEST_CASE("view sync: many changed tiles go out in messages that each fit, every tile once")
{
    Rig rig;
    std::map<int, unsigned> painted;

    for (int dy = -9; dy <= 9; dy++) {
        for (int dx = -9; dx <= 9; dx++) {
            const int mx = ARENA_X + dx, my = ARENA_Y + dy;
            const unsigned sprite = 2000u + (unsigned)(dx + 9) + 20u * (unsigned)(dy + 9);

            world.map[mx + my * MAPX].sprite = (unsigned short)sprite;
            painted[rig.index_of(mx, my)] = sprite;
        }
    }
    Messages m = rig.step();
    std::map<int, unsigned> got;
    int tile_messages = 0;

    for (const merc_Envelope &e : m) {
        if (e.which_body == merc_Envelope_tiles_tag) {
            tile_messages++;
            CHECK(e.body.tiles.tile_count >= 1);
            CHECK(e.body.tiles.tile_count <= std::size(e.body.tiles.tile));
            for (unsigned k = 0; k < e.body.tiles.tile_count; k++) {
                const merc_Tile &t = e.body.tiles.tile[k];

                if (t.has_ba_sprite && painted.count((int)t.index)) {
                    CHECK(got.count((int)t.index) == 0); /* once */
                    got[(int)t.index] = t.ba_sprite;
                }
            }
        }
    }
    CHECK(tile_messages > 1);
    CHECK(got == painted);
}

TEST_CASE("view sync: what the ground's flags show: hurt, tomb, death, magic and spell pictures, water and roof")
{
    Rig rig;
    const int mx = ARENA_X + 2, my = ARENA_Y + 1;
    struct map &tile = world.map[mx + my * MAPX];

    tile.light = 60; /* a roofed tile gets no daylight: a lamp lets it be seen */

    /* each picture is a number in the bits of its mask; the lowest bit's value is its step */
    tile.flags |= MF_GFX_TOMB1 * 5 | MF_GFX_DEATH1 * 3 | MF_GFX_SPELL1 * 200 | MF_UWATER | MF_INDOORS | MF_GFX_INJURED |
                  MF_GFX_INJURED1;
    std::optional<merc_Tile> t = rig.tile(rig.step(), mx, my);

    REQUIRE(t);
    REQUIRE(t->has_tomb);
    CHECK(t->tomb == 5);
    CHECK(t->death == 3);
    CHECK(t->spell == 200);
    CHECK(t->injured == 2); /* the bits 1 and 2 mean the second level */
    REQUIRE(t->has_flags);
    CHECK((t->flags & UWATER) != 0);
    CHECK((t->flags & ROOFED) != 0);

    tile.flags &=
            ~(MF_GFX_TOMB | MF_GFX_DEATH | MF_GFX_SPELL | MF_UWATER | MF_INDOORS | MF_GFX_INJURED | MF_GFX_INJURED1);
    t = rig.tile(rig.step(), mx, my);
    REQUIRE(t);
    CHECK(t->tomb == 0);
    CHECK(t->death == 0);
    CHECK(t->spell == 0);
    CHECK(t->injured == 0);
    CHECK(t->has_flags);
    CHECK((t->flags & (UWATER | ROOFED)) == 0);
}

TEST_CASE("view sync: how hurt the ground is: the odd combinations of the three bits are levels 1 to 4")
{
    struct Hurt {
        unsigned long long bits;
        unsigned level;
    };
    /* the three bits count 1, 2 and 4; an even count shows nothing, an odd one is level count / 2 + 1 */
    static const Hurt hurts[] = {{MF_GFX_INJURED, 1},
                                 {MF_GFX_INJURED | MF_GFX_INJURED1, 2},
                                 {MF_GFX_INJURED | MF_GFX_INJURED2, 3},
                                 {MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2, 4},
                                 {MF_GFX_INJURED1, 0},
                                 {MF_GFX_INJURED2, 0},
                                 {MF_GFX_INJURED1 | MF_GFX_INJURED2, 0}};

    for (const Hurt &h : hurts) {
        Rig rig;
        INFO("bits ", h.bits);
        world.map[(ARENA_X + 1) + ARENA_Y * MAPX].flags |= h.bits;
        std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 1, ARENA_Y);

        if (h.level) {
            REQUIRE(t);
            CHECK(t->injured == h.level);
        } else {
            const bool shown = t && t->injured != 0;
            CHECK_FALSE(shown);
        }
    }
}

TEST_CASE("view sync: a quest's mark over an NPC goes with the tile, and is gone when the quest is")
{
    Rig rig;
    Character npc = make_npc({.name = "Jamil", .x = ARENA_X + 2, .y = ARENA_Y});
    Quest q;

    q.number = 1;
    q.giver = q.ender = npc->temp;
    game().quests->book = QuestBook({q});
    std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(t);
    CHECK(t->has_ch_mark);
    CHECK(t->ch_mark == merc_QuestMark_QUEST_OFFERED);
    game().quests->book = {};
    t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(t);
    CHECK(t->has_ch_mark);
    CHECK(t->ch_mark == merc_QuestMark_QUEST_NONE);
}

TEST_CASE("view sync: what stands on a tile: the item's tint and alpha, the character's, its shadow and health")
{
    Rig rig;
    Item gem = make_item({.name = "gem", .flags = IF_USE, .sprite = 60, .x = ARENA_X + 2, .y = ARENA_Y});
    Character rat = make_npc({.name = "Rat", .hp = 200, .x = ARENA_X + 4, .y = ARENA_Y});

    gem->alpha = 128;
    gem->tint = 0x112233;
    rat->alpha = 64;
    rat->tint = 0x445566;
    rat->flags |= CF_NOSHADOW;
    rat->a_hp = 100 * 1000; /* half */
    const Messages m = rig.step();
    std::optional<merc_Tile> g = rig.tile(m, ARENA_X + 2, ARENA_Y), c = rig.tile(m, ARENA_X + 4, ARENA_Y);

    REQUIRE(g);
    CHECK(g->it_sprite == 60);
    CHECK(g->it_alpha == 128);
    CHECK(g->it_tint == 0x112233);
    REQUIRE(c);
    CHECK(c->ch_alpha == 64);
    CHECK(c->ch_tint == 0x445566);
    CHECK(c->has_ch_noshadow);
    CHECK(c->ch_noshadow);
    CHECK(c->ch_proz == 50); /* a_hp in thousandths over the total, in percent */
    CHECK(c->who.cn == (unsigned)rat.nr());
    CHECK(std::string(rat->name) == "Rat");
}

TEST_CASE("view sync: the light of an item and of a character is told, with its colour, and again when it changes")
{
    Rig rig;
    Item lamp = make_item({.name = "lamp", .flags = IF_USE, .sprite = 60, .x = ARENA_X + 2, .y = ARENA_Y});
    Character rat = make_npc({.name = "Rat", .hp = 200, .x = ARENA_X + 4, .y = ARENA_Y});

    lamp->sprite[1] = 61;
    lamp->light[1] = 90;
    lamp->light_colour = 0x9cff9c;
    rig.me->skill[SK_PERCEPT][ST_TOTAL] = 10; /* enough to see it as it is */
    std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);

    REQUIRE(t);
    CHECK_FALSE(t->has_it_light); /* it is not lit */
    lamp->active = 1;
    rat->light = 40;
    const Messages m = rig.step();
    std::optional<merc_Tile> l = rig.tile(m, ARENA_X + 2, ARENA_Y), c = rig.tile(m, ARENA_X + 4, ARENA_Y);

    REQUIRE(l);
    CHECK(l->it_light == 90);
    CHECK(l->it_light_colour == 0x9cff9c);
    REQUIRE(c);
    CHECK(c->ch_light == 40);
    rig.me->skill[SK_PERCEPT][ST_TOTAL] = 5; /* half blind: it looks half as bright */
    l = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(l);
    CHECK(l->it_light == 45);
    lamp->active = 0;
    l = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(l);
    CHECK(l->has_it_light);
    CHECK(l->it_light == 0);
}

TEST_CASE("view sync: the sky is told after the login, at every hour and when the moon is another")
{
    Rig rig;
    const auto sky = [&rig] {
        return body(rig.step(), merc_Envelope_sky_tag);
    };

    globals()->mdtime = 5 * SKY_HOUR + 100;
    globals()->mdday = 9;
    rig.ear.c.sky_sent = -1; /* somebody new */
    CHECK(sky());
    CHECK_FALSE(sky());
    globals()->mdtime = 6 * SKY_HOUR - 1;
    CHECK_FALSE(sky());
    globals()->mdtime = 6 * SKY_HOUR;
    std::optional<merc_Envelope> e = sky();
    REQUIRE(e);
    CHECK(e->body.sky.time == 6 * SKY_HOUR);
    CHECK(e->body.sky.moon == 10);
    globals()->mdday = 14; /* full */
    e = sky();
    REQUIRE(e);
    CHECK(e->body.sky.moon == 13);
    CHECK_FALSE(sky());
}

TEST_CASE("view sync: the character's values go out when they change, each with its own part of the status")
{
    Rig rig;

    rig.me->a_hp = 30 * 1000;
    rig.me->a_end = 20 * 1000;
    rig.me->a_mana = 10 * 1000;
    rig.me->dir = DX_UP;
    rig.me->points = 1234;
    rig.me->points_tot = 5678;
    rig.me->gold = 900;
    rig.me->armor = 7;
    rig.me->weapon = 8;
    rig.me->attack_cn = 55;
    rig.me.walk_to(501, 502);
    std::optional<merc_Status> s = status_of(rig.step());

    REQUIRE(s);
    CHECK(s->has_a_hp);
    CHECK(s->a_hp == 30);
    CHECK(s->a_end == 20);
    CHECK(s->a_mana == 10);
    CHECK(s->has_dir);
    CHECK(s->dir == DX_UP);
    REQUIRE(s->has_points);
    CHECK(s->points.points == 1234);
    CHECK(s->points.total == 5678);
    REQUIRE(s->has_wealth);
    CHECK(s->wealth.gold == 900);
    CHECK(s->wealth.armor == 7);
    CHECK(s->wealth.weapon == 8);
    REQUIRE(s->has_target);
    CHECK(s->target.attack_cn == 55);
    REQUIRE(s->target.has_walk);
    CHECK(s->target.walk.x == 501);
    CHECK(s->target.walk.y == 502);
    CHECK_FALSE(status_of(rig.step()).has_value()); /* nothing changed: no status */

    rig.me->a_hp = 31 * 1000; /* one change tells only itself */
    s = status_of(rig.step());
    REQUIRE(s);
    CHECK(s->has_a_hp);
    CHECK_FALSE(s->has_a_end);
    CHECK_FALSE(s->has_points);
    CHECK_FALSE(s->has_wealth);
    CHECK_FALSE(s->has_target);
}

TEST_CASE("view sync: a walk is told when it begins and when it is over, to the map's corner like to any other tile")
{
    Rig rig;

    rig.step();
    for (const auto &[x, y] : {std::pair{0, 0}, {0, 44}, {29, 44}}) {
        INFO("to ", x, ",", y);
        rig.me.walk_to(x, y);
        std::optional<merc_Status> s = status_of(rig.step());

        REQUIRE(s);
        REQUIRE(s->has_target);
        REQUIRE(s->target.has_walk);
        CHECK(s->target.walk.x == (unsigned)x);
        CHECK(s->target.walk.y == (unsigned)y);

        rig.me.stop_walking();
        s = status_of(rig.step());
        REQUIRE(s);
        REQUIRE(s->has_target);
        CHECK_FALSE(s->target.has_walk);
    }
}

TEST_CASE("view sync: an item's frame groups: 0, 1, 2-5, 6-7, 8-15 and 16-20 each stand alone, the rest singly")
{
    struct Frames {
        int from, to;
        bool told;
    };
    static const Frames changes[] = {{0, 1, true},    {1, 2, true},   {2, 5, false},  {5, 6, true},
                                     {6, 7, false},   {7, 8, true},   {8, 15, false}, {15, 16, true},
                                     {16, 20, false}, {20, 21, true}, {21, 22, true}, {22, 22, false}};

    Rig rig;
    Item lamp = make_item({.name = "lamp", .flags = IF_USE, .x = ARENA_X + 2, .y = ARENA_Y});

    for (const Frames &f : changes) {
        INFO("frame ", f.from, " to ", f.to);
        lamp->status[0] = (unsigned char)f.from;
        rig.step();
        lamp->status[0] = (unsigned char)f.to;
        std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);

        CHECK((t.has_value() && t->has_it_status) == f.told);
    }
}

TEST_CASE("view sync: tiles with much to tell go out in smaller batches that still fit a message")
{
    Rig rig;
    std::map<int, unsigned> painted;

    for (int k = 0; k < 60; k++) {
        const int dx = k % 13 - 6, mx = ARENA_X + dx, my = ARENA_Y + 3 + k / 13;
        struct map &tile = world.map[mx + my * MAPX];

        tile.sprite = (unsigned short)(3000 + dx);
        tile.light = 50;
        tile.zone = 9;
        tile.flags |= MF_GFX_TOMB1 * 3 | MF_GFX_DEATH1 * 2 | MF_GFX_SPELL1 * 77 | MF_UWATER;
        Item it = make_item({.name = "bauble", .flags = IF_USE, .sprite = 4000 + dx, .x = mx, .y = my});
        it->alpha = 100;
        it->tint = 0xabcdef;
        painted[rig.index_of(mx, my)] = (unsigned)(4000 + dx);
    }
    Messages m = rig.step();
    std::map<int, unsigned> got;
    unsigned heaviest = 0; /* the most tiles in a message that carries one of the painted ones */

    for (const merc_Envelope &e : m) {
        if (e.which_body == merc_Envelope_tiles_tag) {
            for (unsigned k = 0; k < e.body.tiles.tile_count; k++) {
                const merc_Tile &t = e.body.tiles.tile[k];

                if (t.has_it_sprite && painted.count((int)t.index)) {
                    heaviest = std::max(heaviest, (unsigned)e.body.tiles.tile_count);
                    CHECK(got.count((int)t.index) == 0);
                    got[(int)t.index] = t.it_sprite;
                    CHECK(t.it_tint == 0xabcdef);
                    CHECK(t.zone == 9);
                }
            }
        }
    }
    CHECK(heaviest < std::size(merc_Tiles{}.tile)); /* the payload limit, not the count, ended the batches */
    CHECK(got == painted);
}

TEST_CASE("view sync: beyond the map's edges the window shows empty ground")
{
    Rig rig({.x = 3, .y = 3});
    rig.me->flags |= CF_UPDATE;
    Messages m = rig.step();

    /* the fields above and left of the map: the first login told them */
    for (int y = -2; y <= 2; y++) {
        for (int x = -2; x <= 2; x++) {
            if (x >= 0 && y >= 0) {
                continue;
            }
            const int idx = rig.index_of(x, y);

            INFO("tile ", x, ",", y);
            CHECK(v(rig.ear.c.smap[idx].ba_sprite) == 0);
            CHECK(v(rig.ear.c.smap[idx].it_sprite) == 0);
            CHECK(v(rig.ear.c.smap[idx].ch_sprite) == 0);
        }
    }
}

TEST_CASE("view sync: a character with infravision sees dim tiles marked, others do not")
{
    Rig plain({.skill = 10});
    world.globals->dlight = 0;
    world.map[(ARENA_X + 1) + ARENA_Y * MAPX].light = 3;
    const int n = plain.index_of(ARENA_X + 1, ARENA_Y);

    plain.step();
    CHECK(plain.light(ARENA_X + 1, ARENA_Y) > 0); /* it was looked at: dim */
    CHECK((v(plain.ear.c.cmap[n].flags) & INFRARED) == 0);

    plain.me->flags |= CF_INFRARED;
    world.map[(ARENA_X + 1) + ARENA_Y * MAPX].light = 4; /* a change, so the tile is looked at again */
    std::optional<merc_Tile> p = plain.tile(plain.step(), ARENA_X + 1, ARENA_Y);

    REQUIRE(p);
    REQUIRE(p->has_flags);
    CHECK((p->flags & INFRARED) != 0);
}

TEST_CASE("view sync: a character on a tile: its sprite, or the one a spell gives it, and stunned or stoned flags")
{
    Rig rig;
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 2, .y = ARENA_Y});
    const int mx = ARENA_X + 2, my = ARENA_Y;

    rat->sprite = 321;
    std::optional<merc_Tile> t = rig.tile(rig.step(), mx, my);
    REQUIRE(t);
    REQUIRE(t->has_character);
    CHECK(t->character.sprite == 321);
    CHECK(t->has_flags);
    CHECK((t->flags & ISCHAR) != 0);
    CHECK((t->flags & STUNNED) == 0);

    rat->sprite_override = 654;
    rat->stunned = 1;
    t = rig.tile(rig.step(), mx, my);
    REQUIRE(t);
    CHECK(t->character.sprite == 654);
    CHECK((t->flags & STUNNED) != 0);
    CHECK((t->flags & STONED) == 0);

    rat->stunned = 0;
    rat->flags |= CF_STONED;
    t = rig.tile(rig.step(), mx, my);
    REQUIRE(t);
    CHECK((t->flags & (STUNNED | STONED)) == (STUNNED | STONED));
}

TEST_CASE("view sync: a character's slots are looked at when asked to or on its turn, one tick in sixteen")
{
    Rig rig; /* character 1: its turn is every tick whose number ends in 0001 */
    Item stone = make_item({.name = "stone", .sprite = 90, .carrier = rig.me});

    REQUIRE(stone);
    rig.step();
    int slot = -1;
    for (auto [n, it] : rig.me.inventory()) {
        slot = it.nr() == stone.nr() ? n : slot;
    }
    REQUIRE(slot >= 0);

    rig.me->item[slot] = 0;
    world.globals->ticker = 2; /* not its turn, and nothing asks */
    CHECK(slots_of(rig.step_plain(), merc_Slots_Kind_BACKPACK).empty());
    world.globals->ticker = 17; /* its turn: every sixteenth tick (17 & 15 == 1) */
    CHECK(slots_of(rig.step_plain(), merc_Slots_Kind_BACKPACK).count(slot) == 1);

    rig.me->item[slot] = stone.nr();
    world.globals->ticker = 4; /* asked to, not its turn */
    CHECK(slots_of(rig.step(), merc_Slots_Kind_BACKPACK).count(slot) == 1);
}

TEST_CASE("view sync: how bright a tile is told to be: sixteen levels at fixed thresholds")
{
    static const int above[] = {64, 52, 40, 32, 28, 24, 20, 16, 14, 12, 10, 8, 6, 4, 2};
    Rig rig({.skill = 10});
    const int mx = ARENA_X + 1, my = ARENA_Y;
    auto level_of = [&](int light) {
        world.map[mx + my * MAPX].light = light > 20 ? 1 : 200; /* first something else, so that the change is told */
        rig.step();
        world.map[mx + my * MAPX].light = (unsigned char)light;
        rig.step();

        INFO("light ", light);
        CHECK(rig.lights_told >= 1);
        return rig.light(mx, my);
    };

    world.globals->dlight = 0;
    for (int level = 0; level < 15; level++) { /* one above the threshold is its level, the threshold itself the next */
        CHECK(level_of(above[level] + 1) == level);
        CHECK(level_of(above[level]) == level + 1);
    }
    CHECK(level_of(1) == 15); /* the faintest, 1 and 2, is the dimmest level */
}

TEST_CASE("view sync: forgetting what every client was shown clears each one's window and origin")
{
    Rig rig;
    Connection &first = game().net.connection(1), &last = game().net.connection(MAXPLAYER - 1);

    first.smap[3].ba_sprite = 77;
    first.vx = 5;
    last.smap[3].ba_sprite = 88;
    last.vx = 6;
    game().view.clear_all();
    CHECK(v(first.smap[3].ba_sprite) == 0);
    CHECK(first.vx == 0);
    CHECK(v(last.smap[3].ba_sprite) == 0);
    CHECK(last.vx == 0);
}

TEST_CASE("view sync: speed-saving mode starts above 8000 load and ends below 6500, each announced once")
{
    Rig rig;
    auto announced = [&](const char *what) {
        std::string all;
        for (const merc_Envelope &e : rig.step()) {
            if (e.which_body == merc_Envelope_log_tag) {
                all += e.body.log.text;
            }
        }
        return all.find(what) != std::string::npos;
    };
    auto step_with = [&](int load, bool speedy) {
        world.globals->load_avg = load;
        world.globals->flags = speedy ? (world.globals->flags | GF_SPEEDY) : (world.globals->flags & ~GF_SPEEDY);
    };
    const char *entered = "Entered speed savings mode", *left = "Left speed savings mode";

    step_with(8000, true);
    game().view.update(rig.ear.c);
    CHECK_FALSE(announced(entered)); /* 8000 is not above 8000 */
    step_with(8001, true);
    game().view.update(rig.ear.c);
    CHECK(announced(entered));
    step_with(9000, true);
    game().view.update(rig.ear.c);
    CHECK_FALSE(announced(entered)); /* already in it: once */
    step_with(6500, true);
    game().view.update(rig.ear.c);
    CHECK_FALSE(announced(left)); /* 6500 is not below 6500 */
    step_with(6499, true);
    game().view.update(rig.ear.c);
    CHECK(announced(left));
    step_with(6000, true);
    game().view.update(rig.ear.c);
    CHECK_FALSE(announced(left)); /* out of it: once */

    step_with(8001, true);
    game().view.update(rig.ear.c);
    CHECK(announced(entered));
    step_with(8001, false); /* the switch off ends it, whatever the load */
    game().view.update(rig.ear.c);
    CHECK(announced(left));
    step_with(8001, false);
    game().view.update(rig.ear.c);
    CHECK_FALSE(announced(entered)); /* the switch is off: it does not start */
}

TEST_CASE("view sync: the corner tile and the tiles beyond the map's right edge")
{
    {
        Rig rig({.x = 2, .y = 2});

        CHECK(v(rig.ear.c.smap[rig.index_of(0, 0)].ba_sprite) == PLAIN_GROUND); /* the map's first tile is a tile */
    }
    {
        Rig rig({.x = MAPX - 3, .y = ARENA_Y});

        for (int x = MAPX; x < MAPX + 3; x++) {
            INFO("beyond the edge: ", x);
            CHECK(v(rig.ear.c.smap[rig.index_of(x, ARENA_Y)].ba_sprite) == 0);
        }
        CHECK(v(rig.ear.c.smap[rig.index_of(MAPX - 1, ARENA_Y)].ba_sprite) == PLAIN_GROUND);
    }
}

TEST_CASE("view sync: when a character leaves a tile its opacity and tint go from the tile")
{
    Rig rig;
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 2, .y = ARENA_Y});

    rat->alpha = 64;
    rat->tint = 0x123456;
    std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(t);
    CHECK(t->ch_alpha == 64);

    world.map[(ARENA_X + 2) + ARENA_Y * MAPX].ch = 0;
    rat->x = rat->tox = ARENA_X + 20;
    t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(t);
    REQUIRE(t->has_ch_alpha);
    CHECK(t->ch_alpha == 0);
    CHECK(t->has_ch_tint);
    CHECK(t->ch_tint == 0);
}

TEST_CASE("view sync: when a character leaves a tile, the tile is told to have none")
{
    Rig rig;
    Character rat = make_npc({.name = "Rat", .hp = 100, .x = ARENA_X + 2, .y = ARENA_Y});

    rat->status = 24;
    rat->status2 = 5;
    rat->speed = 9;
    rat->a_hp = 50 * 1000;
    std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(t);
    REQUIRE(t->has_who);
    CHECK(t->who.cn == (unsigned)rat.nr());
    CHECK(t->who.id != 0);
    CHECK(t->who.speed == 9);
    CHECK(t->character.status2 == 5);
    CHECK(t->ch_proz == 50);

    world.map[(ARENA_X + 2) + ARENA_Y * MAPX].ch = 0;
    rat->x = rat->tox = ARENA_X + 20;
    t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(t);
    REQUIRE(t->has_character);
    CHECK(t->character.sprite == 0);
    CHECK(t->character.status == 0);
    CHECK(t->character.status2 == 0);
    REQUIRE(t->has_who);
    CHECK(t->who.cn == 0);
    CHECK(t->who.id == 0);
    CHECK(t->who.speed == 0);
    REQUIRE(t->has_ch_proz);
    CHECK(t->ch_proz == 0);
}

TEST_CASE("view sync: a table, what decorates it and the item on it are told together, each with its place")
{
    Rig rig;
    const int x = ARENA_X + 2, y = ARENA_Y;
    Tile table = Tile::at(x, y);

    make_item({.name = "potion", .flags = IF_USE | IF_LOOK, .sprite = 60, .x = x, .y = y});
    table->fsprite = 1242;
    table->flags |= MF_MOVEBLOCK | MF_SURFACE;
    table->decor = 40000; /* past what a short holds */
    table->decor_x = -5;
    table->decor_y = -18;
    table->item_x = 3;
    table->item_y = -20;
    std::optional<merc_Tile> t = rig.tile(rig.step(), x, y);

    REQUIRE(t);
    CHECK(t->fg_sprite == 1242);
    CHECK(t->decor.sprite == 40000);
    CHECK(t->decor.x == -5);
    CHECK(t->decor.y == -18);
    CHECK(t->it_sprite == 60);
    CHECK(t->item_x == 3);
    CHECK(t->item_y == -20);
    CHECK((t->flags & (ISITEM | ISUSABLE | ISSURFACE | ISWALL)) == (ISITEM | ISUSABLE | ISSURFACE));

    table->decor_x = 6; /* moved: the whole decoration is told again */
    t = rig.tile(rig.step(), x, y);
    REQUIRE(t);
    REQUIRE(t->has_decor);
    CHECK(t->decor.sprite == 40000);
    CHECK(t->decor.x == 6);
    CHECK_FALSE(t->has_fg_sprite);

    table->it = 0; /* taken: the table keeps its height for the next one */
    table->decor = 0;
    t = rig.tile(rig.step(), x, y);
    REQUIRE(t);
    REQUIRE(t->has_it_sprite);
    CHECK(t->it_sprite == 0);
    CHECK_FALSE(t->has_item_y);
    REQUIRE(t->has_decor);
    CHECK(t->decor.sprite == 0);
    CHECK(t->decor.x == 0);
    CHECK((t->flags & (ISITEM | ISSURFACE)) == ISSURFACE);
}

TEST_CASE("view sync: at a table he reaches out to take or put something, on the ground he bends down")
{
    for (const bool table : {true, false}) {
        for (const int action : {ACT_PICKUP, ACT_DROP, ACT_GIVE}) {
            Rig rig;
            const int x = ARENA_X + 2, y = ARENA_Y;
            Character other = make_npc({.name = "Taker", .x = x, .y = y});

            INFO("table ", table, " action ", action);
            Tile::at(x + 1, y)->flags |= table ? MF_MOVEBLOCK | MF_SURFACE : 0;
            other->dir = DX_RIGHT;
            other->status = misc_motion(DX_RIGHT)->first();
            other->status2 = (short)action;
            const std::optional<merc_Tile> t = rig.tile(rig.step(), x, y);

            REQUIRE(t);
            REQUIRE(t->has_character);
            CHECK(t->character.status2 == (table && action != ACT_GIVE ? ACT_USE : action));
            CHECK(other->status2 == action); /* what he does stays what it is */
        }
    }
}

TEST_CASE("view sync: a table is out of reach when nobody can stand north, south, east or west of it")
{
    const int x = ARENA_X + 3, y = ARENA_Y;
    const int sides[][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};

    for (int open = -1; open < 4; open++) { /* none of the four, then each alone */
        Rig rig;
        Tile table = Tile::at(x, y);

        INFO("open side ", open);
        table->fsprite = 1242;
        table->flags |= MF_MOVEBLOCK | MF_SURFACE;
        for (int i = 0; i < 4; i++) {
            if (i != open) {
                Tile::at(x + sides[i][0], y + sides[i][1])->flags |= MF_MOVEBLOCK;
            }
        }
        std::optional<merc_Tile> t = rig.tile(rig.step(), x, y);

        REQUIRE(t);
        CHECK((t->flags & ISSURFACE) != 0);
        CHECK(((t->flags & ISNOREACH) != 0) == (open < 0));
    }
}

TEST_CASE("view sync: what blocks the sight is a wall to Hide, and nobody sees the hidden thing inside one")
{
    for (const bool wall : {true, false}) {
        Rig rig;
        const int x = ARENA_X + 2, y = ARENA_Y;
        Item trap = make_item({.name = "trap", .flags = IF_HIDDEN | IF_LOOK, .sprite = 773, .x = x, .y = y});

        INFO("wall ", wall);
        trap->data[9] = 0; /* no skill is needed to find it */
        rig.me->skill[SK_PERCEPT][ST_TOTAL] = 200;
        Tile::at(x, y)->fsprite = 556;
        Tile::at(x, y)->flags |= wall ? MF_SIGHTBLOCK : 0;
        std::optional<merc_Tile> t = rig.tile(rig.step(), x, y);

        REQUIRE(t);
        CHECK(t->fg_sprite == 556);
        CHECK(((t->flags & ISWALL) != 0) == wall);
        CHECK((t->it_sprite == 773) == !wall);
    }
}

TEST_CASE("view sync: when an item leaves a tile, the tile is told to have none")
{
    Rig rig;
    make_item({.name = "gem", .flags = IF_USE, .sprite = 60, .status = 3, .x = ARENA_X + 2, .y = ARENA_Y});

    std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(t);
    CHECK(t->it_sprite == 60);
    world.map[(ARENA_X + 2) + ARENA_Y * MAPX].it = 0;
    t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
    REQUIRE(t);
    REQUIRE(t->has_it_sprite);
    CHECK(t->it_sprite == 0);
    REQUIRE(t->has_it_status);
    CHECK(t->it_status == 0);
}

TEST_CASE("view sync: a character sees itself, health in percent, and no health bar for 0 maximum")
{
    Rig rig({.hp = 80});
    Character husk = make_npc({.name = "Husk", .hp = 0, .x = ARENA_X + 3, .y = ARENA_Y});

    husk->hp[ST_TOTAL] = 0; /* values are worked out from the bare ones: this one has none at all */
    rig.me->a_hp = 20 * 1000;
    const Messages m = rig.step();
    std::optional<merc_Tile> self = rig.tile(m, ARENA_X, ARENA_Y), other = rig.tile(m, ARENA_X + 3, ARENA_Y);

    REQUIRE(self);
    CHECK(v(rig.ear.c.smap[rig.index_of(ARENA_X, ARENA_Y)].ch_nr) == rig.me.nr());
    CHECK(self->ch_proz == 25);
    REQUIRE(other);
    CHECK(other->who.cn == (unsigned)husk.nr());
    CHECK(other->ch_proz == 0);
}

TEST_CASE("view sync: for one who stands still the ground gets darker with the day and brighter with better eyes")
{
    Rig r;
    r.me->skill[SK_PERCEPT][ST_TOTAL] = 5;
    globals()->dlight = 200;
    r.step();
    r.step();
    REQUIRE(r.lights_told == 0); /* nothing changes: nothing is told */
    const int day = r.light(r.me->x + 4, r.me->y);

    globals()->dlight = 40;
    r.step();
    const int dusk = r.light(r.me->x + 4, r.me->y);
    CHECK(dusk > day); /* 0 = full light */
    r.me->skill[SK_PERCEPT][ST_TOTAL] = 10;
    r.step();
    CHECK(r.light(r.me->x + 4, r.me->y) < dusk);
}

TEST_CASE("view sync: brightness goes out in runs: the tiles between that have the same level do not end one")
{
    Rig r;
    globals()->dlight = 0;
    const int x = ARENA_X - 6, y = ARENA_Y + 2;
    auto set = [&](int from, int to, int light) {
        for (int mx = x + from; mx <= x + to; mx++) {
            world.map[XY2M(mx, y)].light = (unsigned char)light;
        }
    };
    auto runs = [&](const Messages &m) {
        const auto e = body(m, merc_Envelope_tile_lights_tag);
        return e ? (int)e->body.tile_lights.run_count / 3 : 0;
    };
    set(0, 9, 30);
    r.step();
    const int lit = r.light(x, y);

    set(3, 4, 90);
    CHECK(runs(r.step()) == 1);
    CHECK(r.lights_told == 2);
    CHECK(r.light(x + 3, y) < lit);
    CHECK(r.light(x + 5, y) == lit);
    /* 2 to 6 become as bright as 3 and 4 are: one run over all five */
    set(2, 6, 90);
    CHECK(runs(r.step()) == 1);
    CHECK(r.lights_told == 5);
    /* two that lie apart, with another level between */
    set(2, 6, 30);
    r.step();
    set(0, 0, 90);
    set(9, 9, 90);
    CHECK(runs(r.step()) == 2);
    CHECK(r.lights_told == 2);
    CHECK(r.light(x, y) == r.light(x + 9, y));
    CHECK(r.light(x + 1, y) == lit);
}

TEST_CASE("view sync: a chequered ground has more runs of light than one message holds, and all arrive")
{
    Rig r;
    globals()->dlight = 0;
    for (int dy = -12; dy <= 12; dy++) {
        for (int dx = -12; dx <= 12; dx++) {
            world.map[XY2M(ARENA_X + dx, ARENA_Y + dy)].light = (dx + dy) & 1 ? 200 : 30;
        }
    }
    CHECK(count(r.step(), merc_Envelope_tile_lights_tag) > 1);
    for (int dy = -12; dy <= 12; dy++) {
        for (int dx = -12; dx <= 12; dx++) {
            CHECK(r.light(ARENA_X + dx, ARENA_Y + dy) == r.light(ARENA_X + ((dx + dy) & 1 ? 1 : 0), ARENA_Y));
        }
    }
    CHECK(r.light(ARENA_X, ARENA_Y) != r.light(ARENA_X + 1, ARENA_Y));
}

TEST_CASE("view sync: a door that opens far off shows what is behind it to one who stands still")
{
    Rig r;
    const int x = r.me->x + 21, y = r.me->y;

    r.me->skill[SK_PERCEPT][ST_TOTAL] = 10;
    globals()->dlight = 255;
    for (int dy = -28; dy <= 28; dy++) {
        Tile::at(x, y + dy)->flags = MF_SIGHTBLOCK;
    }
    Tile::at(x + 2, y)->fsprite = 77;
    game().visibility.reset_go(r.me->x, r.me->y);
    r.step();
    CHECK((int)r.ear.c.smap[r.index_of(x + 2, y)].fg_sprite == 0);

    Tile::at(x, y)->flags = 0;
    game().visibility.reset_go(x, y);
    r.step();
    CHECK((int)r.ear.c.smap[r.index_of(x + 2, y)].fg_sprite == 77);
}

TEST_CASE("view sync: in the dark a character still sees its own tile and nothing around it")
{
    Rig rig;

    world.globals->dlight = 0;
    rig.me->flags |= CF_UPDATE;
    game().view.clear_all();
    rig.step();
    CHECK(v(rig.ear.c.smap[rig.index_of(ARENA_X, ARENA_Y)].ba_sprite) == PLAIN_GROUND);
    CHECK(v(rig.ear.c.smap[rig.index_of(ARENA_X + 2, ARENA_Y)].ba_sprite) == 0);
    CHECK(v(rig.ear.c.smap[rig.index_of(ARENA_X, ARENA_Y + 2)].ba_sprite) == 0);
}

TEST_CASE("view sync: what an item on the ground says of itself: warm, worth a look, usable")
{
    struct Row {
        unsigned long long flags;
        bool active;
        int light_off, light_on;
        unsigned must, must_not;
    };
    static const Row kinds[] = {
            {IF_USE, false, 0, 0, ISUSABLE, WARM | ISITEM},            /* a fixture one uses */
            {IF_USE | IF_TAKE, false, 0, 0, 0, ISUSABLE | ISITEM},     /* what one takes is not "usable" */
            {IF_TAKE, false, 0, 0, 0, ISUSABLE | ISITEM | WARM},       /* a plain thing */
            {IF_USESPECIAL, false, 0, 0, ISUSABLE, ISITEM},            /* a special use counts too */
            {IF_LOOK | IF_TAKE, false, 0, 0, ISITEM, ISUSABLE},        /* one look flag is enough */
            {IF_LOOKSPECIAL | IF_TAKE, false, 0, 0, ISITEM, ISUSABLE}, /* the other too */
            {IF_USE, false, 40, 0, WARM, 0},                           /* lit when off */
            {IF_USE, false, 0, 40, 0, WARM},                           /* its lit state is not its off state */
            {IF_USE, true, 0, 40, WARM, 0},                            /* lit when on */
            {IF_USE, true, 40, 0, 0, WARM},                            /* and its off light is not its on light */
    };

    for (const Row &k : kinds) {
        Rig rig;
        INFO("flags ", k.flags, " active ", k.active, " light ", k.light_off, "/", k.light_on);
        Item it = make_item({.name = "thing", .flags = k.flags, .x = ARENA_X + 2, .y = ARENA_Y});

        it->light[0] = (unsigned short)k.light_off;
        it->light[1] = (unsigned short)k.light_on;
        it->active = k.active ? 100 : 0;
        std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);

        REQUIRE(t);
        const unsigned flags = t->has_flags ? t->flags : 0;

        CHECK((flags & k.must) == k.must);
        CHECK((flags & k.must_not) == 0u);
    }
}

TEST_CASE("view sync: an item's opacity and tint are told with its picture, never without one")
{
    {
        Rig rig;
        Item it = make_item({.name = "ghost", .flags = IF_USE, .sprite = 1, .x = ARENA_X + 2, .y = ARENA_Y});

        it->alpha = 90;
        std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
        REQUIRE(t);
        CHECK(t->it_alpha == 90); /* the picture number 1 is a picture */
    }
    {
        Rig rig;
        Item it = make_item({.name = "ghost", .flags = IF_USE, .sprite = 0, .x = ARENA_X + 2, .y = ARENA_Y});

        it->alpha = 90;
        it->tint = 0xffffff;
        std::optional<merc_Tile> t = rig.tile(rig.step(), ARENA_X + 2, ARENA_Y);
        const bool drawn = t && (t->it_alpha != 0 || t->it_tint != 0);
        CHECK_FALSE(drawn);
    }
}

TEST_CASE(
        "view sync: under heavy load the window is drawn smaller: three rows at the top and three columns at the right "
        "stay unfilled")
{
    Rig rig;
    const int top = rig.index_of(ARENA_X, ARENA_Y - TILEY / 2); /* the window's first row */
    const int inner = rig.index_of(ARENA_X, ARENA_Y - TILEY / 2 + 10);
    const int right = rig.index_of(ARENA_X + TILEX / 2 - 1, ARENA_Y); /* and its last column */

    CHECK(v(rig.ear.c.smap[top].ba_sprite) == PLAIN_GROUND);
    CHECK(v(rig.ear.c.smap[right].ba_sprite) == PLAIN_GROUND);
    world.globals->flags |= GF_SPEEDY;
    world.globals->load_avg = 9000;
    game().view.update(rig.ear.c); /* enters the mode: everything is forgotten and drawn again, smaller */
    CHECK(v(rig.ear.c.smap[top].ba_sprite) == 0);
    CHECK(v(rig.ear.c.smap[right].ba_sprite) == 0);
    CHECK(v(rig.ear.c.smap[right - 2].ba_sprite) == 0);
    CHECK(v(rig.ear.c.smap[right - 3].ba_sprite) == PLAIN_GROUND);
    CHECK(v(rig.ear.c.smap[rig.index_of(ARENA_X - TILEX / 2, ARENA_Y)].ba_sprite) == PLAIN_GROUND);
    CHECK(v(rig.ear.c.smap[inner].ba_sprite) == PLAIN_GROUND);

    world.globals->load_avg = 5000;
    game().view.update(rig.ear.c); /* leaves it: a full redraw reaches the top again */
    rig.ear.c.vx = -1;
    game().view.update(rig.ear.c);
    CHECK(v(rig.ear.c.smap[top].ba_sprite) == PLAIN_GROUND);
}
