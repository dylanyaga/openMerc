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
 * Corpse: a character with CF_BODY (a player's corpse is not a player any
 * more). c.as_corpse(); Corpse::from(c) asserts.
 *
 * Needs net/connection.h (via server.h) before it, like the rest of
 * core/entity.h. See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_CHARACTER_CORPSE_H
#define OPENMERC_ENTITY_CHARACTER_CORPSE_H

#include <cassert>

#include "core/entity/character.h"

class Corpse : public Character {
  public:
    constexpr Corpse() = default;

    static bool fits(Character c)
    {
        return c.sane() && c.is_body();
    }
    static Corpse from(Character c)
    {
        assert(fits(c));
        return Corpse(c);
    }

    bool was_player() const
    {
        return rec().data[CHD_BODY_PLAYER] != 0;
    }
    int age() const
    {
        return rec().data[CHD_BODY_AGE];
    } /* ticks lying around */

  private:
    friend class Character;
    constexpr explicit Corpse(Character c) : Character(c)
    {}
};

static_assert(sizeof(Corpse) == sizeof(int), "a kind of character is a handle the size of an int");

inline Corpse Character::as_corpse() const
{
    return Corpse::fits(*this) ? Corpse(*this) : Corpse();
}

#endif
