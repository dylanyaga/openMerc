/*
 * Player, Npc, Corpse: the kinds of character, as handles derived from
 * Character. They add methods only (same size, no virtuals) and split the
 * characters cleanly: a Player has CF_PLAYER, a Corpse has CF_BODY (a
 * player's corpse is not a player any more), an Npc is neither. Note the
 * old IS_SANENPC is wider: every sane non-player, corpses included.
 *
 * c.as_player() / as_npc() / as_corpse() give an empty handle when c is
 * not of that kind (or not a sane number); Player::from(c) etc. assert.
 *
 * Needs net/connection.h (via server.h) before it, like the
 * rest of core/entity.h. See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_PLAYER_H
#define OPENMERC_ENTITY_PLAYER_H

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
        return rec().player != 0;
    }
    /* the connection, or nullptr when not logged in */
    Connection *session() const; /* (app/game_net.cpp) */
    /* lower hitpoints / mana by one (not below 10) and take the cost from
	   the total experience: a player's loss on death (were do_lower_*) */
    bool lower_hp() const;
    bool lower_mana() const;
    /* remember a login address: its net (the first three bytes) moves to
       the front of the net list (data 80-88, CHD_NET1ST first; one already
       there leaves its place, else the last drops off) (game/login_flow.cpp;
       was char_add_net) */
    void add_net(unsigned int net) const;
    /* a player's line checked for bad words: warning, then shut up (was player_analyser; game/do.cpp) */
    void player_analyser(char *text) const;

  private:
    friend class Character;
    constexpr explicit Player(Character c) : Character(c)
    {}
};

/* a character someone plays through a connection: a player, or an NPC a god
   usurps (CF_USURP); a usurped NPC is both a Played and an Npc */
class Played : public Character {
  public:
    constexpr Played() = default;

    static bool fits(Character c)
    {
        return c.sane() && c.has(CF_PLAYER | CF_USURP);
    }
    static Played from(Character c)
    {
        assert(fits(c));
        return Played(c);
    }

    /* a player (or a usurper) leaves the game, from connection nr (0: any),
       for reason LO_*: an F12 exit is punished, it leaves the map, gets a lag
       scroll where that applies, its state is reset and it is saved
       (game/login_flow.cpp; the connection's part is LoginFlow::log_out).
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
       none if that fails (game/creation.cpp, was pop_create_char) */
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
    /* an NPC calls for help with its NPD_SHOUTCODE (an NT_SHOUT note with
	   the code and where it stands): to the three nearest NPCs with that
	   NPD_HELPCODE when the code is 3, else to all of them (was
	   do_npc_shout; costly: it looks at every character) */
    void call_for_help() const;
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

static_assert(sizeof(Player) == sizeof(int) && sizeof(Played) == sizeof(int) && sizeof(Npc) == sizeof(int) &&
                      sizeof(Corpse) == sizeof(int),
              "the kinds of character are handles the size of an int");

inline Player Character::as_player() const
{
    return Player::fits(*this) ? Player(*this) : Player();
}
inline Played Character::as_played() const
{
    return Played::fits(*this) ? Played(*this) : Played();
}
inline Npc Character::as_npc() const
{
    return Npc::fits(*this) ? Npc(*this) : Npc();
}
inline Corpse Character::as_corpse() const
{
    return Corpse::fits(*this) ? Corpse(*this) : Corpse();
}

#endif
