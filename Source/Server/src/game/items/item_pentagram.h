/*
 * The pentagram quest's steps that PentagramKind shares with the pentagram
 * tick (item_pentagram.cpp).
 */
#ifndef OPENMERC_ITEMS_ITEM_PENTAGRAM_H
#define OPENMERC_ITEMS_ITEM_PENTAGRAM_H

class Character;
class Item;

void solved_pentagram(Character cn, int in);
int spawn_penta_enemy(int in);

#endif
