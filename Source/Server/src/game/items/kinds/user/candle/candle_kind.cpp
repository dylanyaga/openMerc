/*
 * CandleKind (game/items/kinds/user/candle/candle_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/candle/candle_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/npc/driver.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

int CandleKind::use_by(Character c, Item it) const
{
    return 1; /* Item::use() lights it (IF_USEACTIVATE) */
}
