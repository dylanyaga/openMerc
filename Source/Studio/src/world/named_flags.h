/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The item and character flag bits (Server/src/core/data.h IF_*, CF_*): names for the forms' checkboxes. */
#ifndef STUDIO_NAMED_FLAGS_H
#define STUDIO_NAMED_FLAGS_H

#include <cstdint>
#include <vector>

struct NamedFlag {
    int bit;
    const char *name;
    const char *meaning;
};

/* the named bits in order */
const std::vector<NamedFlag> &item_flag_table();
const std::vector<NamedFlag> &char_flag_table();
/* what a character is: class, sex, or an NPC's kind */
const std::vector<NamedFlag> &kindred_table();

/* the bits of `flags` that have no name */
uint64_t unnamed_flags(const std::vector<NamedFlag> &table, uint64_t flags);

#endif
