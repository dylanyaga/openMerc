/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Mixing potions. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "server.h"
#include "items.h"
#include "funcs.h"

int use_mix_potion(int cn, int in)
{
	int in2, in3 = 0;

	if (cn==0)
	{
		return( 0);
	}
	if ((in2 = ch[cn].citem)==0 || (in2 & 0x80000000))
	{
		do_char_log(cn, 0, "What do you want to do with it?\n");
		return(0);
	}

	if (it[in].carried==0)
	{
		do_char_log(cn, 0, "Too difficult to do on the ground.\n");
		return( 0);
	}

	chlog(cn, "Trying to mix %s with %s", it[in].name, it[in2].name);

	if (it[in].temp==IT_FLASK)           // empty OK
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_HEALPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_MANAPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLUEPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_YELLOWPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_GREENPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_REDGREENPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLUEGREENPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_YELLOWGREENPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_YELLOWTULIPPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_GREENPOTION)      // green
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_ORANGEPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_YELLOWPOTION)      // yellow
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_ORANGEPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_BLUEPOTION)      // blue
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_BLACKPOTION)      // black
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_ORANGEPOTION)      // orange
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_LIFEPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_YELLOWGREENPOTION)      // yellow green OK
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_REDYELLOWGREENPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLUEYELLOWGREENPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_REDGREENPOTION)      // red green OK
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLUEREDGREENPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_REDYELLOWGREENPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_BLUEGREENPOTION)      // blue green OK
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLUEREDGREENPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLUEYELLOWGREENPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_BLUEYELLOWGREENPOTION)      // blue yellow green
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_AGILITYPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_BLUEREDGREENPOTION)      // blue red green
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_AGILITYPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_REDYELLOWGREENPOTION)      // jungle I
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_AGILITYPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else if (it[in].temp==IT_YELLOWTULIPPOTION)      // yellow tulip
	{
		switch(it[in2].temp)
		{
		case IT_REDFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_PURPLEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_BLUEFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_GREENFLOWER:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER1:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER2:
			in3 = IT_BLACKPOTION;
			break;
		case IT_JUNGLEFLOWER3:
			in3 = IT_BLACKPOTION;
			break;
		case IT_YELLOWTULIP:
			in3 = IT_BLACKPOTION;
			break;
		default:
			do_char_log(cn, 0, "Sorry?\n");
			return( 0);
		}
	}
	else
	{
		do_char_log(cn, 0, "Sorry?\n");
		return( 0);
	}

	in3 = god_create_item(in3);
	it[in3].flags |= IF_UPDATE;

	it[in2].used = USE_EMPTY;
	ch[cn].citem = 0;

	god_take_from_char(in, cn);
	it[in].used = USE_EMPTY;

	god_give_char(in3, cn);

	return(1);
}
