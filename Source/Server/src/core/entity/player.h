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
 * Player: a character with CF_PLAYER, as a handle derived from Character
 * (methods only: same size, no virtuals). c.as_player() gives an empty
 * handle when c is not one (or not a sane number); Player::from(c) asserts.
 *
 * Needs net/connection.h (via server.h) before it, like the rest of
 * core/entity.h. See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_CHARACTER_PLAYER_H
#define OPENMERC_ENTITY_CHARACTER_PLAYER_H

#include <cassert>

#include "core/entity/character.h"

class Player : public Character {
  public:
    constexpr Player() = default;

    static bool fits(Character c)
    {
        return c.sane() && c.is_player();
    }
    static Player from(Character c)
    {
        assert(fits(c));
        return Player(c);
    }

    /* logged in: the connection's number (0 = none) */
    bool online() const
    {
        return rec().connection != 0;
    }
    /* the connection, or nullptr when not logged in */
    Connection *session() const; /* (app/game_net.cpp) */
    /* lower hitpoints / mana by one (not below 10) and take the cost from
	   the total experience: a player's loss on death (were do_lower_*) */
    bool lower_hp() const;
    bool lower_mana() const;
    /* remember a login address: its net (the first three bytes) moves to
       the front of the net list (data 80-88, login_nets first; one already
       there leaves its place, else the last drops off) (game/session/login_flow.cpp;
       was char_add_net) */
    void add_net(unsigned int net) const;
    /* a player's line checked for bad words: warning, then shut up (was player_analyser; game/characters/do.cpp) */
    void player_analyser(char *text) const;

  private:
    friend class Character;
    constexpr explicit Player(Character c) : Character(c)
    {}
};

static_assert(sizeof(Player) == sizeof(int), "a kind of character is a handle the size of an int");

inline Player Character::as_player() const
{
    return Player::fits(*this) ? Player(*this) : Player();
}

#endif
