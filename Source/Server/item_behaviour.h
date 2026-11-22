/*
 * What each item driver does (struct item's driver field, IDR_* in
 * itemdrivers.h): one table entry per driver with its handlers, instead of
 * a switch per occasion. Adding a behaviour: write the handler (items.h)
 * and set it in item_behaviour.cpp's table.
 *
 * A null use handler means the driver can't be used (unknown: logged); a
 * driver whose use does nothing on purpose has use_nothing. step_off is
 * looked up only for drivers that have a step handler.
 */
#ifndef OPENMERC_ITEM_BEHAVIOUR_H
#define OPENMERC_ITEM_BEHAVIOUR_H

struct ItemBehaviour
{
	int  (*use)(int cn, int in);            /* IF_USESPECIAL items: 1 = worked */
	int  (*step)(int cn, int in);           /* stepped on */
	void (*step_off)(int cn, int in);       /* stepped off (may be null) */
	void (*expire)(int in);                 /* its timer ran out */
	void (*look)(int cn, int in);           /* extra look text */
};

/* the behaviour of driver nr; all handlers null for an unknown driver */
const ItemBehaviour &item_behaviour(int nr);

/* a use that does nothing (returns 0), for drivers that are only stepped on,
   only looked at, or not used directly */
int use_nothing(int cn, int in);

#endif
