/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The pictures of the spells that lie on somebody, as his window shows them (a spell item's sprite[1]). */
#pragma once

enum SpellIcon {
    ICON_LIGHT = 85,
    ICON_PROTECT = 86,
    ICON_ENHANCE = 87,
    ICON_BLESS = 88,
    ICON_CURSE = 89, /* a warcry's fear too */
    ICON_RECALL = 90,
    ICON_STUN = 91,       /* a warcry's too */
    ICON_ITEM_SPELL = 93, /* what an item casts, when it names no picture of its own */
    ICON_GUARDIAN_ANGEL = 94,
    ICON_MAGIC_SHIELD = 95,
    ICON_EXHAUSTION = 97
};
