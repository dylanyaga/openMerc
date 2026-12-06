/*
 * PlayerKind: a player (CF_PLAYER).
 */
#ifndef OPENMERC_GAME_CHARACTERS_PLAYED_PLAYER_KIND_H
#define OPENMERC_GAME_CHARACTERS_PLAYED_PLAYER_KIND_H

#include "game/characters/played/played_kind.h"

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
    /* outside the arena: alignment, the Purple One's priests, shop kills,
       kill statistics; then the victim's part */
    void credit_kill(Character killer, Character victim, unsigned long long mf) const override;
    bool angers_gods_when_killed(Character) const override
    {
        return false;
    }
    /* a player killed: counted for the killer */
    void killed_by_player(Character c, Character killer) const override;
    /* the death's statistics, the luck it gives back */
    void note_death(Character c, Character killer) const override;
    /* a new body record for the grave gets what is dropped; the player comes
       alive at the temple, poorer by some permanent hitpoints and mana */
    Character leave_body(Character c, Character killer, int wimp, unsigned long long mf) const override;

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

#endif
