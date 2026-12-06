/*
 * CharacterKind: what differs between kinds of character, as virtual methods
 * (user's choice: a family per difference, data included). c.kind() picks
 * the kind from the flags, in this order: PlayerKind (CF_PLAYER),
 * UsurpedKind (an NPC a god plays, CF_USURP: a usurped companion is played,
 * not a companion: user's choice), CompanionKind (CT_COMPANION), NpcKind
 * (every other character; a corpse never gets here from the tick). The base
 * class holds each shared procedure once; the kinds override only what they
 * do differently. New methods that branch on the kind add their hooks here.
 * Each kind has its own folder inside its parent's (npc/, companion/,
 * played/, played/player/, played/usurped/).
 */
#ifndef OPENMERC_GAME_CHARACTERS_CHARACTER_KIND_H
#define OPENMERC_GAME_CHARACTERS_CHARACTER_KIND_H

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

    /* Character::die asks the killer and the victim: */
    /* killer killed victim (not itself; mf: the flags both stand on): a player
       who is its master answers for killing a shopkeeper, and sees the kill */
    virtual void credit_kill(Character killer, Character victim, unsigned long long mf) const;
    /* whether killing c angers the gods (a shopkeeper or quest giver: an
       alignment of 10000) */
    virtual bool angers_gods_when_killed(Character c) const
    {
        return c->alignment == 10000;
    }
    /* c was killed by a player: the first of its monster class earns him
       experience */
    virtual void killed_by_player(Character c, Character killer) const;
    /* c died: counted */
    virtual void note_death(Character, Character) const
    {
        globals()->npcs_died++;
    }
    /* c leaves its body (killer may be none; wimp: the Guardian Angel's
       chance to keep each thing): the record becomes the corpse; a Labyrinth
       gatekeeper is removed. Returns the body, or none */
    virtual Character leave_body(Character c, Character killer, int wimp, unsigned long long mf) const;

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
    /* its body is left behind: whoever plays it leaves it */
    virtual void give_back_connection(Character) const
    {}
    /* whether its lines go to its log */
    virtual bool logs_speech() const
    {
        return false;
    }
};

#endif
