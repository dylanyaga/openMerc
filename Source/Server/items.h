/*
 * The item behaviour handlers (item_*.cpp by area, look_driver.cpp, lab9.cpp):
 * what item_behaviour.cpp's table points to. cn is the character using
 * the item (0: the world itself, e.g. a lever's door), in the item.
 *
 * use:  1 = it worked, 0 = it failed (use_driver() sets the character's
 *       error state from it).
 * step: a character steps onto the item (svr_act.cpp); step_off: steps
 *       off again. expire: the item's timer ran out. look: extra text when
 *       the item is looked at.
 */
#ifndef OPENMERC_ITEMS_H
#define OPENMERC_ITEMS_H

/* use */
int use_create_item(int cn, int in);
int use_create_item2(int cn, int in);
int use_create_item3(int cn, int in);
int use_create_gold(int cn, int in);
int use_create_npc(int cn, int in);
int use_door(int cn, int in);
int use_lockpick(int cn, int in);
int use_mix_potion(int cn, int in);
int stone_sword(int cn, int in);
int teleport(int cn, int in);
int teleport2(int cn, int in);
int teleport3(int cn, int in);
int use_bag(int cn, int in);
int use_scroll(int cn, int in);
int use_scroll2(int cn, int in);
int use_scroll3(int cn, int in);
int use_scroll4(int cn, int in);
int use_scroll5(int cn, int in);
int use_crystal(int cn, int in);
int use_chain(int cn, int in);
int use_labyrinth(int cn, int in);
int use_ladder(int cn, int in);
int rat_eye(int cn, int in);
int skua_protect(int cn, int in);
int purple_protect(int cn, int in);
int use_lever(int cn, int in);
int use_spawn(int cn, int in);
int use_pile(int cn, int in);
int build_ring(int cn, int in);
int build_amulet(int cn, int in);
int use_mine(int cn, int in);
int use_mine_fast(int cn, int in);
int use_mine_respawn(int cn, int in);
int use_gargoyle(int cn, int in);
int use_grave(int cn, int in);
int use_pentagram(int cn, int in);
int use_seyan_shrine(int cn, int in);
int use_seyan_door(int cn, int in);
int use_seyan_portal(int cn, int in);
int use_shrine(int cn, int in);
int use_kill_undead(int cn, int in);
int spell_scroll(int cn, int in);
int use_blook_penta(int cn, int in);
int use_rotate(int cn, int in);
int shrine_of_change(int cn, int in);
int explorer_point(int cn, int in);
int use_grolm(int cn, int in);
int use_lab8_key(int cn, int in);
int use_lab8_shrine(int cn, int in);
int use_lab8_moneyshrine(int cn, int in);
int use_lab9_switch(int cn, int in);
int use_lab9_door(int cn, int in);
int use_garbage(int cn, int in);
int use_soulstone(int cn, int in);

/* step on / off */
int  step_trap(int cn, int in);
void step_trap_remove(int cn, int in);
int  step_portal1_lab13(int cn, int in);
int  step_portal2_lab13(int cn, int in);
int  step_portal_arena(int cn, int in);
int  step_teleport(int cn, int in);
int  step_firefloor(int cn, int in);
void step_firefloor_remove(int cn, int in);

/* expire */
void expire_blood_penta(int in);

/* the pentagram tick (item_pentagram.cpp), run by item_tick_expire() */
void pentagram(int in);

/* look */
void look_rat_eye(int cn, int in);
void look_spell_scroll(int cn, int in);

#endif
