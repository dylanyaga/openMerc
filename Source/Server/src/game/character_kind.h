/*
 * What differs between kinds of character, as virtual methods (user's
 * choice: a family per difference, data included). c.kind() picks the kind
 * from the flags: PlayerKind (CF_PLAYER), UsurpedKind (an NPC a god plays,
 * CF_USURP), NpcKind (every other character; a corpse never gets here from
 * the tick). The base class holds each shared procedure once; the kinds
 * override only what they do differently. New methods that branch on the
 * kind add their hooks here.
 */
#ifndef OPENMERC_GAME_CHARACTER_KIND_H
#define OPENMERC_GAME_CHARACTER_KIND_H

#include "core/entity.h"

class CharacterKind {
  public:
    /* one tick of regenerating hitpoints, endurance and mana (or using up
       endurance and mana on running and spells), spells ticking down
       (game/stats.cpp; was Character::regenerate) */
    void regenerate(Character c) const;

  protected:
    ~CharacterKind() = default;
    /* how fast it regenerates, by the moon: 20 */
    virtual int moon_rate() const
    {
        return 20;
    }
    /* whether standing underwater costs hitpoints */
    virtual bool drowns() const
    {
        return false;
    }
    /* whether what it carries ages while it is active */
    virtual bool wears_out_items() const
    {
        return false;
    }
    /* one of its spells has 30 seconds left: a companion of a player
       mentions bless, protect and enhance to its master */
    virtual void spell_running_out(Character c, Item spell) const;
};

/* a player: the moon changes its regeneration, it drowns, its items wear out, it is told */
class PlayerKind final : public CharacterKind {
    int moon_rate() const override;
    bool drowns() const override
    {
        return true;
    }
    bool wears_out_items() const override
    {
        return true;
    }
    void spell_running_out(Character c, Item spell) const override;
};

/* an NPC a god plays: told like a player, otherwise an NPC */
class UsurpedKind final : public CharacterKind {
    void spell_running_out(Character c, Item spell) const override;
};

/* every other character: the defaults */
class NpcKind final : public CharacterKind {};

#endif
