/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Item ageing, damage to worn items, expiry and the per-tick item sweep (item_tick). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "server.h"
#include "items.h"
#include "item_behaviour.h"
#include "funcs.h"

int item_age(int in)
{
	int act, st;

	if (it[in].active)
	{
		act = 1;
	}
	else
	{
		act = 0;
	}

	if ((it[in].max_age[act] && it[in].current_age[act]>it[in].max_age[act]) ||
	    (it[in].max_damage && it[in].current_damage>it[in].max_damage))
	{
		it[in].flags |= IF_UPDATE;

		it[in].current_damage = 0;

		it[in].current_age[0] = 0;
		it[in].current_age[1] = 0;

		it[in].damage_state++;

		it[in].value /= 2;

		if (it[in].damage_state>1)
		{

			st = max(0, 4 - it[in].damage_state);

			if (it[in].armor[0]>st)
			{
				it[in].armor[0]--;
			}
			if (it[in].armor[1]>st)
			{
				it[in].armor[1]--;
			}

			if (it[in].weapon[0]>st * 2)
			{
				it[in].weapon[0]--;
				if (it[in].weapon[0]>0)
				{
					it[in].weapon[0]--;
				}
			}
			if (it[in].weapon[1]>st * 2)
			{
				it[in].weapon[1]--;
				if (it[in].weapon[1]>0)
				{
					it[in].weapon[1]--;
				}
			}
		}

		if (it[in].max_age[0])
		{
			it[in].sprite[0]++;
		}
		if (it[in].max_age[1])
		{
			it[in].sprite[1]++;
		}

		return(1);
	}

	// expire no-age items in one jump after thirty minutes
	// lag scrolls vanish after 60 seconds
	if (!it[in].max_age[act] &&
	    (it[in].current_age[act]>TICKS * 60 * 30 ||
	     (it[in].temp==IT_LAGSCROLL && it[in].current_age[act]>TICKS * 60 * 2)))
	{
		it[in].damage_state = 5;
		return(1);
	}

	return(0);
}

void item_damage_worn(int cn, int n, int dam)
{
	int in;

	if ((in = ch[cn].worn[n])!=0 && it[in].max_damage)
	{
		it[in].current_damage += dam;
		if (item_age(in))
		{
			if (it[in].damage_state==1)
			{
				do_char_log(cn, 1, "The %s you are using is showing signs of use.\n",
				            it[in].reference);
			}
			else if (it[in].damage_state==2)
			{
				do_char_log(cn, 1, "The %s you are using was slightly damaged.\n",
				            it[in].reference);
			}
			else if (it[in].damage_state==3)
			{
				do_char_log(cn, 1, "The %s you are using was damaged.\n",
				            it[in].reference);
			}
			else if (it[in].damage_state==4)
			{
				do_char_log(cn, 0, "The %s you are using was badly damaged.\n",
				            it[in].reference);
			}
			else if (it[in].damage_state==5)
			{
				ch[cn].worn[n] = 0;
				it[in].used = USE_EMPTY;
				do_char_log(cn, 0, "The %s you were using was destroyed.\n",
				            it[in].reference);
			}
			do_update_char(cn);
		}
	}
}

void item_damage_citem(int cn, int dam)
{
	int in;

	if ((in = ch[cn].citem)!=0 && !(in & 0x80000000) && it[in].max_damage)
	{
		it[in].current_damage += dam;
		if (item_age(in))
		{
			if (it[in].damage_state==1)
			{
				do_char_log(cn, 1, "The %s you are using is showing signs of use.\n",
				            it[in].reference);
			}
			else if (it[in].damage_state==2)
			{
				do_char_log(cn, 1, "The %s you are using was slightly damaged.\n",
				            it[in].reference);
			}
			else if (it[in].damage_state==3)
			{
				do_char_log(cn, 1, "The %s you are using was damaged.\n",
				            it[in].reference);
			}
			else if (it[in].damage_state==4)
			{
				do_char_log(cn, 0, "The %s you are using was badly damaged.\n",
				            it[in].reference);
			}
			else if (it[in].damage_state==5)
			{
				ch[cn].citem = 0;
				it[in].used  = USE_EMPTY;
				do_char_log(cn, 0, "The %s you were using was destroyed.\n",
				            it[in].reference);
			}
		}
	}
}

void item_damage_armor(int cn, int dam)
{
	int n;

	dam = dam / 4 + 1;

	for (n = 0; n<20; n++)
	{
		if (n!=WN_RHAND && n!=WN_LHAND)
		{
			if (RANDOM(3))
			{
				item_damage_worn(cn, n, dam);
			}
		}
	}
}

void item_damage_weapon(int cn, int dam)
{
	dam = dam / 4 + 1;
	item_damage_worn(cn, WN_RHAND, dam);
}

static void lightage(int in, int multi)
{
	int m, cn, light, act;

	if ((cn = it[in].carried)!=0)
	{
		m = ch[cn].x + ch[cn].y * MAPX;
	}
	else
	{
		m = it[in].x + it[in].y * MAPX;
	}

	if (m<1 || m>=MAPX * MAPY)
	{
		return;
	}

	light = world.map[m].light;
	if (light<1)
	{
		return;
	}
	if (light>250)
	{
		light = 250;
	}

	light *= multi;

	if (it[in].active)
	{
		act = 1;
	}
	else
	{
		act = 0;
	}

	it[in].current_age[act] += light * 2;
}

/* CS, 991114: age messages for ice stuff and other stuff */
static void age_message(int cn, int in, const char *where)
{
	const char *msg  = "whatzit";
	int   font = 1;

	if (it[in].driver == IDR_ICE)   // ice egg or cloak
	{
		switch (it[in].damage_state)
		{
		case 1:
			msg = "The %s %s is beginning to melt.\n";
			break;
		case 2:
			msg = "The %s %s is melting fairly rapidly.\n";
			break;
		case 3:
			msg = "The %s %s is melting down as you look and dripping water everywhere.\n";
			break;
		case 4:
			msg  = "The %s %s has melted down to a small icy lump and large puddles of water.\n";
			font = 0;
			break;
		case 5:
			font = 0;
			msg  = "The %s %s has completely melted away, leaving you all wet.\n";
		}
	}
	else     // anything else
	{
		switch (it[in].damage_state)
		{
		case 1:
			msg = "The %s %s is showing signs of age.\n";
			break;
		case 2:
			msg = "The %s %s is getting fairly old.\n";
			break;
		case 3:
			msg = "The %s %s is getting old.\n";
			break;
		case 4:
			msg  = "The %s %s is getting very old and battered.\n";
			font = 0;
			break;
		case 5:
			font = 0;
			msg  = "The %s %s was so old and battered that it finally vanished.\n";
		}
	}
	do_char_log(cn, font, msg, it[in].reference, where);
}

void char_item_expire(int cn)
{
	int n, in, act;
	/* CS, 991114: Age ice cloak more slowly if not worn */
	static int clock4 = 0;
	int must_update = 0;

	if (IS_BUILDING(cn))
	{
		return;
	}

	clock4++;
	/* age items in backpack */
	for (n = 0; n<40; n++)
	{
		in = ch[cn].item[n];
		if (in)
		{
			if (it[in].active)
			{
				act = 1;
			}
			else
			{
				act = 0;
			}

			if ((act==0 && (it[in].flags & IF_ALWAYSEXP1)) || (act==1 && (it[in].flags & IF_ALWAYSEXP2)))
			{
				// ice cloak ages more slowly when not worn or held
				if (it[in].driver == IDR_ICE && (clock4 % 4 != 0))
				{
					continue;
				}
				it[in].current_age[act]++;
				if (it[in].flags & IF_LIGHTAGE)
				{
					lightage(in, 1);
				}
				if (item_age(in))
				{
					must_update = 1;
					age_message(cn, in, "in your backpack");
					if (it[in].damage_state==5)
					{
						ch[cn].item[n] = 0;
						it[in].used = USE_EMPTY;
					}
				}
			}
		}
	}

	/* age items in inventory */
	for (n = 0; n<20; n++)
	{
		in = ch[cn].worn[n];
		if (in)
		{
			if (it[in].active)
			{
				act = 1;
			}
			else
			{
				act = 0;
			}

			if ((act==0 && (it[in].flags & IF_ALWAYSEXP1)) || (act==1 && (it[in].flags & IF_ALWAYSEXP2)))
			{
				it[in].current_age[act]++;
				if (it[in].flags & IF_LIGHTAGE)
				{
					lightage(in, 1);
				}
				if (item_age(in))
				{
					must_update = 1;
					if (it[in].damage_state==5)
					{
						age_message(cn, in, "you were using");
						ch[cn].worn[n] = 0;
						it[in].used = USE_EMPTY;
					}
					else
					{
						age_message(cn, in, "you are using");
					}
				}
			}
		}
	}

	/* age item under mouse cursor (held) */
	in = ch[cn].citem;
	if (in && !(in & 0x80000000))
	{
		if (it[in].active)
		{
			act = 1;
		}
		else
		{
			act = 0;
		}

		if ((act==0 && (it[in].flags & IF_ALWAYSEXP1)) || (act==1 && (it[in].flags & IF_ALWAYSEXP2)))
		{
			it[in].current_age[act]++;
			if (it[in].flags & IF_LIGHTAGE)
			{
				lightage(in, 1);
			}
			if (item_age(in))
			{
				must_update = 1;
				if (it[in].damage_state==5)
				{
					age_message(cn, in, "you were using");
					ch[cn].citem = 0;
					it[in].used  = USE_EMPTY;
				}
				else
				{
					age_message(cn, in, "you are using");
				}
			}
		}
	}
	if (must_update)
	{
		do_update_char(cn);
	}
}

static int may_deactivate(int in)
{
	int n, m, in2;

	if (it[in].driver!=IDR_CREATEITEM)
	{
		return( 1);
	}

	for (n = 1; n<10; n++)
	{
		if ((m = it[in].data[n])==0)
		{
			return( 1);
		}
		if ((in2 = world.map[m].it)==0)
		{
			return( 0);
		}
		if (it[in2].driver!=IDR_MINEWALLFAST)
		{
			return( 0);
		}
	}
	return(1);
}

static void spiderweb(int in)
{
	int n, cn;

	if (it[in].active)
	{
		return;
	}
	if (RANDOM(60))
	{
		return;
	}

	for (n = 1; n<4; n++)
	{
		if ((cn = it[in].data[n])==0 || ch[cn].data[0]!=in || ch[cn].used==USE_EMPTY || (ch[cn].flags & CF_BODY))
		{
			cn = pop_create_char(CT_SPIDER1ST + RANDOM(3), 0);
			if (!cn)
			{
				continue;
			}
			ch[cn].flags &= ~CF_RESPAWN;
			ch[cn].data[0]  = in;
			ch[cn].data[NPD_RESTPOS] = it[in].x + it[in].y * MAPX;
			ch[cn].data[NPD_RANDWALK] = TICKS * 60 * 2;
			ch[cn].data[NPD_RANDWALKDIST] = 8;
			ch[cn].dir = 1;
			if (!god_drop_char_fuzzy(cn, it[in].x, it[in].y))
			{
				god_destroy_items(cn);
				ch[cn].used = USE_EMPTY;
			}
			else
			{
				it[in].data[n] = cn;
			}
			break;
		}
	}
}

static void greenlingball(int in)
{
	int n, cn;

	if (it[in].active)
	{
		return;
	}
	if (RANDOM(20))
	{
		return;
	}

	for (n = 1; n<4; n++)
	{
		if ((cn = it[in].data[n])==0 || ch[cn].data[0]!=in || ch[cn].used==USE_EMPTY || (ch[cn].flags & CF_BODY))
		{
			cn = pop_create_char(CT_GREENLING1ST + it[in].data[IDD_GREENBALL_KIND], 0);
			if (!cn)
			{
				continue;
			}
			ch[cn].flags &= ~CF_RESPAWN;
			ch[cn].data[0]  = in;
			ch[cn].data[NPD_RESTPOS] = it[in].x + it[in].y * MAPX;
			ch[cn].data[NPD_RANDWALK] = TICKS * 60 * 2;
			ch[cn].data[NPD_RANDWALKDIST] = 8;
			ch[cn].dir = 1;
			if (!god_drop_char_fuzzy(cn, it[in].x, it[in].y))
			{
				god_destroy_items(cn);
				ch[cn].used = USE_EMPTY;
			}
			else
			{
				it[in].data[n] = cn;
			}
			break;
		}
	}
}

static void expire_driver(int in)
{
	const ItemBehaviour &behaviour = item_behaviour(it[in].driver);

	if (behaviour.expire)
	{
		behaviour.expire(in);
	}
	else
	{
		xlog("unknown expire driver %d for item %s (%d)\n",
		     it[in].driver, it[in].name, in);
	}
}

#define EXP_TIME (MAPY/4)

static void item_tick_expire(void)
{
	static int y = 0;
	int x, in, m, act, cn;

	for (x = 0, m = y * MAPX; x<MAPX; x++, m++)
	{
		if ((in = world.map[m].it)!=0)
		{
			if ((it[in].flags & IF_REACTIVATE) && !it[in].active)
			{
				if (!world.map[m].ch && !world.map[m].to_ch)
				{
					it[in].active = it[in].duration;
					if (it[in].light[0]!=it[in].light[1])
					{
						do_add_light(x, y, it[in].light[1] - it[in].light[0]);
					}
				}
			}
			// active and expire
			if (it[in].active && it[in].active!=0xffffffff)
			{
				if (it[in].active<=EXP_TIME)
				{
					if (may_deactivate(in) && !world.map[m].ch && !world.map[m].to_ch)
					{
						use_driver(0, in, 0);
						it[in].active = 0;
						if (it[in].light[0]!=it[in].light[1])
						{
							do_add_light(x, y, it[in].light[0] - it[in].light[1]);
						}
					}
				}
				else
				{
					it[in].active -= EXP_TIME;
				}
			}

			// legacy drivers, replace by IF_EXPIREPROC!
			if (it[in].driver==IDR_PENTAGRAM)
			{
				pentagram(in);
			}
			if (it[in].driver==IDR_SPIDERWEB)
			{
				spiderweb(in);
			}
			if (it[in].driver==IDR_GREENBALL)
			{
				greenlingball(in);
			}

			if (it[in].flags & IF_EXPIREPROC)
			{
				expire_driver(in);
			}

			if (!(it[in].flags & IF_TAKE) && it[in].driver!=IDR_TOMB)
			{
				goto noexpire;
			}
			if ((world.map[m].flags & MF_NOEXPIRE) && it[in].driver!=IDR_TOMB)
			{
				goto noexpire;                                                  // yuck!
			}
			if (it[in].driver==IDR_TRAP)
			{
				goto noexpire;
			}

			if (it[in].flags & IF_NOEXPIRE)
			{
				goto noexpire;
			}

			if (it[in].active)
			{
				act = 1;
			}
			else
			{
				act = 0;
			}

			it[in].current_age[act] += EXP_TIME;      // each place is only checked every MAPY ticks
			                                          // so we add MAPY instead of one

			if (it[in].flags & IF_LIGHTAGE)
			{
				lightage(in, EXP_TIME);
			}


			if (item_age(in) && it[in].damage_state==5)
			{
				if (it[in].light[act])
				{
					do_add_light(x, y, -it[in].light[act]);
				}
				world.map[m].it = 0;
				it[in].used = USE_EMPTY;
				world.globals->expire_cnt++;

				if (it[in].driver==IDR_TOMB)   // tomb
				{
					int co, temp;

					co = it[in].data[IDD_TOMB_BODY];
					temp = ch[co].temp;

					god_destroy_items(co);
					ch[co].used = USE_EMPTY;

					if (temp && (ch[co].flags & CF_RESPAWN))
					{
						if (temp==CT_RATLINGKING || temp==CT_GREENLINGKING)
						{
							fx_add_effect(FX_RESPAWNTIMER, TICKS * 60 * 20 + RANDOM(TICKS * 60 * 5), world.char_templates[temp].x, world.char_templates[temp].y, temp);
						}
						else
						{
							fx_add_effect(FX_RESPAWNTIMER, TICKS * 60 * 1 + RANDOM(TICKS * 60 * 1), world.char_templates[temp].x, world.char_templates[temp].y, temp);
						}
						xlog("respawn %d (%s): YES", co, ch[co].name);
					}
					else
					{
						xlog("respawn %d (%s): NO", co, ch[co].name);
					}
				}
			}
		}

noexpire:
		// checker
		if ((cn = world.map[m].ch)!=0)
		{
			if (ch[cn].x!=x || ch[cn].y!=y || ch[cn].used!=USE_ACTIVE)
			{
				xlog("world.map[%d,%d].ch reset from %d (%s) to 0", x, y, cn, ch[cn].reference);
				world.map[m].ch = 0;
				world.globals->lost_cnt++;
			}
		}
		if ((cn = world.map[m].to_ch)!=0)
		{
			if (ch[cn].tox!=x || ch[cn].toy!=y || ch[cn].used!=USE_ACTIVE)
			{
				xlog("world.map[%d,%d].to_ch reset from %d (%s) to 0", x, y, cn, ch[cn].reference);
				world.map[m].to_ch = 0;
				world.globals->lost_cnt++;
			}
		}
		if ((in = world.map[m].it)!=0)
		{
			if (it[in].x!=x || it[in].y!=y || it[in].used!=USE_ACTIVE)
			{
				xlog("world.map[%d,%d].it reset from %d (%s) to 0", x, y, in, it[in].reference);
				world.map[m].it = 0;
				world.globals->lost_cnt++;
			}
		}
	}

	y++;
	if (y>=MAPY)
	{
		world.globals->expire_run++;
		world.globals->lost_run++;
		y = 0;
	}
}

static void item_tick_gc(void)
{
	static int off = 0, cnt = 0;
	int n, m, cn, z, in2;

	m = min(off + 256, MAXITEM);

	for (n = off; n<m; n++)
	{
		if (it[n].used==USE_EMPTY)
		{
			continue;
		}
		cnt++;

		// hack: make reset seyan swords unuable
		if (it[n].driver==IDR_SEYANSWORD && !it[n].data[IDD_SEYANSWORD_OWNER])
		{
			struct item tmp;

			tmp = world.item_templates[IT_SEYANSWORD_VOID];
			tmp.x = it[n].x;
			tmp.y = it[n].y;
			tmp.carried = it[n].carried;
			tmp.temp = IT_SEYANSWORD_VOID;
			it[n] = tmp;
			it[n].flags |= IF_UPDATE;

			cn = it[n].carried;

			if (cn)
			{
				do_update_char(cn);
			}

			xlog("reset sword from %s (%d)", ch[cn].name, cn);
		}

		if ((cn = it[n].carried)!=0)
		{
			if (IS_SANECHAR(cn) && ch[cn].used)
			{
				for (z = 0; z<40; z++)
				{
					if (ch[cn].item[z]==(unsigned int)n)
					{
						break;
					}
				}
				if (z<40)
				{
					continue;
				}
				for (z = 0; z<20; z++)
				{
					if (ch[cn].worn[z]==(unsigned int)n)
					{
						break;
					}
					if (ch[cn].spell[z]==(unsigned int)n)
					{
						break;
					}
				}
				if (z<20)
				{
					continue;
				}
				if (ch[cn].citem==(unsigned int)n)
				{
					continue;
				}
				if (ch[cn].flags & CF_PLAYER)
				{
					for (z = 0; z<62; z++)
					{
						if (ch[cn].depot[z]==(unsigned int)n)
						{
							break;
						}
					}
					if (z<62)
					{
						continue;
					}
				}
			}
		}
		else
		{
			in2 = world.map[it[n].x + it[n].y * MAPX].it;
			if (in2==n)
			{
				continue;
			}
		}
		xlog("Garbage: Item %d (%s) (%d, %d,%d)", n, it[n].reference, it[n].carried, it[n].x, it[n].y);
		it[n].used = USE_EMPTY;
		world.globals->gc_cnt++;
	}
	off += 256;
	if (off>=MAXITEM)
	{
		off = 0;
		world.globals->item_cnt = cnt;
		world.globals->gc_run++;
		cnt = 0;
	}
}

void item_tick(void)
{
	item_tick_expire();
	item_tick_expire();
	item_tick_expire();
	item_tick_expire();
	item_tick_gc();
}
