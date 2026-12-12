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
 * CharacterRules: what differs between a player, an NPC and a companion. Two
 * questions, kept apart (user's choice 2026-12-11):
 *  - is someone playing it? c.is_played(): a player, or an NPC a god usurps.
 *    The shared procedures ask that with a plain `if` (who is told, who hears
 *    it speak, whose lines are logged, who gets its connection back).
 *  - which rules does it follow? c.rules(): one of three const objects built
 *    from named parts, picked in one place (Character::rules): a player's,
 *    a companion's, and the NPC defaults. A usurped NPC, a usurped companion
 *    included, follows the NPC rules: it is played, but fights, heals and
 *    dies as the NPC it is.
 * A part is a struct of values and functions with the NPC's behaviour as its
 * defaults; an object lists only what it does differently.
 */
#ifndef OPENMERC_GAME_CHARACTERS_CHARACTER_RULES_H
#define OPENMERC_GAME_CHARACTERS_CHARACTER_RULES_H

#include "core/entity.h"

/* the defaults (character_rules.cpp) */
Character itself(Character c);
bool serves_its_master(Character c, Character master);
void credit_follower_kill(Character killer, Character victim, unsigned long long mf);
bool is_shopkeeper_or_quest_giver(Character c);
void first_of_class_killed(Character victim, Character killer);
void count_npc_death(Character victim, Character killer);
Character npc_leaves_body(Character c, Character killer, int wimp, unsigned long long mf);
inline int ordinary_moon_rate()
{
    return 20;
}
inline void no_spell_warning(Character, Item)
{}
inline void no_word_check(Character, char *)
{}
inline bool never_too_fast(Character)
{
    return false;
}
inline int no_luck_penalty(Character)
{
    return 0;
}
inline void nothing_to_tell(Character, Character)
{}

/* healing (Character::regenerate): moon, drowning, items wearing out */
struct HealRules {
    /* how fast it regenerates, by the moon */
    int (*moon_rate)() = ordinary_moon_rate;
    /* whether standing underwater costs hitpoints */
    bool drowns = false;
    /* whether what it carries ages while it is active */
    bool wears_out_items = false;
    /* one of its spells has 30 seconds left (someone playing it is told by the
       procedure itself) */
    void (*spell_running_out)(Character c, Item spell) = no_spell_warning;
};

/* what it says (Character::say): its line is checked, and counted */
struct SpeechRules {
    /* the line is checked for bad words before it is said */
    void (*check_words)(Character c, char *text) = no_word_check;
    /* it talks faster than allowed (counted per line): told, the line is dropped */
    bool (*talks_too_fast)(Character c) = never_too_fast;
};

/* the fight rules ask each side (Character::may_attack, attack, hurt, remember_pvp) */
struct FightRules {
    /* whether the rules between players apply to it (no-fight areas, the arena,
       the Purple One's followers) */
    bool pvp = false;
    /* what it adds to its fight skill in mayhem */
    int mayhem_bonus = 10;
    /* what its luck takes off its fight skill */
    int (*luck_penalty)(Character c) = no_luck_penalty;
    /* whether its weapon wears when it hits, its armour when it is hurt */
    bool weapon_wears = false;
    bool armor_wears = false;
    /* whether hurting or killing it earns experience (a ghost companion never
       does: checked by its template, not its rules) */
    bool gives_exp_when_hit = true;
    /* whether c serves master (hurting one's master earns nothing) */
    bool (*serves)(Character c, Character master) = serves_its_master;
    /* whose fights c's count as when it may attack or be attacked; whose
       attacks count as c's for remembering player fights */
    Character (*fights_for)(Character c) = itself;
    Character (*answers_for)(Character c) = itself;
};

/* what a look at it shows (Character::describe_to, look.cpp) */
struct LookRules {
    /* its state: away from keyboard, a follower of the Purple One */
    void (*tell_status)(Character c, Character viewer) = nothing_to_tell;
    /* whether c, looking at someone, makes them be told so */
    bool announces_looks = false;
    /* its past: deaths, saves, the Purples of Honor */
    void (*tell_history)(Character c, Character viewer) = nothing_to_tell;
};

/* what its death counts and leaves (Character::die asks the killer and the victim) */
struct DeathRules {
    /* killer killed victim (not itself; mf: the flags both stand on) */
    void (*credit_kill)(Character killer, Character victim, unsigned long long mf) = credit_follower_kill;
    /* whether killing c angers the gods */
    bool (*angers_gods)(Character c) = is_shopkeeper_or_quest_giver;
    /* c was killed by a player */
    void (*killed_by_player)(Character c, Character killer) = first_of_class_killed;
    /* c died: counted */
    void (*note_death)(Character c, Character killer) = count_npc_death;
    /* c leaves its body (killer may be none; wimp: the Guardian Angel's
       chance to keep each thing); returns the body, or none */
    Character (*leave_body)(Character c, Character killer, int wimp, unsigned long long mf) = npc_leaves_body;
};

struct CharacterRules {
    HealRules heal;
    SpeechRules speech;
    FightRules fight;
    LookRules look;
    DeathRules death;
};

/* the NPC defaults, a companion's (it stands in for its master in the fight rules and
   tells him when a spell of its runs out) and a player's (player_rules.cpp) */
extern const CharacterRules npc_rules;
extern const CharacterRules companion_rules;
extern const CharacterRules player_rules;

#endif
