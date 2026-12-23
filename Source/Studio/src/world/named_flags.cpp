/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/named_flags.h"
#include "Common/flags.h"

#define X(name, bit, meaning) {bit, #name, meaning},
const std::vector<NamedFlag> &item_flag_table()
{
    static const std::vector<NamedFlag> table = {ITEM_FLAG_LIST(X)};
    return table;
}

const std::vector<NamedFlag> &char_flag_table()
{
    static const std::vector<NamedFlag> table = {CHAR_FLAG_LIST(X)};
    return table;
}

const std::vector<NamedFlag> &kindred_table()
{
    static const std::vector<NamedFlag> table = {KINDRED_LIST(X)};
    return table;
}
#undef X

uint64_t unnamed_flags(const std::vector<NamedFlag> &table, uint64_t flags)
{
    for (const NamedFlag &f : table) {
        flags &= ~(1ull << f.bit);
    }
    return flags;
}
