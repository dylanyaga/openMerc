/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

int drv_turncount(int dir1, int dir2);
int drv_dcoor2dir(int dx, int dy);

int follow_driver(int cn, int co);


#define ERR_NONE    0
#define ERR_SUCCESS 1 // operation finished, successfully
#define ERR_FAILED  2 // failed and will never succedd

/* (from the old funcs.h) */
void update_shop(int cn);
int count_uniques(int cn);
int npc_add_enemy(int cn, int co, int allways);
int npc_is_enemy(int cn, int co);
int npc_list_enemies(int npc, int cn);
int npc_remove_enemy(int npc, int enemy);
void die_companion(int cn);
int is_potion(int in);
int is_scroll(int in);
int is_unique(int in);
