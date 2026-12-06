/*
 * UsurpedKind: an NPC a god plays (CF_USURP).
 */
#ifndef OPENMERC_GAME_CHARACTERS_PLAYED_USURPED_KIND_H
#define OPENMERC_GAME_CHARACTERS_PLAYED_USURPED_KIND_H

#include "game/characters/played/played_kind.h"

/* an NPC a god plays: at a connection like a player, otherwise an NPC */
class UsurpedKind final : public PlayedKind {
  private:
    /* the god goes back to his own body, or logs out without one */
    void give_back_connection(Character c) const override;
};

#endif
