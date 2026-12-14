/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The item flag bits (Server/src/core/data.h IF_*): names for the item form's checkboxes. */
#ifndef STUDIO_ITEM_FLAGS_H
#define STUDIO_ITEM_FLAGS_H

#include <cstdint>
#include <vector>

struct ItemFlagInfo {
    int bit;
    const char *name;
    const char *meaning;
};

/* the named bits in order */
const std::vector<ItemFlagInfo> &item_flag_table();

/* the bits of `flags` that have no name */
uint64_t unnamed_item_flags(uint64_t flags);

#endif
