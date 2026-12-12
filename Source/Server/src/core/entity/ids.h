/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * Entity numbers: EntityId<Tag, Max> is a typed index into one of the
 * World's record arrays. The kinds are distinct types, so a character
 * number can't be passed where an item number is expected; converting
 * from a plain int is explicit.
 */
#ifndef OPENMERC_ENTITY_IDS_H
#define OPENMERC_ENTITY_IDS_H

#include <type_traits>

#include "core/gendefs.h"

template <typename Tag, int Max> struct EntityId {
    int value = 0;

    constexpr EntityId() = default;
    constexpr explicit EntityId(int v) : value(v)
    {}

    /* in range (1..Max-1); 0 is "none" */
    constexpr bool sane() const
    {
        return value > 0 && value < Max;
    }
    constexpr explicit operator bool() const
    {
        return value != 0;
    }
    constexpr bool operator==(const EntityId &o) const
    {
        return value == o.value;
    }
};

using CharId = EntityId<struct CharTag, MAXCHARS>;
using ItemId = EntityId<struct ItemTag, MAXITEM>;

/* the point of the types: no silent mix-ups */
static_assert(!std::is_convertible_v<CharId, ItemId> && !std::is_convertible_v<ItemId, CharId>,
              "character and item numbers must not convert into each other");
static_assert(!std::is_convertible_v<int, CharId> && !std::is_convertible_v<int, ItemId>,
              "a plain int must be converted explicitly");

#endif
