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
 * Populator (game().populator): the world's population. Its tick
 * (Game::tick_world) resets one character template a minute (in number
 * order) and the template #respawn, `merc-server respawn` or the web admin
 * asked for (globals()->reset_char / reset_item). The maintenance jobs
 * (merc-server populate|remove|wipe|lights|skills, #lights) and the bonus
 * items a spawned NPC may carry (Character::create) are here too.
 *
 * Resetting a character template removes its live instances, their graves
 * and respawn timers, and starts one new respawn timer; resetting an item
 * template turns its instances back into the template.
 */
#ifndef OPENMERC_POPULATOR_H
#define OPENMERC_POPULATOR_H

class Character;
class Item;
class CharTemplate;
class ItemTemplate;

class Populator {
  public:
    /* once a tick */
    void tick(void);

    /* a new respawn for every template that has no live instance (the
       populate job) */
    void populate(void);
    /* every NPC, NPC corpse and loose item goes; the players and what is
       theirs stay (the remove job) */
    void remove(void);
    /* every character, takeable item and effect goes (the wipe job) */
    void wipe(void);
    /* every template reset (nothing runs it now) */
    void reset_all(void);
    /* the map's light from the items on it and the indoor daylight (the
       lights job, #lights, after loading content) */
    void init_lights(void);
    /* the players' skills brought in line with their templates (the skills job) */
    void update_skills(void);

    /* template n (0 or out of range: nothing) */
    void reset_char(int n);
    void reset_item(int n);
    /* the item templates whose changes start-up applies (none now) */
    void reset_changed_items(void);

    /* a new bonus item for an NPC with c's experience (Character::create
       rolls the chance first) */
    Item bonus_item(Character c);
    /* a new rainbow belt for c's rank; none for rank 0 */
    Item bonus_belt(Character c);
    /* the class template a belt for this rank is made for: the base classes (Mercenary, Templar,
       Harakim) mostly at low ranks, the advanced ones (Seyan'Du, Arch-Templar, Arch-Harakim,
       Sorcerer, Warrior) mostly at high ranks */
    static int belt_race(int rank);

  private:
    int last_reset = 0; /* the ticker at the last per-minute reset */
};

#endif
