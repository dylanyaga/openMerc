/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/items/items.h"

void Item::look_more(Character c) const
{
    item_kind(driver()).look(c, *this);
}
