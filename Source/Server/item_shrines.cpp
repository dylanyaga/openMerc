/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Shrines: stat shrines, kill-undead, Seyan'Du, Lab 8, the shrine of change. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "server.h"
#include "items.h"
#include "funcs.h"

int use_shrine(int cn, int in)
{
	int in2, val, rank, m;

	if (!cn)
	{
		return( 0);
	}

	if ((in2 = ch[cn].citem)==0)
	{
		do_char_log(cn, 1, "You get the feeling that it would be apropriate to give the gods a present.\n");
		return(0);
	}

	if (IS_SANEITEM(in2) && (strcmp(world.items[in2].description, "ONE FIRE POINT")==0 || strcmp(world.items[in2].description, "ONE FAKE POINT")==0))
	{
		int better = 0, worse = 0, equal = 0, bestval = 0, bestcn = 0, bestcount = 0;

		if (strcmp(world.items[in2].description, "ONE FIRE POINT")==0)
		{
			ch[cn].data[CHD_FIREPOINTS]++;
			do_char_log(cn, 1, "One fire point accounted for. You now have %d fire points.\n", ch[cn].data[CHD_FIREPOINTS]);
		}
		else
		{
			do_char_log(cn, 1, "Err, that's a fake point. You have %d fire points.\n", ch[cn].data[CHD_FIREPOINTS]);
		}

		world.items[in2].used = USE_EMPTY;
		ch[cn].citem = 0;

		for (m = 1; m<MAXCHARS; m++)
		{
			if (!IS_USEDCHAR(m))
			{
				continue;
			}
			if (!IS_SANEPLAYER(m))
			{
				continue;
			}
			if (!ch[m].data[CHD_FIREPOINTS])
			{
				continue;
			}

			if (ch[m].data[CHD_FIREPOINTS]>ch[cn].data[CHD_FIREPOINTS])
			{
				better++;
			}
			else if (ch[m].data[CHD_FIREPOINTS]<ch[cn].data[CHD_FIREPOINTS])
			{
				worse++;
			}
			else
			{
				equal++;
			}
			if (ch[m].data[CHD_FIREPOINTS]>bestval)
			{
				bestval = ch[m].data[CHD_FIREPOINTS];
				bestcn  = m;
				bestcount = 0;
			}
			if (ch[m].data[CHD_FIREPOINTS]==bestval)
			{
				bestcount++;
			}
		}
		if (equal>1)
		{
			do_char_log(cn, 1, "Your rank is %d, there are %d participating players of the same rank, %d are worse.\n", better + 1, equal - 1, worse);
		}
		else
		{
			do_char_log(cn, 1, "Your rank is %d and %d participating players are worse.\n", better + 1, worse);
		}

		do_char_log(cn, 1, " \n");

		if (bestcount==1)
		{
			do_char_log(cn, 1, "First place holder is %s with %d fire points.\n", ch[bestcn].name, bestval);
		}
		else
		{
			do_char_log(cn, 1, "First place is shared by %d players, all with %d fire points:\n", bestcount, bestval);
			do_char_log(cn, 1, " \n");
			for (m = 1; m<MAXCHARS; m++)
			{
				if (!IS_USEDCHAR(m))
				{
					continue;
				}
				if (!IS_SANEPLAYER(m))
				{
					continue;
				}
				if (!ch[m].data[CHD_FIREPOINTS])
				{
					continue;
				}

				if (ch[m].data[CHD_FIREPOINTS]==bestval)
				{
					do_char_log(cn, 1, "%s\n", ch[m].name);
				}
			}
		}
		do_char_log(cn, 1, " \n");


		return(0);
	}

	if (in2 & 0x80000000)
	{
		val = in2 & 0x7fffffff;
		ch[cn].citem = 0;
	}
	else
	{
		val = world.items[in2].value;
		if (world.items[in2].flags & IF_UNIQUE)
		{
			val *= 4;
		}
		world.items[in2].used = USE_EMPTY;
		ch[cn].citem = 0;
	}

	rank = points2rank(ch[cn].points_tot) + 1;
	rank = rank * rank * rank * 4;
	val += RANDOM(val + 1);

//      do_char_log(cn,2,"rank=%d, val=%d\n",rank,val);

	if (val>=rank)
	{
		if (ch[cn].a_mana<ch[cn].mana[5] * 1000)
		{
			ch[cn].a_mana = ch[cn].mana[5] * 1000;
			do_char_log(cn, 0, "You feel the hand of the Goddess of Magic touch your mind.\n");
			fx_add_effect(FX_GOODMAGIC, 0, ch[cn].x, ch[cn].y, 0);
		}

		if (val>=rank * 64)
		{
//                      ch[cn].luck+=64;
			do_char_log(cn, 1, "The gods are madly in love with your offer.\n");
		}
		else if (val>=rank * 32)
		{
//                      ch[cn].luck+=32;
			do_char_log(cn, 1, "The gods love your offer very much.\n");
		}
		else if (val>=rank * 16)
		{
//                      ch[cn].luck+=16;
			do_char_log(cn, 1, "The gods love your offer.\n");
		}
		else if (val>=rank * 8)
		{
//                      ch[cn].luck+=8;
			do_char_log(cn, 1, "The gods are very pleased with your offer.\n");
		}
		else if (val>=rank * 4)
		{
//                      ch[cn].luck+=4;
			do_char_log(cn, 1, "The gods are pleased with your offer.\n");
		}
		else if (val>=rank * 2)
		{
//                      ch[cn].luck+=2;
			do_char_log(cn, 1, "The gods deemed your offer apropriate.\n");
		}
		else
		{
			do_char_log(cn, 1, "The gods accepted your offer.\n");
		}
		if (val && rank)
		{
			m = val / rank;
			ch[cn].luck += m;
			if (in2 & 0x80000000)
			{
				chlog(cn, "Increased luck by %d to %d for %dG %dS", m, ch[cn].luck, val / 100, val % 100);
			}
			else
			{
				chlog(cn, "Increased luck by %d to %d for %dG %dS (%s)", m, ch[cn].luck, val / 100, val % 100, world.items[in2].name);
			}
		}
	}
	else
	{
		if (val<rank / 8)
		{
			do_char_log(cn, 1, "You have angered the gods with your unworthy gift.\n");
			ch[cn].luck -= 2;
		}
		else if (val<rank / 4)
		{
			do_char_log(cn, 1, "The gods sneer at your gift.\n");
			ch[cn].luck--;
		}
		else if (val<rank / 2)
		{
			do_char_log(cn, 1, "The gods think you're cheap.\n");
		}
		else
		{
			do_char_log(cn, 1, "You feel that it takes more than this to please the gods.\n");
		}
	}

	do_char_log(cn, 1, " \n");

	if (ch[cn].luck<-10000)
	{
		do_char_log(cn, 1, "You feel that the gods are mad at you.\n");
	}
	else if (ch[cn].luck<0)
	{
		do_char_log(cn, 1, "You feel that the gods are angry at you.\n");
	}
	else if (ch[cn].luck<100)
	{
		do_char_log(cn, 1, "You feel that the gods stance towards you is neutral.\n");
	}
	else if (ch[cn].luck<1000)
	{
		do_char_log(cn, 1, "You feel that the gods are pleased with you.\n");
	}
	else
	{
		do_char_log(cn, 1, "You feel that the gods are very fond of you.\n");
	}

	return(1);
}

int use_kill_undead(int cn, int in)
{
	int x, y, co;

	if (!cn)
	{
		return( 0);
	}

	if (ch[cn].worn[WN_RHAND]!=(unsigned int)in)
	{
		return( 0);
	}

	fx_add_effect(FX_CASTERMAGIC, 0, ch[cn].x, ch[cn].y, 0);

	for (y = ch[cn].y - 8; y<ch[cn].y + 8; y++)
	{
		if (y<1 || y>=MAPY)
		{
			continue;
		}
		for (x = ch[cn].x - 8; x<ch[cn].x + 8; x++)
		{
			if (x<1 || x>=MAPX)
			{
				continue;
			}
			if ((co = world.map[x + y * MAPX].ch)!=0)
			{
				if (ch[co].flags & CF_UNDEAD)
				{
					do_hurt(cn, co, 500, 2);
					fx_add_effect(FX_EVILMAGIC, 0, ch[co].x, ch[co].y, 0);
				}
			}
		}
	}

	item_damage_worn(cn, WN_RHAND, 500);

	return(1);
}

int use_seyan_shrine(int cn, int in)
{
	struct item tmp;
	int in2, n, bits;
	unsigned int bit;

	if (!cn)
	{
		return( 0);
	}

	if (!(ch[cn].kindred & KIN_SEYAN_DU))
	{
		do_char_log(cn, 0, "You have the feeling you're in the wrong place here.\n");
		return(0);
	}

	// remove old sword if necessary
	if (!(in2 = ch[cn].worn[WN_RHAND]) || world.items[in2].driver!=IDR_SEYANSWORD || world.items[in2].data[IDD_SEYANSWORD_OWNER]!=(unsigned int)cn)
	{
		for (n = 1; n<MAXITEM; n++)
		{
			if (world.items[n].used!=USE_ACTIVE)
			{
				continue;
			}
			if (world.items[n].driver!=IDR_SEYANSWORD)
			{
				continue;
			}
			if (world.items[n].data[IDD_SEYANSWORD_OWNER]!=(unsigned int)cn)
			{
				continue;
			}

			tmp = world.item_templates[IT_SEYANSWORD_VOID];
			tmp.x = world.items[n].x;
			tmp.y = world.items[n].y;
			tmp.carried = world.items[n].carried;
			tmp.temp = IT_SEYANSWORD_VOID;
			world.items[n] = tmp;
			world.items[n].flags |= IF_UPDATE;
		}

		if (ch[cn].luck<50)
		{
			do_char_log(cn, 0, "Kwai, the great goddess of war, deemed you unworthy to receive a new blade.\n");
			return(0);
		}

		in2 = god_create_item(IT_SEYANSWORD);
		god_give_char(in2, cn);
		world.items[in2].data[IDD_SEYANSWORD_OWNER] = cn;
		do_char_log(cn, 0, "Kwai, the great goddess of war, deemed you worthy to receive a new blade.\n");
		ch[cn].luck -= 50;
	}

	if (!(ch[cn].data[CHD_SEYANSHRINES] & world.items[in].data[IDD_SEYANSHRINE_BIT]))
	{
		ch[cn].data[CHD_SEYANSHRINES] |= world.items[in].data[IDD_SEYANSHRINE_BIT];

		do_char_log(cn, 0, "You found a new shrine of Kwai!\n");
		ch[cn].luck += 10;
	}

	for (bits = 0, bit = 1; bit; bit <<= 1)
	{
		if (ch[cn].data[CHD_SEYANSHRINES] & bit)
		{
			bits++;
		}
	}

	do_char_log(cn, 1, "You have visited %d of the 20 shrines of Kwai.\n", bits);

	world.items[in2].weapon[0] = 15 + bits * 4;
	world.items[in2].flags |= IF_UPDATE;
	world.items[in2].temp   = 0;

	sprintf(world.items[in2].description, "A huge, two-handed sword, engraved with runes and magic symbols. It bears the name %s.",
	        ch[cn].name);

	do_update_char(cn);

	return(0);
}

/* CS, 991127: Shrines in Lab 8 */
int use_lab8_shrine(int cn, int in)
{
	// data[0] = item accepted as offering
	// data[1] = item returned as gift

	int offer, gift;

	if (cn == 0)
	{
		return( 0);
	}

	if ((offer = ch[cn].citem) == 0)
	{
		do_char_log(cn, 1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
		return(0);
	}

	/* CS, 991130: Forgot to check for money here. <Slap Elrac> */
	if ((offer & 0x80000000) ||
	    (world.items[offer].temp != world.items[in].data[IDD_L8SHRINE_OFFER]))
	{
		do_char_log(cn, 1, "The Goddess only wants her property back, and rejects your offer.\n");
		return(0);
	}

	ch[cn].citem = 0;
	world.items[offer].used = USE_EMPTY;

	chlog(cn, "Offered %s at %s", world.items[offer].reference, world.items[in].reference);

	gift = god_create_item(world.items[in].data[IDD_L8SHRINE_GIFT]);
	if (!god_give_char(gift, cn))
	{
		ch[cn].citem = gift;
		world.items[gift].carried = cn;
	}
	do_char_log(cn, 1, "The Goddess has given you a %s in return!\n",
	            world.items[gift].reference);

	return(1);
}

/* CS, 991127: Shrines in Lab 8 */
int use_lab8_moneyshrine(int cn, int in)
{
	// data[0] = minimum offering accepted
	// data[1] = teleport coordinate x
	// data[2] = teleport coordinate y

	int offer;

	if (cn == 0)
	{
		return( 0);
	}

	if ((offer = ch[cn].citem) == 0)
	{
		do_char_log(cn, 1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
		return(0);
	}

	if ((offer & 0x80000000) == 0)
	{
		do_char_log(cn, 1, "Only money is accepted at this shrine.\n");
		return(0);
	}

	offer &= 0x7fffffff;
	if ((unsigned int)offer < world.items[in].data[IDD_MONEYSHRINE_PRICE])
	{
		do_char_log(cn, 1, "Your offering is not sufficient, and was rejected.\n");
		return(0);
	}

	chlog(cn, "offered %dG at %s", offer / 100, world.items[in].reference);

	ch[cn].citem = 0;
	god_transfer_char(cn, world.items[in].data[IDD_MONEYSHRINE_X], world.items[in].data[IDD_MONEYSHRINE_Y]);
	if (ch[cn].a_mana<ch[cn].mana[5] * 1000)
	{
		ch[cn].a_mana = ch[cn].mana[5] * 1000;
		do_char_log(cn, 0, "You feel the hand of the Goddess of Magic touch your mind.\n");
		fx_add_effect(FX_GOODMAGIC, 0, ch[cn].x, ch[cn].y, 0);
	}
	return(1);
}

static void change_to_archtemplar(int cn)
{
	if (ch[cn].attrib[AT_AGIL][0]<90)
	{
		do_char_log(cn, 1, "Your agility is too low. There is still room for improvement.\n");
		return;
	}
	if (ch[cn].attrib[AT_STREN][0]<90)
	{
		do_char_log(cn, 1, "Your strength is too low. There is still room for improvement.\n");
		return;
	}

	if (ch[cn].kindred & KIN_MALE)
	{
		god_minor_racechange(cn, 544);
	}
	else
	{
		god_minor_racechange(cn, 549);
	}

	do_char_log(cn, 1, "You are truly worthy to become a Archtemplar. Congratulations, %s.\n", ch[cn].name);
}

static void change_to_archharakim(int cn)
{
	if (ch[cn].attrib[AT_WILL][0]<90)
	{
		do_char_log(cn, 1, "Your willpower is too low. There is still room for improvement.\n");
		return;
	}
	if (ch[cn].attrib[AT_INT][0]<90)
	{
		do_char_log(cn, 1, "Your intuition is too low. There is still room for improvement.\n");
		return;
	}

	if (ch[cn].kindred & KIN_MALE)
	{
		god_minor_racechange(cn, 545);
	}
	else
	{
		god_minor_racechange(cn, 550);
	}

	do_char_log(cn, 1, "You are truly worthy to become a Archharakim. Congratulations, %s.\n", ch[cn].name);
}

static void change_to_warrior(int cn)
{
	if (ch[cn].attrib[AT_AGIL][0]<60)
	{
		do_char_log(cn, 1, "Your agility is too low. There is still room for improvement.\n");
		return;
	}
	if (ch[cn].attrib[AT_STREN][0]<60)
	{
		do_char_log(cn, 1, "Your strength is too low. There is still room for improvement.\n");
		return;
	}

	if (ch[cn].kindred & KIN_MALE)
	{
		god_minor_racechange(cn, 547);
	}
	else
	{
		god_minor_racechange(cn, 552);
	}

	do_char_log(cn, 1, "You are truly worthy to become a Warrior. Congratulations, %s.\n", ch[cn].name);
}

static void change_to_sorcerer(int cn)
{
	if (ch[cn].attrib[AT_WILL][0]<60)
	{
		do_char_log(cn, 1, "Your willpower is too low. There is still room for improvement.\n");
		return;
	}
	if (ch[cn].attrib[AT_INT][0]<60)
	{
		do_char_log(cn, 1, "Your intuition is too low. There is still room for improvement.\n");
		return;
	}

	if (ch[cn].kindred & KIN_MALE)
	{
		god_minor_racechange(cn, 546);
	}
	else
	{
		god_minor_racechange(cn, 551);
	}

	do_char_log(cn, 1, "You are truly worthy to become a Sorcerer. Congratulations, %s.\n", ch[cn].name);
}

int shrine_of_change(int cn, int in)
{
	int in2;

	if (!cn)
	{
		return( 0);
	}

	if (!(in2 = ch[cn].citem) || in2 & 0x80000000)
	{
		do_char_log(cn, 1, "Read the notes, my friend.\n");
		return(0);
	}

	if (world.items[in2].temp==IT_LIFEPOTION)          // potion of life
	{
		if (ch[cn].kindred & KIN_TEMPLAR)
		{
			change_to_archtemplar(cn);
		}
		else if (ch[cn].kindred & KIN_HARAKIM)
		{
			change_to_archharakim(cn);
		}
		else
		{
			do_char_log(cn, 1, "You are neither Templar nor Harakim.\n");
		}
		return(0);
	}

	if (world.items[in2].temp==IT_GREATERHEAL || world.items[in2].temp==IT_GREATERHEAL2)     // greater healing potion
	{
		if (ch[cn].kindred & KIN_MERCENARY)
		{
			change_to_warrior(cn);
		}
		else
		{
			do_char_log(cn, 1, "You are not a Mercenary.\n");
		}
		return(0);
	}

	if (world.items[in2].temp==IT_GREATERMANA || world.items[in2].temp==IT_GREATERMANA2)     // greater mana potion
	{
		if (ch[cn].kindred & KIN_MERCENARY)
		{
			change_to_sorcerer(cn);
		}
		else
		{
			do_char_log(cn, 1, "You are not a Mercenary.\n");
		}
		return(0);
	}
	do_char_log(cn, 1, "Read the notes, my friend.\n");
	return(0);
}
