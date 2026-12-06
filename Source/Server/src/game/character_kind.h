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
    /* c says text aloud: the say count, the creator password, Skua!/Purple!,
       |client log lines, # and / commands, under water "Blub!", faked
       "Name: \"" lines slapped, lab 9 riddles (game/do.cpp; was do_say) */
    void say(Character c, char *text) const;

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
    /* its line is checked for bad words before it is said */
    virtual void check_words(Character, char *) const
    {}
    /* it talks faster than allowed (counted per line): told, the line is dropped */
    virtual bool talks_too_fast(Character) const
    {
        return false;
    }
    /* its line to those around: shown to them */
    virtual void say_aloud(Character c, const char *line) const;
    /* whether its lines go to its log */
    virtual bool logs_speech() const
    {
        return false;
    }
};

/* someone at a connection (a player or a usurped NPC): told what happens to it,
   heard by the NPCs around when it speaks, its lines logged */
class PlayedKind : public CharacterKind {
  protected:
    ~PlayedKind() = default;
    void spell_running_out(Character c, Item spell) const override;
    void say_aloud(Character c, const char *line) const override;
    bool logs_speech() const override
    {
        return true;
    }
};

/* a player: the moon changes its regeneration, it drowns, its items wear out, its
   lines are checked for bad words and counted */
class PlayerKind final : public PlayedKind {
    int moon_rate() const override;
    bool drowns() const override
    {
        return true;
    }
    bool wears_out_items() const override
    {
        return true;
    }
    void check_words(Character c, char *text) const override;
    bool talks_too_fast(Character c) const override;
};

/* an NPC a god plays: at a connection like a player, otherwise an NPC */
class UsurpedKind final : public PlayedKind {};

/* every other character: the defaults */
class NpcKind final : public CharacterKind {};

#endif
