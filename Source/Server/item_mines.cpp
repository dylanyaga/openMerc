/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Mining walls. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "server.h"
#include "items.h"
#include "funcs.h"

static int mine_wall(int in, int x, int y)
{
	int temp, carried;

	if (!in)
	{
		in = world.map[x + y * MAPX].it;
	}
	if (!in)
	{
		return( 0);
	}

	if (it[in].data[IDD_MINE_REBUILD]) // add rebuild wall effect
	{
		fx_add_effect(FX_RESPAWNITEM, TICKS * 60 * 15, it[in].x, it[in].y, it[in].temp);
	}

	temp = it[in].data[IDD_MINE_NEXT];
	x = it[in].x;
	y = it[in].y;
	carried = it[in].carried;

	it[in] = world.item_templates[temp];
	it[in].x = x;
	it[in].y = y;
	it[in].carried = carried;
	it[in].temp = temp;
	if (carried)
	{
		it[in].flags |= IF_UPDATE;
	}

	return(it[in].data[IDD_MINE_STATE]);
}

// never called (as in the original)
[[maybe_unused]] static int mine_state(int x, int y)
{
	int in;

	in = world.map[x + y * MAPX].it;
	if (!in)
	{
		return( 0);
	}
	if (it[in].driver!=IDR_MINEWALL)
	{
		return( 0);
	}

	return(it[in].data[IDD_MINE_STATE]);
}

int use_mine(int cn, int in)
{
	int tmp, in2, str;

	str = ch[cn].attrib[AT_STREN][5];

	// substract endurance
	if (ch[cn].a_end<1500)
	{
		do_char_log(cn, 0, "You're too exhausted to continue digging.\n");
		ch[cn].misc_action = DR_IDLE;
		return(0);
	}

	ch[cn].a_end -= 1000;

	// check for proper tools!
	if ((in2 = ch[cn].worn[WN_RHAND])!=0)
	{
		if (it[in2].temp==IT_PICKAXE)
		{
			item_damage_weapon(cn, str / 10);
			str *= 2;
		}
		else
		{
			item_damage_weapon(cn, str * 10);
			str /= 4;
		}
		char_play_sound(cn, 11, -150, 0);
		do_area_sound(cn, 0, ch[cn].x, ch[cn].y, 11);
	}
	else
	{
		str /= 10;
		if (ch[cn].a_hp<10000)
		{
			do_char_log(cn, 0, "You don't want to kill yourself beating at this wall with your bare hands, so you stop.\n");
			ch[cn].misc_action = DR_IDLE;
			return(0);
		}
		ch[cn].a_hp -= 500;
	}

	tmp = it[in].data[IDD_MINE_HP] - str;
	if (tmp<=0)
	{
		reset_go(it[in].x, it[in].y);
		remove_lights(it[in].x, it[in].y);

		tmp = mine_wall(in, 0, 0) + 1;

		reset_go(it[in].x, it[in].y);
		add_lights(it[in].x, it[in].y);
	}
	else
	{
		it[in].data[IDD_MINE_HP] = tmp;
	}

	return(0);
}

int use_mine_fast(int cn, int in)
{
	if (!cn)
	{
		return( 0);
	}
	if (it[in].carried)
	{
		return( 0);
	}

	fx_add_effect(FX_RESPAWNITEM, TICKS * 60 * 15, it[in].x, it[in].y, it[in].temp);

	reset_go(it[in].x, it[in].y);
	remove_lights(it[in].x, it[in].y);

	world.map[it[in].x + it[in].y * MAPX].it = 0;
	it[in].used = USE_EMPTY;

	reset_go(it[in].x, it[in].y);
	add_lights(it[in].x, it[in].y);

	return(1);
}
