/*
 * What differs between kinds of character, as virtual methods (user's
 * choice: a family per difference, data included). c.kind() picks the kind
 * from the flags, in this order: PlayerKind (CF_PLAYER), UsurpedKind (an
 * NPC a god plays, CF_USURP: a usurped companion is played, not a
 * companion: user's choice), CompanionKind (CT_COMPANION), NpcKind (every
 * other character; a corpse never gets here from the tick). The base class holds each shared procedure once; the kinds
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

    /* the fight rules ask each side (Character::may_attack, remember_pvp): */
    /* whose fights c's count as when it may attack or be attacked: itself; a
       ghost companion's are its master's */
    virtual Character fights_for(Character c) const
    {
        return c;
    }
    /* whose attacks c's count as for remembering player fights: itself; a
       companion's are its master's */
    virtual Character answers_for(Character c) const
    {
        return c;
    }
    /* whether the rules between players apply to it (no-fight areas, the arena,
       the Purple One's followers) */
    virtual bool follows_pvp_rules() const
    {
        return false;
    }
    /* it talks (or looks) faster than allowed (counted per line or look):
       told, the line or look is dropped */
    virtual bool talks_too_fast(Character) const
    {
        return false;
    }
    /* Character::describe_to, when viewer looks at c: what c's state shows
       (before c is told it is looked at) */
    virtual void tell_status(Character, Character) const
    {}
    /* whether c, looking at someone, makes them be told so */
    virtual bool announces_looks() const
    {
        return false;
    }
    /* what c's past shows to viewer */
    virtual void tell_history(Character, Character) const
    {}

    /* Character::attack: what it adds to its fight skill in mayhem */
    virtual int mayhem_bonus() const
    {
        return 10;
    }
    /* what its luck takes off its fight skill */
    virtual int luck_penalty(Character) const
    {
        return 0;
    }
    /* whether its weapon wears when it hits */
    virtual bool weapon_wears() const
    {
        return false;
    }
    /* whether its armour wears when it is hurt (Character::hurt) */
    virtual bool armor_wears() const
    {
        return false;
    }
    /* whether hurting or killing it earns experience (a ghost companion never
       does: checked by its template, not its kind; user's choice) */
    virtual bool gives_exp_when_hit() const
    {
        return true;
    }
    /* whether c serves master (hurting one's master earns nothing): an NPC
       whose master it is */
    virtual bool serves(Character c, Character master) const
    {
        return c->data[CHD_MASTER] == master.nr();
    }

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
    /* one of its spells has 30 seconds left: nothing */
    virtual void spell_running_out(Character, Item) const
    {}
    /* its line is checked for bad words before it is said */
    virtual void check_words(Character, char *) const
    {}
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
  public:
    bool follows_pvp_rules() const override
    {
        return true;
    }
    int mayhem_bonus() const override
    {
        return 0;
    }
    /* bad luck (below 0): luck / 250 + 1 off */
    int luck_penalty(Character c) const override
    {
        return c->luck < 0 ? c->luck / 250 - 1 : 0;
    }
    bool weapon_wears() const override
    {
        return true;
    }
    bool armor_wears() const override
    {
        return true;
    }
    bool gives_exp_when_hit() const override
    {
        return false;
    }
    bool serves(Character, Character) const override
    {
        return false;
    }

  private:
    int moon_rate() const override;
    bool drowns() const override
    {
        return true;
    }
    bool wears_out_items() const override
    {
        return true;
    }
    bool talks_too_fast(Character c) const override;
    void tell_status(Character c, Character viewer) const override;
    bool announces_looks() const override
    {
        return true;
    }
    void tell_history(Character c, Character viewer) const override;

  private:
    void check_words(Character c, char *text) const override;
};

/* an NPC a god plays: at a connection like a player, otherwise an NPC */
class UsurpedKind final : public PlayedKind {};

/* a companion (CT_COMPANION) no god plays: it stands in for its master in the
   fight rules, and tells its master when a spell of its runs out */
class CompanionKind final : public CharacterKind {
  public:
    Character fights_for(Character c) const override;
    Character answers_for(Character c) const override;

  private:
    void spell_running_out(Character c, Item spell) const override;
};

/* every other character: the defaults */
class NpcKind final : public CharacterKind {};

#endif
