/**************************************************************************

This file is part of 'Mercenaries of Astonia v2'
Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
All rights reserved.

openMerc, the 2026 modernization: Dylan Yaga.
If you use this version, please credit both: "based on the Mercenaries
of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The builders of fixture.h: a blank world, and characters and items made through the game's own creation. */
#include "testutil.h"

#include <string.h>

#include <algorithm>

#include "core/server.h"
#include "app/game.h"
#include "game/quests/quests.h"
#include "fixture.h"
#include "world_rules.h"

#include "core/world.h"
#include "core/helper.h"
#include "Common/envelope.h"

BlankWorld::BlankWorld() : cwd((fs::create_directories(dir.path / ".save"), dir.path))
{
    REQUIRE(world.create(PLAIN_GROUND));
    globals()->dlight = 255;
    globals()->ticker = 1;
    game().item_pool.init();
    game().pathfinder.init();
    game().visibility.init();
    game().areas = {};
    *game().quests = {};
    game().sprites = {};
    for (size_t n = 0; n < std::size(PICTURE_NAMES); n++) { /* those the code names, under numbers of the tests' own */
        game().sprites.add(60000 + (int)n, PICTURE_NAMES[n]);
    }
}

BlankWorld::~BlankWorld()
{
    world.close();
}

SavedWorld::SavedWorld()
{
    make_npc({.name = "Bob"});
    make_player({.name = "Ann", .x = ARENA_X + 1})->used = USE_NONACTIVE;
    make_world_db();
}

namespace {

void write_char_template(struct character &t, const CharSpec &s)
{
    t = {};
    t.used = USE_ACTIVE;
    copy_text(t.name, s.name);
    copy_text(t.reference, s.name);
    copy_text(t.description, "A test character.");
    t.kindred = (int)s.kindred;
    t.flags = s.flags;
    t.alignment = (short)s.alignment;
    t.sprite = 1;
    for (int a = 0; a < MAXATTRIB; a++) {
        t.attrib[a][ST_BARE] = (unsigned char)s.attrib;
    }
    for (int k = 0; k < MAXSKILL; k++) {
        t.skill[k][ST_BARE] = (unsigned char)s.skill;
    }
    t.hp[ST_BARE] = (unsigned short)s.hp;
    t.end[ST_BARE] = (unsigned short)s.end;
    t.mana[ST_BARE] = (unsigned short)s.mana;
    t.npc.special = s.special;
    t.mode = 1;
    t.speed = 20;
}

Character place(Character c, const CharSpec &s)
{
    REQUIRE(c);
    copy_text(c->name, s.name);
    copy_text(c->reference, s.name);
    REQUIRE(c.place_at(s.x, s.y));
    c.recompute();
    c->a_hp = c->hp[ST_TOTAL] * 1000;
    c->a_end = c->end[ST_TOTAL] * 1000;
    c->a_mana = c->mana[ST_TOTAL] * 1000;
    return c;
}

void write_item_template(struct item &t, const ItemSpec &s)
{
    t = {};
    t.used = USE_ACTIVE;
    copy_text(t.name, s.name);
    copy_text(t.reference, s.name);
    copy_text(t.description, "A test item.");
    t.flags = s.flags;
    t.driver = (unsigned char)s.driver;
    t.value = s.value;
    t.placement = s.placement;
    t.sprite[0] = (unsigned short)s.sprite;
    t.sprite[1] = (unsigned short)s.sprite_active;
    t.status[0] = (unsigned char)s.status;
}

} // namespace

void define_rare_weapon(int temp)
{
    define_item_template(temp, {.name = "relic", .flags = IF_UNIQUE, .placement = PL_WEAPON});
}

void define_char_template(int temp, const CharSpec &spec)
{
    write_char_template(world.char_templates[temp], spec);
}

void define_item_template(int temp, const ItemSpec &spec)
{
    write_item_template(world.item_templates[temp], spec);
}

Character make_player(const CharSpec &spec)
{
    CharSpec s = spec;

    s.flags |= CF_PLAYER;
    define_char_template(FIXTURE_CHAR_TEMPLATE, s);
    return place(Character::create(FIXTURE_CHAR_TEMPLATE, 0), s);
}

Character make_npc(const CharSpec &spec)
{
    CharSpec s = spec;

    s.flags &= ~(unsigned long long)(CF_PLAYER | CF_RESPAWN);
    define_char_template(FIXTURE_CHAR_TEMPLATE, s);
    return place(Character::create(FIXTURE_CHAR_TEMPLATE, 0), s);
}

Item make_item(const ItemSpec &spec)
{
    define_item_template(FIXTURE_ITEM_TEMPLATE, spec);
    Item it = Item::create(FIXTURE_ITEM_TEMPLATE);

    REQUIRE(it);
    if (spec.carrier) {
        REQUIRE(spec.carrier.take(it));
    } else {
        REQUIRE(it.drop_at(spec.x, spec.y));
    }
    return it;
}

bool holds_well(Character c)
{
    const auto well = [c](Item it) {
        return it->used == USE_ACTIVE && it->carried == (unsigned)c.nr() && it->x == 0 && it->y == 0;
    };
    const Item held = c.hand().item();

    if (held && !well(held)) {
        return false;
    }
    for (auto [slot, it] : c.inventory()) {
        if (!well(it)) {
            return false;
        }
    }
    for (auto [slot, it] : c.worn()) {
        if (!well(it)) {
            return false;
        }
    }
    return true;
}

Item carry_item(Character c, Carried where, int slot, const ItemSpec &spec)
{
    define_item_template(FIXTURE_ITEM_TEMPLATE, spec);
    Item it = Item::create(FIXTURE_ITEM_TEMPLATE);

    REQUIRE(it);
    it->carried = (unsigned)c.nr();
    if (where == Carried::pack) {
        c->item[slot] = (unsigned)it.nr();
    } else if (where == Carried::worn) {
        c->worn[slot] = (unsigned)it.nr();
    } else {
        c.hand().hold(it);
    }
    return it;
}

void tick(int n)
{
    const std::vector<std::string> before = broken_rules(false);

    for (int i = 0; i < n; i++) {
        game().step();
    }
    for (const std::string &broken : broken_rules(false)) { /* (a scene may be odd from the start) */
        if (std::find(before.begin(), before.end(), broken) == before.end()) {
            FAIL_CHECK("after ", n, " ticks: ", broken);
        }
    }
}

void next_roll(int n)
{
    for (unsigned seed = 1;; seed++) {
        srandom(seed);
        if (RANDOM(20) == n) {
            srandom(seed);
            return;
        }
    }
}

std::vector<merc_Envelope> messages(Listener &l)
{
    std::vector<merc_Envelope> all;
    Connection &c = l.c;
    int p = 0;

    while (p < c.tptr) {
        int size = c.tbuf[p] == SV_PROTO ? envelope_frame_size(c.tbuf + p, c.tptr - p) : 0;
        merc_Envelope e;

        if (size <= 0) {
            break;
        }
        if (envelope_decode(c.tbuf + p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e)) {
            all.push_back(e);
        }
        p += size;
    }
    c.tptr = 0;
    c.iptr = c.optr = 0;
    return all;
}

std::vector<std::string> told(Listener &l)
{
    std::vector<std::string> out;
    std::string line;
    Connection &c = l.c;
    int p = 0;

    while (p < c.tptr) {
        int size = c.tbuf[p] == SV_PROTO ? envelope_frame_size(c.tbuf + p, c.tptr - p) : 0;
        merc_Envelope e;

        if (size <= 0) {
            break;
        }
        if (envelope_decode(c.tbuf + p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e) &&
            e.which_body == merc_Envelope_log_tag) {
            line += e.body.log.text;
            if (!e.body.log.more) {
                out.push_back(line);
                line.clear();
            }
        }
        p += size;
    }
    c.tptr = 0;
    c.iptr = c.optr = 0;
    return out;
}

std::string all_told(Listener &l)
{
    std::string all;

    for (const std::string &line : told(l)) {
        all += line;
    }
    return all;
}

bool has(const std::string &text, const std::string &part)
{
    return text.find(part) != std::string::npos;
}

std::string num(Character c)
{
    return std::to_string(c.nr());
}

std::vector<int> pictures_at(int x, int y)
{
    std::vector<int> out;

    for (int n = 1; n < MAXEFFECT; n++) {
        const struct effect &fx = world.effects[n];

        if (fx.used && fx.type == FX_SPELLVISUAL && fx.data[FXD_X] == (unsigned)x && fx.data[FXD_Y] == (unsigned)y) {
            out.push_back((int)fx.data[FXD_VISUAL]);
        }
    }
    return out;
}

std::vector<int> pictures(Character c)
{
    return pictures_at(c->x, c->y);
}

int effects_of(int type)
{
    int n = 0;

    for (int i = 1; i < MAXEFFECT; i++) {
        n += Effect(i)->used != USE_EMPTY && Effect(i)->type == type;
    }
    return n;
}
