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
 * Which kind each item driver has (item_kind.h), and what a kind does where
 * it doesn't override a method: log the unknown driver (the same lines the
 * old use_driver, step_driver, expire_driver and look_driver switches
 * wrote).
 */
#include <array>

#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"
#include "game/effects/effect_kind.h"
#include "game/items/item_ticker.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "game/items/kinds/kinds.h"
#include "app/game_log.h"

namespace {

/* numbers past the drivers: they have no behaviour */
class UnknownKind final : public ItemKind {};

/* a use that does nothing (returns 0): drivers that are only stepped on, only
   looked at, or not used directly */
class InertKind final : public ItemKind {
  public:
    int use(Character, Item) const override
    {
        return 0;
    }
};

/* the ice egg and ice cloak: they melt (their own wear texts) and, in a
   backpack, only every 4th tick; they have nothing to use, step on or look
   at (item_tick.cpp) */
class IceKind final : public ItemKind {
  public:
    const char *wear_message(int state) const override;
    bool ages_in_backpack(int clock) const override;
};

const UnknownKind unknown{};
const InertKind inert{};
const IceKind ice{};

struct Row {
    int driver;
    const ItemKind *kind;
};

const Row rows[] = {
        {IDR_CREATEITEM, &create_item_kind},
        {IDR_DOOR, &door_kind},
        {IDR_LOCKPICK, &lockpick_kind},
        {IDR_POTION, &potion_kind},
        {IDR_STONESWORD, &stone_sword_kind},
        {IDR_TELEPORT, &teleport_kind},
        {IDR_TOMB, &tomb_kind},
        {IDR_SKILLSCROLL, &skill_scroll_kind},
        {IDR_CRYSTAL, &crystal_kind},
        {IDR_ATTRIBSCROLL, &attrib_scroll_kind},
        {IDR_HPSCROLL, &hp_scroll_kind},
        {IDR_ENDSCROLL, &end_scroll_kind},
        {IDR_MANASCROLL, &mana_scroll_kind},
        {IDR_NECKLACE, &necklace_kind},
        {IDR_LABYRINTH, &labyrinth_kind},
        {IDR_LADDER, &ladder_kind},
        {IDR_EYECOLLECTOR, &eye_collector_kind},
        {IDR_SKUAWEAPON, &skua_weapon_kind},
        {IDR_LEVER, &lever_kind},
        {IDR_INVISDOOR, &door_kind},
        {IDR_SPAWN, &spawn_kind},
        {IDR_STONEPILE, &stone_pile_kind},
        {IDR_TELEPORTSCROLL, &teleport_scroll_kind},
        {IDR_RINGPART, &ring_part_kind},
        {IDR_MINEWALL, &mine_wall_kind},
        {IDR_MINEWALLFAST, &fast_mine_wall_kind},
        {IDR_SKULL, &skull_kind},
        {IDR_GARGOYLE, &gargoyle_kind},
        {IDR_GRAVE, &grave_kind},
        {IDR_WATERPOT, &water_pot_kind},
        {IDR_NONE, &inert},
        {IDR_HOLYWATER, &inert},
        {IDR_AMULETPART, &amulet_part_kind},
        {IDR_PENTAGRAM, &pentagram_kind},
        {IDR_SEYANSHRINE, &seyan_shrine_kind},
        {IDR_SEYANDOOR, &seyan_door_kind},
        {IDR_LAB13GATE1, &lab13_gate1_kind},
        {IDR_TRAP, &trap_kind},
        {IDR_LAB13GATE2, &lab13_gate2_kind},
        {IDR_PURPLEWEAPON, &purple_weapon_kind},
        {IDR_SEYANSWORD, &inert},
        {IDR_SHRINE, &shrine_kind},
        {IDR_TREASURECHEST, &treasure_chest_kind},
        {IDR_SPIDERWEB, &inert},
        {IDR_KILLUNDEAD, &kill_undead_kind},
        {IDR_SEYANPORTAL, &seyan_portal_kind},
        {IDR_TELEPORT3, &magic_portal_kind},
        {IDR_ARENAGATE, &arena_gate_kind},
        {IDR_SPELLSCROLL, &spell_scroll_kind},
        {IDR_BLOODPENTA, &blood_penta_kind},
        {IDR_PRISONER, &prisoner_kind},
        {IDR_BSCOIN, &coin_kind},
        {IDR_PERSONAL, &inert},
        {IDR_PERSONALCHEST, &create_item_kind},
        {IDR_ATTACKTRIGGER, &create_item_kind},
        {IDR_SHRINEOFCHANGE, &shrine_of_change_kind},
        {IDR_GREENBALL, &inert},
        {IDR_EXPLORERPOINT, &explorer_point_kind},
        {IDR_GROLM, &grolm_kind},
        {IDR_CANDLE, &candle_kind},
        {IDR_ICE, &ice},
        {IDR_GOLDCHEST, &gold_chest_kind},
        {IDR_LAB8KEY, &lab8_key_kind},
        {IDR_FLOORPORTAL, &floor_portal_kind},
        {IDR_LAB8SHRINE, &lab8_shrine_kind},
        {IDR_LAB8MONEYSHRINE, &lab8_money_shrine_kind},
        {IDR_LAB9SWITCH, &lab9_switch_kind},
        {IDR_LAB9DOOR, &lab9_door_kind},
        {IDR_TRASHCAN, &trash_can_kind},
        {IDR_SOULSTONE, &soulstone_kind},
        {IDR_CAMPFIRE, &campfire_kind},
        {IDR_QUESTITEM, &inert},
};

const std::array<const ItemKind *, IDR_COUNT> table = [] {
    std::array<const ItemKind *, IDR_COUNT> t;

    t.fill(&unknown);
    for (const Row &r : rows) {
        t[r.driver] = r.kind;
    }
    return t;
}();

} // namespace

const ItemKind &inert_kind = inert;
const ItemKind &ice_kind = ice;

const ItemKind &item_kind(int nr)
{
    if (nr < 0 || nr >= IDR_COUNT) {
        return unknown;
    }
    return *table[nr];
}

int ItemKind::use(Character c, Item it) const
{
    xlog("use_driver (use_driver.c): Unknown use_driver %d for item %d", it->driver, it.nr());
    return 0;
}

int ItemKind::step(Character c, Item it) const
{
    xlog("unknown step driver %d for item %s (%d)", it->driver, it->name, it.nr());
    return 0;
}

void ItemKind::step_off(Character c, Item it) const
{
    xlog("unknown step driver %d for item %s (%d)", it->driver, it->name, it.nr());
}

void ItemKind::expire(Item it) const
{
    xlog("unknown expire driver %d for item %s (%d)\n", it->driver, it->name, it.nr());
}

void ItemKind::look(Character c, Item it) const
{
    xlog("Unknown look_driver %d", it->driver);
}

void ItemKind::describe_more(Character, Item) const
{}

/* what an item's holder is told when it wears down (item_kind.h) */
const char *ItemKind::wear_message(int state) const
{
    switch (state) {
    case 1:
        return "The %s %s is showing signs of age.\n";
    case 2:
        return "The %s %s is getting fairly old.\n";
    case 3:
        return "The %s %s is getting old.\n";
    case 4:
        return "The %s %s is getting very old and battered.\n";
    case 5:
        return "The %s %s was so old and battered that it finally vanished.\n";
    default:
        return "whatzit";
    }
}

bool ItemKind::ages_in_backpack(int clock) const
{
    return true;
}

/* CS, 991114: ice melts */
const char *IceKind::wear_message(int state) const
{
    switch (state) {
    case 1:
        return "The %s %s is beginning to melt.\n";
    case 2:
        return "The %s %s is melting fairly rapidly.\n";
    case 3:
        return "The %s %s is melting down as you look and dripping water everywhere.\n";
    case 4:
        return "The %s %s has melted down to a small icy lump and large puddles of water.\n";
    case 5:
        return "The %s %s has completely melted away, leaving you all wet.\n";
    default:
        return "whatzit";
    }
}

/* CS, 991114: Age ice cloak more slowly if not worn */
bool IceKind::ages_in_backpack(int clock) const
{
    return clock % 4 == 0;
}
