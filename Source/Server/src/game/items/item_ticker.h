/*
 * ItemTicker (game().item_ticker): the items' tick (Game::tick_world).
 * Each tick it looks at four map rows (round the map in 256 ticks): items
 * that reactivate, expire or age where they lie, spider webs and greenling
 * balls that make their monsters; and it sweeps 256 item numbers for
 * lost and broken items (round all items, then counting them into
 * world.globals->item_cnt). age_carried() ages what a player carries and
 * wears (Character::regenerate, once a tick per active player).
 */
#ifndef OPENMERC_ITEM_TICKER_H
#define OPENMERC_ITEM_TICKER_H

class Character;

class ItemTicker {
  public:
    void tick(void);
    void age_carried(Character c);

  private:
    void expire_row(void);
    void sweep(void);

    int row = 0;                     /* the next map row expire_row() looks at */
    int sweep_from = 0, counted = 0; /* sweep(): the next item number, items counted so far */
    int carried_clock = 0;           /* age_carried(): calls so far (some items age every 4th) */
};

/* (from the old funcs.h) */
void item_damage_armor(int cn, int dam);
void item_damage_weapon(int cn, int dam);
void item_damage_citem(int cn, int dam);
void item_damage_worn(int cn, int n, int dam);
int item_age(int in);

#endif
