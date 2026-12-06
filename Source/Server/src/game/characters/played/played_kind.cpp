/*
 * PlayedKind's overrides (game/characters/played/played_kind.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/characters/played/played_kind.h"
#include "app/game.h"

void PlayedKind::spell_running_out(Character c, Item spell) const
{
    c.log(0, "%s is about to run out.\n", spell->name);
}

/* CS, 991113: Enable selective seeing of an invisible players' name */
void PlayedKind::say_aloud(Character c, const char *line) const
{
    game().map.area_say(c, c->x, c->y, line);
}
