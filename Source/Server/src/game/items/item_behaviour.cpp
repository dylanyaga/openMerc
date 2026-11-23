/*
 * The item behaviour table (item_behaviour.h): which handler each item
 * driver has for use, step on/off, expiry and look. It replaces the
 * switches in use_driver(), step_driver(), step_driver_remove(),
 * expire_driver() and look_driver().
 */
#include <array>

#include "core/server.h"
#include "game/items/items.h"
#include "game/items/item_behaviour.h"

int use_nothing(int cn, int in)
{
	return(0);
}

namespace {

struct Row
{
	int driver;
	ItemBehaviour b;
};

/* driver                use                    step                 step_off               expire               look */
const Row rows[] = {
	{ IDR_CREATEITEM,      { use_create_item,      nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_DOOR,            { use_door,             nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_LOCKPICK,        { use_lockpick,         nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_POTION,          { use_mix_potion,       nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_STONESWORD,      { stone_sword,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_TELEPORT,        { teleport,             nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_TOMB,            { use_bag,              nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SKILLSCROLL,     { use_scroll,           nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_CRYSTAL,         { use_crystal,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_ATTRIBSCROLL,    { use_scroll2,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_HPSCROLL,        { use_scroll3,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_ENDSCROLL,       { use_scroll4,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_MANASCROLL,      { use_scroll5,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_NECKLACE,        { use_chain,            nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_LABYRINTH,       { use_labyrinth,        nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_LADDER,          { use_ladder,           nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_EYECOLLECTOR,    { rat_eye,              nullptr,             nullptr,               nullptr,             look_rat_eye } },
	{ IDR_SKUAWEAPON,      { skua_protect,         nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_LEVER,           { use_lever,            nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_INVISDOOR,       { use_door,             nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SPAWN,           { use_spawn,            nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_STONEPILE,       { use_pile,             nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_TELEPORTSCROLL,  { teleport2,            nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_RINGPART,        { build_ring,           nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_MINEWALL,        { use_mine,             nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_MINEWALLFAST,    { use_mine_fast,        nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SKULL,           { use_mine_respawn,     nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_GARGOYLE,        { use_gargoyle,         nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_GRAVE,           { use_grave,            nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_WATERPOT,        { use_create_item2,     nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_HOLYWATER,       { use_nothing,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_AMULETPART,      { build_amulet,         nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_PENTAGRAM,       { use_pentagram,        nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SEYANSHRINE,     { use_seyan_shrine,     nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SEYANDOOR,       { use_seyan_door,       nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_LAB13GATE1,      { use_nothing,          step_portal1_lab13,  nullptr,               nullptr,             nullptr } },
	{ IDR_TRAP,            { use_nothing,          step_trap,           step_trap_remove,      nullptr,             nullptr } },
	{ IDR_LAB13GATE2,      { use_nothing,          step_portal2_lab13,  nullptr,               nullptr,             nullptr } },
	{ IDR_PURPLEWEAPON,    { purple_protect,       nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SEYANSWORD,      { use_nothing,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SHRINE,          { use_shrine,           nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_TREASURECHEST,   { use_create_item3,     nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SPIDERWEB,       { use_nothing,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_KILLUNDEAD,      { use_kill_undead,      nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SEYANPORTAL,     { use_seyan_portal,     nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_TELEPORT3,       { teleport3,            nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_ARENAGATE,       { use_nothing,          step_portal_arena,   nullptr,               nullptr,             nullptr } },
	{ IDR_SPELLSCROLL,     { spell_scroll,         nullptr,             nullptr,               nullptr,             look_spell_scroll } },
	{ IDR_BLOODPENTA,      { use_blook_penta,      nullptr,             nullptr,               expire_blood_penta,  nullptr } },
	{ IDR_PRISONER,        { use_create_npc,       nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_BSCOIN,          { use_rotate,           nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_PERSONAL,        { use_nothing,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_PERSONALCHEST,   { use_create_item,      nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_ATTACKTRIGGER,   { use_create_item,      nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SHRINEOFCHANGE,  { shrine_of_change,     nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_GREENBALL,       { use_nothing,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_EXPLORERPOINT,   { explorer_point,       nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_GROLM,           { use_grolm,            nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_GOLDCHEST,       { use_create_gold,      nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_LAB8KEY,         { use_lab8_key,         nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_FLOORPORTAL,     { nullptr,              step_teleport,       nullptr,               nullptr,             nullptr } },
	{ IDR_LAB8SHRINE,      { use_lab8_shrine,      nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_LAB8MONEYSHRINE, { use_lab8_moneyshrine, nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_LAB9SWITCH,      { use_lab9_switch,      nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_LAB9DOOR,        { use_lab9_door,        nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_TRASHCAN,        { use_garbage,          nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_SOULSTONE,       { use_soulstone,        nullptr,             nullptr,               nullptr,             nullptr } },
	{ IDR_CAMPFIRE,        { use_nothing,          step_firefloor,      step_firefloor_remove, nullptr,             nullptr } },
	/* IDR_NONE, IDR_ICE, IDR_CANDLE: no handlers (their timers are item_tick's) */
};

const std::array<ItemBehaviour, IDR_COUNT> table = [] {
	std::array<ItemBehaviour, IDR_COUNT> t {};

	for (const Row &r : rows)
	{
		t[r.driver] = r.b;
	}
	return(t);
}();

const ItemBehaviour none {};

}       // namespace

const ItemBehaviour &item_behaviour(int nr)
{
	if (nr<0 || nr>=IDR_COUNT)
	{
		return(none);
	}
	return(table[nr]);
}
