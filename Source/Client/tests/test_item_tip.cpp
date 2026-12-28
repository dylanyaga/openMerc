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
 * The item tooltip (game/item_tip.cpp, item_tip_view.cpp): when the mouse has
 * rested long enough the server is asked once, the answer is remembered and
 * shown, a change makes it ask again while the old text stays, and the box's
 * text and place for a given answer.
 */
#include "doctest.h"
#include "game_scene.h"
#include "Common/envelope.h"
#include "game/draw_list.h"
#include "game/iso.h"
#include "game/item_tip.h"
#include "net/commands.h"
#include "net/server_packets.h"

namespace {

struct ClockPlatform : NullPlatform {
    unsigned int now = 0;
    unsigned int ticks_ms(void) override
    {
        return now;
    }
};

struct TipScene {
    ClockPlatform clock;
    Platform *old = app().platform;
    WithSocket net;
    WithRenderer rr;

    TipScene()
    {
        app().platform = &clock;
        client().item_tip = ItemTip{};
        fresh_world();
        client().input = InputState{};
        client().layout.canvas_w = 800;
        client().layout.canvas_h = 600;
    }
    ~TipScene()
    {
        app().platform = old;
        client().item_tip = ItemTip{};
    }
    /* the Describe messages sent since the last call */
    std::vector<merc_Describe> asked()
    {
        std::vector<merc_Describe> out;

        for (const merc_Envelope &e : net.messages()) {
            if (e.which_body == merc_Envelope_describe_tag) {
                out.push_back(e.body.describe);
            }
        }
        return out;
    }
};

TipTarget backpack(int slot, unsigned sprite = 700)
{
    TipTarget t;

    t.place = merc_Describe_Place_BACKPACK;
    t.slot = slot;
    t.sprite = sprite;
    return t;
}

/* an answer with a sword's two rows */
merc_ItemInfo answer(unsigned request, bool found = true)
{
    merc_ItemInfo i = merc_ItemInfo_init_zero;

    i.request = request;
    i.found = found;
    if (found) {
        strcpy(i.name, "Bronze Sword");
        strcpy(i.description, "A short sword of bronze, the kind a guard carries. It is well balanced.");
        strcpy(i.condition, "It's in perfect condition.");
        i.compare_with_count = 1;
        strcpy(i.compare_with[0], "Steel Axe");
        i.row_count = 2;
        strcpy(i.row[0].label, "Strength");
        i.row[0].required = 20;
        i.row[0].unmet = true;
        i.row[0].diff_count = 1;
        strcpy(i.row[1].label, "Weapon");
        i.row[1].modifier = 12;
        i.row[1].diff_count = 1;
        i.row[1].diff[0] = -3;
    }
    return i;
}

} // namespace

TEST_CASE("item tip: the server is asked once, after the mouse has rested")
{
    TipScene s;
    TipTarget t = backpack(3);

    client().item_tip.hover(t, 1000);
    client().item_tip.hover(t, 1000 + ItemTip::send_after - 1);
    CHECK(s.asked().empty());
    client().item_tip.hover(t, 1000 + ItemTip::send_after);
    std::vector<merc_Describe> q = s.asked();
    REQUIRE(q.size() == 1);
    CHECK(sent_value(q[0].place) == merc_Describe_Place_BACKPACK);
    CHECK(q[0].slot == 3);
    CHECK(q[0].request == 1);
    client().item_tip.hover(t, 1000 + 5 * ItemTip::send_after); /* the answer is awaited */
    CHECK(s.asked().empty());

    CHECK(client().item_tip.shown(1000 + 5 * ItemTip::send_after) == nullptr);
    client().item_tip.received(answer(1));
    CHECK(client().item_tip.shown(1000 + ItemTip::show_after - 1) == nullptr); /* not rested long enough */
    const TipText *text = client().item_tip.shown(1000 + ItemTip::show_after);
    REQUIRE(text);
    CHECK(text->name == "Bronze Sword");
    CHECK(text->rows.size() == 2);
    CHECK(text->rows[1].diff[0] == -3);

    client().item_tip.hover(t, 1000 + 2000); /* remembered: no second question */
    CHECK(s.asked().empty());
}

TEST_CASE("item tip: another item starts the wait again; an answer to an old question is dropped")
{
    TipScene s;

    client().item_tip.hover(backpack(3), 0);
    client().item_tip.hover(backpack(3), 200);
    REQUIRE(s.asked().size() == 1);
    client().item_tip.hover(backpack(4), 300); /* moved on to the next slot */
    CHECK(s.asked().empty());
    client().item_tip.hover(backpack(4), 300 + ItemTip::send_after);
    std::vector<merc_Describe> q = s.asked();
    REQUIRE(q.size() == 1);
    CHECK(q[0].slot == 4);
    CHECK(q[0].request == 2);

    client().item_tip.received(answer(1)); /* to the first question */
    CHECK(client().item_tip.shown(5000) == nullptr);
    client().item_tip.received(answer(2));
    CHECK(client().item_tip.shown(5000) != nullptr);

    client().item_tip.hover(TipTarget(), 5100); /* off the item: nothing shown */
    CHECK(client().item_tip.shown(9000) == nullptr);
}

TEST_CASE("item tip: after a change the old text stays and the question is asked again")
{
    TipScene s;
    TipTarget t = backpack(1);

    client().item_tip.hover(t, 0);
    client().item_tip.hover(t, 200);
    s.asked();
    client().item_tip.received(answer(1));
    REQUIRE(client().item_tip.shown(1000));

    client().item_tip.forget();
    CHECK(client().item_tip.shown(1000) != nullptr); /* no flicker */
    client().item_tip.hover(t, 1100);
    std::vector<merc_Describe> q = s.asked();
    REQUIRE(q.size() == 1);
    CHECK(q[0].request == 2);

    client().item_tip.forget(); /* changed again while that was out: its answer is dropped */
    client().item_tip.received(answer(2));
    client().item_tip.hover(t, 1200);
    q = s.asked();
    REQUIRE(q.size() == 1);
    CHECK(q[0].request == 3);
    client().item_tip.received(answer(3));
    client().item_tip.hover(t, 1300);
    CHECK(s.asked().empty());
}

TEST_CASE("item tip: the question is asked again when the server tells of other stats, things or a shop's contents")
{
    for (const pb_size_t what : {merc_Envelope_stats_tag, merc_Envelope_slots_tag, merc_Envelope_hand_tag,
                                 merc_Envelope_look_slots_tag, merc_Envelope_wind_tag}) {
        CAPTURE(what);
        TipScene s;
        const TipTarget t = backpack(1);
        merc_Envelope e = merc_Envelope_init_zero;
        unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];

        client().item_tip.hover(t, 0);
        client().item_tip.hover(t, 200);
        client().item_tip.received(answer(1));
        client().item_tip.hover(t, 300);
        s.asked();
        e.which_body = what;
        REQUIRE(envelope_encode(e, SV_PROTO, buf, sizeof buf));
        sv_cmd(buf);
        client().item_tip.hover(t, 1100);
        CHECK(s.asked().size() == (what == merc_Envelope_wind_tag ? 0u : 1u)); /* the wind changes no item */
    }
}

TEST_CASE("item tip: nothing found shows nothing, and is asked again after a while: he may see it by then")
{
    TipScene s;
    TipTarget t = backpack(2);

    client().item_tip.hover(t, 0);
    client().item_tip.hover(t, 200);
    s.asked();
    client().item_tip.received(answer(1, false));
    CHECK(client().item_tip.shown(5000) == nullptr);
    client().item_tip.hover(t, 200 + ItemTip::ask_again - 1);
    CHECK(s.asked().empty());
    client().item_tip.hover(t, 200 + ItemTip::ask_again);
    CHECK(s.asked().size() == 1);
    client().item_tip.received(answer(2));
    CHECK(client().item_tip.shown(5000));
}

TEST_CASE("item tip: a question that gets no answer is asked again")
{
    TipScene s;
    TipTarget t = backpack(2);

    client().item_tip.hover(t, 0);
    client().item_tip.hover(t, 200);
    CHECK(s.asked().size() == 1);
    client().item_tip.hover(t, 200 + ItemTip::ask_again - 1);
    CHECK(s.asked().empty());
    client().item_tip.hover(t, 200 + ItemTip::ask_again);
    CHECK(s.asked().size() == 1);
}

TEST_CASE("item tip: what the highlight means")
{
    TipScene s;
    client().world.pl.item[3] = 555;
    client().world.pl.worn[9] = 600;
    client().world.show_shop = 1;
    client().world.shop.nr = 0x8000 | 12;
    client().world.shop.item[7] = 800;

    client().input.hightlight = HL_BACKPACK;
    client().input.hightlight_sub = 3;
    TipTarget t = tip_target();
    CHECK(t.place == merc_Describe_Place_BACKPACK);
    CHECK(t.slot == 3);
    CHECK(t.sprite == 555);
    client().input.hightlight_sub = 4; /* an empty slot */
    CHECK(!tip_target().valid());
    client().input.hightlight_sub = MAXINV;
    CHECK(!tip_target().valid());

    client().input.hightlight = HL_EQUIPMENT;
    client().input.hightlight_sub = 9;
    t = tip_target();
    CHECK(t.place == merc_Describe_Place_WORN);
    CHECK(t.slot == 9);
    client().input.hightlight_sub = 8;
    CHECK(!tip_target().valid());

    client().input.hightlight = HL_SHOP;
    client().input.hightlight_sub = 7;
    t = tip_target();
    CHECK(t.place == merc_Describe_Place_TRADE);
    CHECK(t.cn == 12);
    CHECK(t.depot);
    CHECK(t.slot == 7);
    client().world.show_shop = 0;
    CHECK(!tip_target().valid());

    client().input.hightlight = HL_BUTTONBOX;
    CHECK(!tip_target().valid());
}

TEST_CASE("item tip: a thing on the ground is asked for by its place, but not by a god who builds")
{
    GameScene s;
    Pictures pictures;
    int x, y;
    cmap &there = s.tile(TILEX / 2 + 3, TILEY / 2);

    there.it_sprite = 900;
    there.obj1 = Pictures::WALL; /* what it looks like in this tick */
    there.flags = ISITEM;
    s.point_of(TILEX / 2 + 3, TILEY / 2, &x, &y);
    client().input.mx = x;
    client().input.my = y;
    client().input.hightlight = HL_MAP;
    client().screen.xoff = WORLD_XOFF;
    gather_world(client().screen.draw_list, 1);
    const TipTarget t = tip_target();
    CHECK(t.place == merc_Describe_Place_GROUND);
    CHECK(t.x == there.x);
    CHECK(t.y == there.y);
    CHECK(t.sprite == 900);
}

TEST_CASE("item tip: the box lists the name, the wrapped description and the table")
{
    TipScene s;
    TipText text;
    merc_ItemInfo i = answer(1);

    client().item_tip.hover(backpack(1), 0);
    client().item_tip.hover(backpack(1), 200);
    client().item_tip.received(i);
    text = *client().item_tip.shown(1000);

    TipLayout box = tip_layout(text, 100, 100, 800, 600);
    auto has = [&](const std::string &line, int font) {
        for (const TipOp &op : box.ops) {
            if (op.text == line && op.font == font) {
                return true;
            }
        }
        return false;
    };
    CHECK(has("Bronze Sword", 1));
    CHECK(has("A short sword of bronze, the kind a guard", 3)); /* 44 characters at most */
    CHECK(has("carries. It is well balanced.", 3));
    CHECK(has("It's in perfect condition.", 2));
    CHECK(has("Required", 3));
    CHECK(has("Modifier", 3));
    CHECK(has("+/-", 3));
    CHECK(!has("Active", 3)); /* nothing is active: no column */
    CHECK(has("20", 0));      /* a requirement the player misses is red */
    CHECK(has("+12", 2));
    CHECK(has("-3", 0));
    CHECK(has("+/- against Steel Axe", 3));
    CHECK(box.w > 0);
    CHECK(box.x == 116);
    for (const TipOp &op : box.ops) {
        CHECK(op.x >= box.x);
        CHECK(op.x + (int)op.text.size() * 6 <= box.x + box.w);
        CHECK(op.y >= box.y);
        CHECK(op.y + 11 <= box.y + box.h + 2);
    }
}

TEST_CASE("item tip: two ring columns, an active column, and the box stays on the canvas")
{
    TipText text;
    TipRow r;

    text.found = true;
    text.name = "Ring";
    text.compare_with = {"Gold Ring", ""};
    r.label = "Braveness";
    r.modifier = 4;
    r.active = 2;
    r.diff[0] = 4;
    r.diff[1] = 0;
    text.rows.push_back(r);

    TipLayout box = tip_layout(text, 790, 590, 800, 600);
    auto has = [&](const std::string &s) {
        for (const TipOp &op : box.ops) {
            if (op.text == s) {
                return true;
            }
        }
        return false;
    };
    CHECK(has("Active"));
    CHECK(has("+/-L"));
    CHECK(has("+/-R"));
    CHECK(has("+/-L against Gold Ring"));
    CHECK(has("+/-R against nothing"));
    CHECK(has("0"));
    CHECK(box.x >= 0);
    CHECK(box.y >= 0);
    CHECK(box.x + box.w <= 800);
    CHECK(box.y + box.h <= 600);
    CHECK(box.x + box.w <= 790); /* put to the left of the mouse */
    CHECK(box.y + box.h <= 590); /* and above it */
}

TEST_CASE("item tip: drawn only once it is shown")
{
    TipScene s;
    TipTarget t = backpack(1);

    client().input.mx = client().input.my = 50;
    client().item_tip.hover(t, 0);
    client().item_tip.hover(t, 200);
    client().item_tip.received(answer(1));
    s.clock.now = 200;
    draw_item_tip();
    CHECK(s.rr.texts.empty());
    CHECK(s.rr.stones.empty());
    s.clock.now = ItemTip::show_after;
    draw_item_tip();
    REQUIRE(s.rr.stones.size() == 1); /* the navy stone, framed by the four gold lines */
    CHECK(s.rr.stones[0][0] == (int)Stone::Navy);
    CHECK(s.rr.borders.size() == 4);
    CHECK(!s.rr.texts.empty());
}
