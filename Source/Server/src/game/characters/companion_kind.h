/*
 * CompanionKind: a companion (CT_COMPANION) no god plays.
 */
#ifndef OPENMERC_GAME_CHARACTERS_COMPANION_KIND_H
#define OPENMERC_GAME_CHARACTERS_COMPANION_KIND_H

#include "game/characters/character_kind.h"

/* a companion (CT_COMPANION) no god plays: it stands in for its master in the
   fight rules, and tells its master when a spell of its runs out */
class CompanionKind final : public CharacterKind {
  public:
    Character fights_for(Character c) const override;
    Character answers_for(Character c) const override;

  private:
    void spell_running_out(Character c, Item spell) const override;
};

#endif
