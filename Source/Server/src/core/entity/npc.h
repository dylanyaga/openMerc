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
 * Npc: a character that is neither a player nor a corpse (a usurped NPC
 * is one too). Note the old IS_SANENPC is wider: every sane non-player,
 * corpses included. c.as_npc(); Npc::from(c) asserts.
 *
 * Needs net/connection.h (via server.h) before it, like the rest of
 * core/entity.h. See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_CHARACTER_NPC_H
#define OPENMERC_ENTITY_CHARACTER_NPC_H

#include <cassert>

#include "core/entity/character.h"

class Npc : public Character {
  public:
    constexpr Npc() = default;

    static bool fits(Character c)
    {
        return c.sane() && !c.is_player() && !c.is_body();
    }
    static Npc from(Character c)
    {
        assert(fits(c));
        return Npc(c);
    }
    /* a new NPC from template temp with its items, maybe a bonus item and
       a rainbow belt, some mana; with drop placed at the template's spot;
       none if that fails (game/characters/creation.cpp, was pop_create_char) */
    static Npc spawn(int temp, int drop);

    /* co becomes an enemy (never one of its own group; unless always, not a
       ghost companion for group 1 nor someone far stronger); the nearest
       enemy is attacked (was npc_add_enemy); 1 = newly listed */
    int make_enemy(Character co, int always) const;
    /* whether co (as it is now: number and identity) is on its enemy list
       (was npc_is_enemy) */
    int has_enemy(Character co) const;
    /* tell cn its enemy list (#enemy; was npc_list_enemies) */
    int tell_enemies(Character cn) const;
    /* take character number enemy off its enemy list (was npc_remove_enemy) */
    int remove_enemy(int enemy) const;
    /* say its canned text n with an optional name (a companion only when
       talkative; was npc_saytext_n) */
    void say_text(int n, char *name) const;
    /* an NPC casts spell at co if worth it and affordable: 1 = queued (was
       npc_try_spell) */
    int try_spell(Character co, int spell) const;
    /* an NPC calls for help with its shout_code (an NT_SHOUT note with
	   the code and where it stands): to the three nearest NPCs with that
	   help_code when the code is 3, else to all of them (was
	   do_npc_shout; costly: it looks at every character) */
    void call_for_help() const;
    /* it goes slowly (0), at the normal pace (1) or fast (2) from now on, with the speed that gives */
    void change_pace(int pace) const;
    /* an NPC hears speaker say text and may answer (game/npc/conversation.cpp,
       class Conversation; was npc_hear) */
    void hear(Character speaker, const char *text) const;
    /* a companion vanishes: its items and gold go, it dies (was die_companion) */
    void die_as_companion() const;
    /* a merchant's stock: what's missing of its wares made, space cleared,
       worn goods junked or repaired (was update_shop) */
    void restock_shop() const;

  private:
    friend class Character;
    constexpr explicit Npc(Character c) : Character(c)
    {}
};

static_assert(sizeof(Npc) == sizeof(int), "a kind of character is a handle the size of an int");

inline Npc Character::as_npc() const
{
    return Npc::fits(*this) ? Npc(*this) : Npc();
}

#endif
