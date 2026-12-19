/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The order the lists show their rows in: a list that shows a number goes by it, a list that shows a name and a place
   goes by the name and then the number (the hidden item number says nothing to the person reading). Rows are indexes
   into the records they list. */
#ifndef STUDIO_LIST_ORDER_H
#define STUDIO_LIST_ORDER_H

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

/* a name to compare: ASCII letters in lower case, so "chest" and "Chest" sit together */
inline std::string order_name(const std::string &s)
{
    std::string out = s;

    for (char &c : out) {
        c = (char)std::tolower((unsigned char)c);
    }
    return out;
}

/* a before b by number (a record with a number and a name: placed item, item template, NPC) */
template <class Rec> bool number_first(const Rec &a, const Rec &b)
{
    return a.number < b.number;
}

/* a before b by name (case ignored), equal names by number */
template <class Rec> bool name_first(const Rec &a, const Rec &b)
{
    const std::string x = order_name(a.name), y = order_name(b.name);

    return x != y ? x < y : a.number < b.number;
}

/* rows (indexes into all) in ascending number; equal numbers keep their order */
template <class Rec> void sort_rows_by_number(const std::vector<Rec> &all, std::vector<int> &rows)
{
    std::stable_sort(rows.begin(), rows.end(),
                     [&](int a, int b) { return number_first(all[(size_t)a], all[(size_t)b]); });
}

/* rows (indexes into all) by name, equal names by number; equal ones keep their order */
template <class Rec> void sort_rows_by_name(const std::vector<Rec> &all, std::vector<int> &rows)
{
    std::stable_sort(rows.begin(), rows.end(),
                     [&](int a, int b) { return name_first(all[(size_t)a], all[(size_t)b]); });
}

#endif
