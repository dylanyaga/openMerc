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
#include "game/items/kinds/inert/inert_kind.h"
#include "game/items/kinds/inert/floor/floor_kind.h"
#include "game/items/kinds/user/user_kind.h"
#include "game/items/kinds/user/create_item/create_item_kind.h"
#include "game/items/kinds/door/door_kind.h"
#include "game/items/kinds/user/lockpick/lockpick_kind.h"
#include "game/items/kinds/user/crafting/recipe/book/potion/potion_kind.h"
#include "game/items/kinds/user/stone_sword/stone_sword_kind.h"
#include "game/items/kinds/user/teleport/teleport_kind.h"
#include "game/items/kinds/user/tomb/tomb_kind.h"
#include "game/items/kinds/raise_scroll/raise_scroll_kind.h"
#include "game/items/kinds/raise_scroll/skill_scroll/skill_scroll_kind.h"
#include "game/items/kinds/crystal/crystal_kind.h"
#include "game/items/kinds/raise_scroll/attrib_scroll/attrib_scroll_kind.h"
#include "game/items/kinds/raise_scroll/pool_scroll/pool_scroll_kind.h"
#include "game/items/kinds/raise_scroll/pool_scroll/hp_scroll/hp_scroll_kind.h"
#include "game/items/kinds/raise_scroll/pool_scroll/end_scroll/end_scroll_kind.h"
#include "game/items/kinds/raise_scroll/pool_scroll/mana_scroll/mana_scroll_kind.h"
#include "game/items/kinds/user/crafting/recipe/necklace/necklace_kind.h"
#include "game/items/kinds/user/labyrinth/labyrinth_kind.h"
#include "game/items/kinds/user/ladder/ladder_kind.h"
#include "game/items/kinds/user/crafting/eye_collector/eye_collector_kind.h"
#include "game/items/kinds/god_weapon/god_weapon_kind.h"
#include "game/items/kinds/god_weapon/skua_weapon/skua_weapon_kind.h"
#include "game/items/kinds/lever/lever_kind.h"
#include "game/items/kinds/spawn/spawn_kind.h"
#include "game/items/kinds/user/stone_pile/stone_pile_kind.h"
#include "game/items/kinds/user/teleport_scroll/teleport_scroll_kind.h"
#include "game/items/kinds/user/crafting/recipe/book/ring_part/ring_part_kind.h"
#include "game/items/kinds/user/mine_wall/mine_wall_kind.h"
#include "game/items/kinds/user/fast_mine_wall/fast_mine_wall_kind.h"
#include "game/items/kinds/skull/skull_kind.h"
#include "game/items/kinds/user/statue/statue_kind.h"
#include "game/items/kinds/user/statue/gargoyle/gargoyle_kind.h"
#include "game/items/kinds/grave/grave_kind.h"
#include "game/items/kinds/user/water_pot/water_pot_kind.h"
#include "game/items/kinds/user/crafting/recipe/book/amulet_part/amulet_part_kind.h"
#include "game/items/kinds/pentagram/pentagram_kind.h"
#include "game/items/kinds/user/seyan_shrine/seyan_shrine_kind.h"
#include "game/items/kinds/door/seyan_door/seyan_door_kind.h"
#include "game/items/kinds/inert/floor/lab13_gate1/lab13_gate1_kind.h"
#include "game/items/kinds/inert/floor/trap/trap_kind.h"
#include "game/items/kinds/inert/floor/lab13_gate2/lab13_gate2_kind.h"
#include "game/items/kinds/god_weapon/purple_weapon/purple_weapon_kind.h"
#include "game/items/kinds/user/shrine/shrine_kind.h"
#include "game/items/kinds/user/treasure_chest/treasure_chest_kind.h"
#include "game/items/kinds/user/kill_undead/kill_undead_kind.h"
#include "game/items/kinds/user/seyan_portal/seyan_portal_kind.h"
#include "game/items/kinds/user/magic_portal/magic_portal_kind.h"
#include "game/items/kinds/inert/floor/arena_gate/arena_gate_kind.h"
#include "game/items/kinds/user/spell_scroll/spell_scroll_kind.h"
#include "game/items/kinds/user/blood_penta/blood_penta_kind.h"
#include "game/items/kinds/user/prisoner/prisoner_kind.h"
#include "game/items/kinds/user/coin/coin_kind.h"
#include "game/items/kinds/user/shrine_of_change/shrine_of_change_kind.h"
#include "game/items/kinds/user/explorer_point/explorer_point_kind.h"
#include "game/items/kinds/user/statue/grolm/grolm_kind.h"
#include "game/items/kinds/user/gold_chest/gold_chest_kind.h"
#include "game/items/kinds/user/crafting/recipe/lab8_key/lab8_key_kind.h"
#include "game/items/kinds/inert/floor/floor_portal/floor_portal_kind.h"
#include "game/items/kinds/user/lab8_shrine/lab8_shrine_kind.h"
#include "game/items/kinds/user/lab8_money_shrine/lab8_money_shrine_kind.h"
#include "game/items/kinds/lab9_switch/lab9_switch_kind.h"
#include "game/items/kinds/ice/ice_kind.h"
#include "game/items/kinds/user/candle/candle_kind.h"
#include "game/items/kinds/lab9_door/lab9_door_kind.h"
#include "game/items/kinds/user/trash_can/trash_can_kind.h"
#include "game/items/kinds/user/crafting/soulstone/soulstone_kind.h"
#include "game/items/kinds/inert/floor/campfire/campfire_kind.h"
#include "game/items/kinds/unknown/unknown_kind.h"
#include "app/game_log.h"

namespace {

const UnknownKind unknown{};
const InertKind inert{};

const CreateItemKind create_item{};
const DoorKind door{};
const LockpickKind lockpick{};
const PotionKind potion{};
const StoneSwordKind stone_sword{};
const TeleportKind teleport{};
const TombKind tomb{};
const SkillScrollKind skill_scroll{};
const CrystalKind crystal{};
const AttribScrollKind attrib_scroll{};
const HpScrollKind hp_scroll{};
const EndScrollKind end_scroll{};
const ManaScrollKind mana_scroll{};
const NecklaceKind necklace{};
const LabyrinthKind labyrinth{};
const LadderKind ladder{};
const EyeCollectorKind eye_collector{};
const SkuaWeaponKind skua_weapon{};
const LeverKind lever{};
const SpawnKind spawn{};
const StonePileKind stone_pile{};
const TeleportScrollKind teleport_scroll{};
const RingPartKind ring_part{};
const MineWallKind mine_wall{};
const FastMineWallKind fast_mine_wall{};
const SkullKind skull{};
const GargoyleKind gargoyle{};
const GraveKind grave{};
const WaterPotKind water_pot{};
const AmuletPartKind amulet_part{};
const PentagramKind pentagram{};
const SeyanShrineKind seyan_shrine{};
const SeyanDoorKind seyan_door{};
const Lab13Gate1Kind lab13_gate1{};
const TrapKind trap{};
const Lab13Gate2Kind lab13_gate2{};
const PurpleWeaponKind purple_weapon{};
const ShrineKind shrine{};
const TreasureChestKind treasure_chest{};
const KillUndeadKind kill_undead{};
const SeyanPortalKind seyan_portal{};
const MagicPortalKind magic_portal{};
const ArenaGateKind arena_gate{};
const SpellScrollKind spell_scroll{};
const BloodPentaKind blood_penta{};
const PrisonerKind prisoner{};
const CoinKind coin{};
const ShrineOfChangeKind shrine_of_change{};
const ExplorerPointKind explorer_point{};
const GrolmKind grolm{};
const CandleKind candle{};
const IceKind ice{};
const GoldChestKind gold_chest{};
const Lab8KeyKind lab8_key{};
const FloorPortalKind floor_portal{};
const Lab8ShrineKind lab8_shrine{};
const Lab8MoneyShrineKind lab8_money_shrine{};
const Lab9SwitchKind lab9_switch{};
const Lab9DoorKind lab9_door{};
const TrashCanKind trash_can{};
const SoulstoneKind soulstone{};
const CampfireKind campfire{};

struct Row {
    int driver;
    const ItemKind *kind;
};

const Row rows[] = {
        {IDR_CREATEITEM, &create_item},
        {IDR_DOOR, &door},
        {IDR_LOCKPICK, &lockpick},
        {IDR_POTION, &potion},
        {IDR_STONESWORD, &stone_sword},
        {IDR_TELEPORT, &teleport},
        {IDR_TOMB, &tomb},
        {IDR_SKILLSCROLL, &skill_scroll},
        {IDR_CRYSTAL, &crystal},
        {IDR_ATTRIBSCROLL, &attrib_scroll},
        {IDR_HPSCROLL, &hp_scroll},
        {IDR_ENDSCROLL, &end_scroll},
        {IDR_MANASCROLL, &mana_scroll},
        {IDR_NECKLACE, &necklace},
        {IDR_LABYRINTH, &labyrinth},
        {IDR_LADDER, &ladder},
        {IDR_EYECOLLECTOR, &eye_collector},
        {IDR_SKUAWEAPON, &skua_weapon},
        {IDR_LEVER, &lever},
        {IDR_INVISDOOR, &door},
        {IDR_SPAWN, &spawn},
        {IDR_STONEPILE, &stone_pile},
        {IDR_TELEPORTSCROLL, &teleport_scroll},
        {IDR_RINGPART, &ring_part},
        {IDR_MINEWALL, &mine_wall},
        {IDR_MINEWALLFAST, &fast_mine_wall},
        {IDR_SKULL, &skull},
        {IDR_GARGOYLE, &gargoyle},
        {IDR_GRAVE, &grave},
        {IDR_WATERPOT, &water_pot},
        {IDR_NONE, &inert},
        {IDR_HOLYWATER, &inert},
        {IDR_AMULETPART, &amulet_part},
        {IDR_PENTAGRAM, &pentagram},
        {IDR_SEYANSHRINE, &seyan_shrine},
        {IDR_SEYANDOOR, &seyan_door},
        {IDR_LAB13GATE1, &lab13_gate1},
        {IDR_TRAP, &trap},
        {IDR_LAB13GATE2, &lab13_gate2},
        {IDR_PURPLEWEAPON, &purple_weapon},
        {IDR_SEYANSWORD, &inert},
        {IDR_SHRINE, &shrine},
        {IDR_TREASURECHEST, &treasure_chest},
        {IDR_SPIDERWEB, &inert},
        {IDR_KILLUNDEAD, &kill_undead},
        {IDR_SEYANPORTAL, &seyan_portal},
        {IDR_TELEPORT3, &magic_portal},
        {IDR_ARENAGATE, &arena_gate},
        {IDR_SPELLSCROLL, &spell_scroll},
        {IDR_BLOODPENTA, &blood_penta},
        {IDR_PRISONER, &prisoner},
        {IDR_BSCOIN, &coin},
        {IDR_PERSONAL, &inert},
        {IDR_PERSONALCHEST, &create_item},
        {IDR_ATTACKTRIGGER, &create_item},
        {IDR_SHRINEOFCHANGE, &shrine_of_change},
        {IDR_GREENBALL, &inert},
        {IDR_EXPLORERPOINT, &explorer_point},
        {IDR_GROLM, &grolm},
        {IDR_CANDLE, &candle},
        {IDR_ICE, &ice},
        {IDR_GOLDCHEST, &gold_chest},
        {IDR_LAB8KEY, &lab8_key},
        {IDR_FLOORPORTAL, &floor_portal},
        {IDR_LAB8SHRINE, &lab8_shrine},
        {IDR_LAB8MONEYSHRINE, &lab8_money_shrine},
        {IDR_LAB9SWITCH, &lab9_switch},
        {IDR_LAB9DOOR, &lab9_door},
        {IDR_TRASHCAN, &trash_can},
        {IDR_SOULSTONE, &soulstone},
        {IDR_CAMPFIRE, &campfire},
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
