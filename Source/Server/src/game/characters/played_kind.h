/*
 * PlayedKind: what players and usurped NPCs share (game/characters/character_kind.h).
 */
#ifndef OPENMERC_GAME_CHARACTERS_PLAYED_PLAYED_KIND_H
#define OPENMERC_GAME_CHARACTERS_PLAYED_PLAYED_KIND_H

#include "game/characters/character_kind.h"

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

#endif
