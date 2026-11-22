/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Items that bring NPCs into the world: crystals, skulls, spawn points, graves, prisoners, gargoyle and grolm figures. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "server.h"
#include "items.h"
#include "funcs.h"

static int use_crystal_sub(int cn, int in)
{
	int group, n, cnt, cc, base, pts = 0, m, z, tmp, sbase, miss = 0;
	static int temps[6] = {CT_MERCENARY_M, CT_HARAKIM_M, CT_MERCENARY_F, CT_HARAKIM_F, CT_SKELETON_RACE, CT_GHOST_RACE};        // (sic: not templars)
	int baseg[20] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

	group = world.items[in].data[IDD_CRYSTAL_GROUP];

	for (n = 1, cnt = 0; n<MAXCHARS; n++)
	{
		if (ch[n].used==USE_ACTIVE && !(ch[n].flags & CF_BODY) && ch[n].data[CHD_GROUP]==group)
		{
			base = ch[n].data[0];
			if (base>99)
			{
				base = 99;
			}
			baseg[base / 5]++;
			cnt++;
		}
	}

	miss = world.items[in].data[IDD_CRYSTAL_COUNT] - cnt;
	if (miss<=0)
	{
		return( 0);
	}

	for (n = 0, sbase = 0, tmp = 999; n<20; n++)
	{
		if (baseg[n]<tmp)
		{
			tmp = baseg[n];
			sbase = n;
		}
	}

	xlog("Randoms: smallest base is %d with %d (miss=%d)", sbase, tmp, miss);

	tmp = temps[RANDOM(6)];

	cc = god_create_char(tmp, 0);
	if (!god_drop_char_fuzzy(cc, world.items[in].x, world.items[in].y))
	{
		xlog("use_crystal (%d,%d): drop_char failed", world.items[in].x, world.items[in].y);
		ch[cc].used = USE_EMPTY;
		return(0);
	}

	ch[cc].data[CHD_GROUP] = group;


	do
	{
		m = RANDOM(64) + 128 + (RANDOM(64) + 64) * MAPX;
	}
	while (!plr_check_target(m));

	ch[cc].goto_x = m % MAPX;
	ch[cc].goto_y = m / MAPX;
	ch[cc].data[NPD_RANDWALK] = 18 * 20;
	ch[cc].data[NPD_MAKELIGHT] = 1;

	strcpy(ch[cc].text[0], "Yes! Die, %s!");
	strcpy(ch[cc].text[1], "Yahoo! An enemy! Prepare to die, %s!");
	strcpy(ch[cc].text[3], "Thank you %s! Everything is better than being here.");
	ch[cc].data[NPD_DEATHTALK] = 33;

	base = sbase * 5 + RANDOM(5);
	ch[cc].data[0] = base;

	for (n = 0; n<5; n++)
	{
		tmp = base + RANDOM(15);
		tmp = tmp * 3 / max(1, ch[cc].attrib[n][3]);
		ch[cc].attrib[n][0] = max(10, min(ch[cc].attrib[n][2], tmp));
	}

	for (n = 0; n<50; n++)
	{
		tmp = base + RANDOM(15);
		tmp = tmp * 3 / max(1, ch[cc].skill[n][3]);
		if (ch[cc].skill[n][2])
		{
			ch[cc].skill[n][0] = min(ch[cc].skill[n][2], tmp);
		}
	}

	ch[cc].hp[0]   = max(50, min(ch[cc].hp[2], base * 5 + RANDOM(50)));
	ch[cc].end[0]  = max(50, min(ch[cc].end[2], base * 5 + RANDOM(50)));
	ch[cc].mana[0] = max(50, min(ch[cc].mana[2], base * 5 + RANDOM(50)));

	// calculate experience
	for (z = 0; z<5; z++)
	{
		for (m = 10; m<ch[cc].attrib[z][0]; m++)
		{
			pts += attrib_needed(m, 3);
		}
	}

	for (m = 50; m<ch[cc].hp[0]; m++)
	{
		pts += hp_needed(m, 3);
	}

	for (m = 50; m<ch[cc].end[0]; m++)
	{
		pts += end_needed(m, 2);
	}

	for (m = 50; m<ch[cc].mana[0]; m++)
	{
		pts += mana_needed(m, 3);
	}

	for (z = 0; z<50; z++)
	{
		for (m = 1; m<ch[cc].skill[z][0]; m++)
		{
			pts += skill_needed(m, 2);
		}
	}

	ch[cc].points_tot = pts;
	ch[cc].gold  = base * base + 1;
	ch[cc].a_hp  = 999999;
	ch[cc].a_end = 999999;
	if (ch[cc].skill[SK_MEDIT][0]>0)
	{
		ch[cc].a_mana = 1000000;
	}
	else
	{
		ch[cc].a_mana = RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * RANDOM(4) * 100;
	}

	ch[cc].alignment = -RANDOM(7500);

	xlog("Created %s (%d) with base %d in Random Dungeon", ch[cc].name, cc, base);

	if (ch[cc].attrib[AT_AGIL][0]>=90 && ch[cc].attrib[AT_STREN][0]>=90)   // titanium
	{
		tmp = ch[cc].worn[WN_HEAD] = pop_create_item(94, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_BODY] = pop_create_item(95, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_ARMS] = pop_create_item(98, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_LEGS] = pop_create_item(97, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_FEET] = pop_create_item(99, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_CLOAK] = pop_create_item(96, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].attrib[AT_AGIL][0]>=72 && ch[cc].attrib[AT_STREN][0]>=72)     //crystal
	{
		tmp = ch[cc].worn[WN_HEAD] = pop_create_item(75, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_BODY] = pop_create_item(76, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_ARMS] = pop_create_item(79, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_LEGS] = pop_create_item(78, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_FEET] = pop_create_item(80, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_CLOAK] = pop_create_item(77, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].attrib[AT_AGIL][0]>=40 && ch[cc].attrib[AT_STREN][0]>=40)     //gold
	{
		tmp = ch[cc].worn[WN_HEAD] = pop_create_item(69, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_BODY] = pop_create_item(71, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_ARMS] = pop_create_item(73, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_LEGS] = pop_create_item(72, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_FEET] = pop_create_item(74, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_CLOAK] = pop_create_item(70, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].attrib[AT_AGIL][0]>=24 && ch[cc].attrib[AT_STREN][0]>=24)     //steel
	{
		tmp = ch[cc].worn[WN_HEAD] = pop_create_item(63, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_BODY] = pop_create_item(65, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_ARMS] = pop_create_item(67, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_LEGS] = pop_create_item(66, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_FEET] = pop_create_item(68, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_CLOAK] = pop_create_item(64, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].attrib[AT_AGIL][0]>=16 && ch[cc].attrib[AT_STREN][0]>=16)     //bronze
	{
		tmp = ch[cc].worn[WN_HEAD] = pop_create_item(57, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_BODY] = pop_create_item(59, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_ARMS] = pop_create_item(61, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_LEGS] = pop_create_item(60, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_FEET] = pop_create_item(62, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_CLOAK] = pop_create_item(58, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].attrib[AT_AGIL][0]>=12 && ch[cc].attrib[AT_STREN][0]>=12)     //leather
	{
		tmp = ch[cc].worn[WN_HEAD] = pop_create_item(51, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_BODY] = pop_create_item(53, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_ARMS] = pop_create_item(55, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_LEGS] = pop_create_item(54, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_FEET] = pop_create_item(56, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_CLOAK] = pop_create_item(52, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].attrib[AT_AGIL][0]>=10 && ch[cc].attrib[AT_STREN][0]>=10)     //cloth
	{
		tmp = ch[cc].worn[WN_HEAD] = pop_create_item(39, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_BODY] = pop_create_item(42, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_ARMS] = pop_create_item(44, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_LEGS] = pop_create_item(43, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_FEET] = pop_create_item(41, cc);
		world.items[tmp].carried = cc;
		tmp = ch[cc].worn[WN_CLOAK] = pop_create_item(40, cc);
		world.items[tmp].carried = cc;
	}

	if (ch[cc].skill[SK_TWOHAND][0]>=60 && ch[cc].attrib[AT_AGIL][0]>=50 && ch[cc].attrib[AT_STREN][0]>=75)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(125, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_TWOHAND][0]>=45 && ch[cc].attrib[AT_AGIL][0]>=40 && ch[cc].attrib[AT_STREN][0]>=60)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(38, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_TWOHAND][0]>=30 && ch[cc].attrib[AT_AGIL][0]>=30 && ch[cc].attrib[AT_STREN][0]>=40)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(37, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_TWOHAND][0]>=15 && ch[cc].attrib[AT_AGIL][0]>=20 && ch[cc].attrib[AT_STREN][0]>=24)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(36, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_TWOHAND][0]>=1 && ch[cc].attrib[AT_AGIL][0]>=10 && ch[cc].attrib[AT_STREN][0]>=12)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(35, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_SWORD][0]>=60 && ch[cc].attrib[AT_AGIL][0]>=32 && ch[cc].attrib[AT_STREN][0]>=56)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(524, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_SWORD][0]>=45 && ch[cc].attrib[AT_AGIL][0]>=24 && ch[cc].attrib[AT_STREN][0]>=48)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(34, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_SWORD][0]>=30 && ch[cc].attrib[AT_AGIL][0]>=16 && ch[cc].attrib[AT_STREN][0]>=32)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(33, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_SWORD][0]>=15 && ch[cc].attrib[AT_AGIL][0]>=12 && ch[cc].attrib[AT_STREN][0]>=16)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(32, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_SWORD][0]>=1 && ch[cc].attrib[AT_AGIL][0]>=8 && ch[cc].attrib[AT_STREN][0]>=8)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(31, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_DAGGER][0]>=60 && ch[cc].attrib[AT_AGIL][0]>=30 && ch[cc].attrib[AT_STREN][0]>=18)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(523, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_DAGGER][0]>=45 && ch[cc].attrib[AT_AGIL][0]>=24 && ch[cc].attrib[AT_STREN][0]>=14)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(30, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_DAGGER][0]>=30 && ch[cc].attrib[AT_AGIL][0]>=16 && ch[cc].attrib[AT_STREN][0]>=10)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(29, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_DAGGER][0]>=15 && ch[cc].attrib[AT_AGIL][0]>=12 && ch[cc].attrib[AT_STREN][0]>=8)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(28, cc);
		world.items[tmp].carried = cc;
	}
	else if (ch[cc].skill[SK_DAGGER][0]>=1 && ch[cc].attrib[AT_AGIL][0]>=1 && ch[cc].attrib[AT_STREN][0]>=1)
	{
		tmp = ch[cc].worn[WN_RHAND] = pop_create_item(27, cc);
		world.items[tmp].carried = cc;
	}

	if (RANDOM(30)==0 && base>5)
	{
		god_give_char(tmp = god_create_item(RANDOM(2) + 273), cc);
		xlog("  got %s", world.items[tmp].name);
	}

	if (RANDOM(60)==0 && base>15)
	{
		god_give_char(tmp = god_create_item(RANDOM(2) + 192), cc);
		xlog("  got %s", world.items[tmp].name);
	}

	if (RANDOM(150)==0 && base>20)
	{
		god_give_char(tmp = god_create_item(RANDOM(9) + 181), cc);
		xlog("  got %s", world.items[tmp].name);
	}

	do_update_char(cc);

	return(miss);
}

int use_crystal(int cn, int in)
{
	int cnt = 0;

	while (use_crystal_sub(cn, in)>4 && cnt<4)
	{
		cnt++;
	}

	if (!cnt)
	{
		return( 1);
	}
	else
	{
		return( 0);
	}
}

int use_mine_respawn(int cn, int in)
{
	int group, n, cnt, cc, m, tmp, in2, maxcnt;

	group = world.items[in].data[IDD_SKULL_GROUP];
	tmp = world.items[in].data[IDD_SKULL_TEMPLATE];
	maxcnt = world.items[in].data[IDD_SKULL_MAX];

	for (n = 3; n<10; n++)
	{
		if ((m = world.items[in].data[n])==0)
		{
			break;
		}
		if ((in2 = world.map[m].it)==0)
		{
			return( 0);
		}
		if (world.items[in2].driver!=IDR_MINEWALLFAST)
		{
			return( 0);
		}
	}

	for (n = 1, cnt = 0; n<MAXCHARS; n++)
	{
		if (ch[n].used==USE_ACTIVE && !(ch[n].flags & CF_BODY) && ch[n].data[CHD_GROUP]==group)
		{
			cnt++;
		}
	}

	if (cnt>maxcnt)
	{
		return( 0);
	}

	cc = pop_create_char(tmp, 0);
	if (!god_drop_char_fuzzy(cc, world.items[in].x, world.items[in].y))
	{
		xlog("mine_respawn (%d,%d): drop_char failed", world.items[in].x, world.items[in].y);
		ch[cc].used = USE_EMPTY;
		return(0);
	}

	do_update_char(cc);

	return(1);
}

int use_spawn(int cn, int in)
{
	int in2, temp;

	if (world.items[in].active)
	{
		return( 0);
	}

	if (cn && world.items[in].data[IDD_SPAWN_NEEDS])
	{
		if (!(in2 = ch[cn].citem) || (in2 & 0x80000000))
		{
			return( 0);
		}
		if (world.items[in2].temp!=world.items[in].data[IDD_SPAWN_NEEDS])
		{
			return( 0);
		}
		world.items[in2].used = USE_EMPTY;
		ch[cn].citem = 0;
	}

	if ((temp = world.items[in].data[IDD_SPAWN_TEMPLATE])!=0)
	{
		fx_add_effect(FX_RESPAWNTIMER, TICKS * 10, world.char_templates[temp].x, world.char_templates[temp].y, temp);
	}

	return(1);
}

int use_grave(int cn, int in)
{
	int cc;

	// get previously spawned character
	cc = world.items[in].data[IDD_GRAVE_SPAWNED];
	// still alive? then don't spawn new one
	if (ch[cc].data[0]==in && !(ch[cc].flags & CF_BODY) && ch[cc].used)
	{
		return( 1);
	}

	cc = pop_create_char(CT_UNDEAD, 0);
	if (!god_drop_char_fuzzy(cc, world.items[in].x, world.items[in].y))
	{
		god_destroy_items(cc);
		ch[cc].used = USE_EMPTY;
		return(1);
	}

	// create link between item and character
	ch[cc].data[0] = in;
	world.items[in].data[IDD_GRAVE_SPAWNED] = cc;

	return(1);
}

int use_gargoyle(int cn, int in)
{
	int cc;

	if (!cn)
	{
		return( 0);
	}
	if (!world.items[in].carried)
	{
		return( 0);
	}

	cc = god_create_char(325, 1);
	if (!god_drop_char_fuzzy(cc, ch[cn].x, ch[cn].y))
	{
		ch[cc].used = USE_EMPTY;
		do_char_log(cn, 0, "The Gargoyle could not materialize.\n");
		return(0);
	}

	god_take_from_char(in, cn);
	world.items[in].used = USE_EMPTY;

	ch[cc].data[CHD_GROUP] = 65536 + cn;                       // set group
	ch[cc].data[NPD_HELPGROUP] = 65536 + cn;                       // protect all other members of this group

	ch[cc].data[CHD_MASTER] = cn;                             // obey and protect char
	ch[cc].data[NPD_FOLLOW] = cn;                             // follow char
	ch[cc].data[NPD_DIEAT] = world.globals->ticker + (TICKS * 60 * 15);    // self destruction

	return(1);
}

int use_grolm(int cn, int in)
{
	int cc;

	if (!cn)
	{
		return( 0);
	}
	if (!world.items[in].carried)
	{
		return( 0);
	}

	cc = god_create_char(577, 1);
	if (!god_drop_char_fuzzy(cc, ch[cn].x, ch[cn].y))
	{
		ch[cc].used = USE_EMPTY;
		do_char_log(cn, 0, "The Grolm could not materialize.\n");
		return(0);
	}

	god_take_from_char(in, cn);
	world.items[in].used = USE_EMPTY;

	ch[cc].data[CHD_GROUP] = 65536 + cn;                       // set group
	ch[cc].data[NPD_HELPGROUP] = 65536 + cn;                       // protect all other members of this group

	ch[cc].data[CHD_MASTER] = cn;                             // obey and protect char
	ch[cc].data[NPD_FOLLOW] = cn;                             // follow char
	ch[cc].data[NPD_DIEAT] = world.globals->ticker + (TICKS * 60 * 15);    // self destruction

	return(1);
}

int use_create_npc(int cn, int in)
{
	int co;

	if (world.items[in].active)
	{
		return( 0);
	}
	if (!cn)
	{
		return( 0);
	}

	co = pop_create_char(world.items[in].data[IDD_PRISONER_TEMPLATE], 0);
	if (!co)
	{
		return( 0);
	}

	if (!god_drop_char_fuzzy(co, world.items[in].x, world.items[in].y))
	{
		god_destroy_items(co);
		ch[co].used = USE_EMPTY;
		return(0);
	}

	ch[co].data[0] = cn;

	return(1);
}
