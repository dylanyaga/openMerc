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
 * Played: a character someone plays through a connection: a player or a
 * usurped NPC (CF_PLAYER or CF_USURP). c.as_played(); Played::from(c) asserts.
 *
 * Needs net/connection.h (via server.h) before it, like the rest of
 * core/entity.h. See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_CHARACTER_PLAYED_H
#define OPENMERC_ENTITY_CHARACTER_PLAYED_H

#include <cassert>

#include "core/entity/character.h"

/* a character someone plays through a connection: a player, or an NPC a god
   usurps (CF_USURP); a usurped NPC is both a Played and an Npc */
class Played : public Character {
  public:
    constexpr Played() = default;

    static bool fits(Character c)
    {
        return c.sane() && c.is_played();
    }
    static Played from(Character c)
    {
        assert(fits(c));
        return Played(c);
    }

    /* a player (or a usurper) leaves the game, from connection nr (0: any),
       for reason LO_*: an F12 exit is punished, it leaves the map, gets a lag
       scroll where that applies, its state is reset and it is saved
       (game/session/login_flow.cpp; the connection's part is LoginFlow::log_out).
       Nothing for character 0 or one that isn't a player there. */
    void log_out(int nr, int reason) const;
    /* raise a value by one, paid from the unspent experience points; false
	   if it is at its maximum or the points don't reach (were do_raise_*;
	   by the client's stat packet, also for an NPC an imp usurps) */
    bool raise_attrib(int a) const;
    bool raise_hp() const;
    bool raise_end() const;
    bool raise_mana() const;
    bool raise_skill(int sk) const;

  private:
    friend class Character;
    constexpr explicit Played(Character c) : Character(c)
    {}
};

static_assert(sizeof(Played) == sizeof(int), "a kind of character is a handle the size of an int");

inline Played Character::as_played() const
{
    return Played::fits(*this) ? Played(*this) : Played();
}

#endif
