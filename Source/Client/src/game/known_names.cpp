/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "core/compat.h"
#include "game/known_names.h"

static constexpr size_t MAX_NAME = 16; /* longer names are cut */

KnownNames::Entry &KnownNames::entry(int nr)
{
    const size_t n = nr > 0 ? (size_t)nr : 0;

    if (n >= entries_.size()) {
        entries_.resize(n + 10);
    }
    return entries_[n];
}

void KnownNames::told(int nr, const char *name, unsigned short id)
{
    entry(nr) = {true, std::string(name).substr(0, MAX_NAME), id};
}

bool KnownNames::knows(int nr) const
{
    return nr >= 0 && (size_t)nr < entries_.size() && entries_[(size_t)nr].known;
}

const std::string &KnownNames::of(int nr)
{
    const Entry &e = entry(nr);

    if (!e.known) {
        wanted = nr;
    }
    return e.name;
}

std::string KnownNames::label(int nr, unsigned short id, int percent, bool show_name, bool show_percent)
{
    if (id && id != entry(nr).id) { /* the number belongs to somebody else now */
        entry(nr) = {false, "", id};
    }
    std::string text = of(nr);

    if (!show_name) {
        text.clear();
    }
    if (show_percent && percent) {
        text += (show_name ? " " : "") + std::to_string(percent) + "%";
    }
    return text;
}
