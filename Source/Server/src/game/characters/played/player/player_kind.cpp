/*
 * PlayerKind's overrides (game/characters/played/player/player_kind.h).
 */
#include <stdio.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/characters/played/player/player_kind.h"
#include "game/area.h"
#include "app/game.h"

/* 10 at the new moon or in mayhem, 40 at the full moon (it wins), else 20 */
int PlayerKind::moon_rate() const
{
    int rate = 20;

    if ((globals()->flags & GF_MAYHEM) || globals()->newmoon) {
        rate = 10;
    }
    if (globals()->fullmoon) {
        rate = 40;
    }
    return rate;
}

void PlayerKind::check_words(Character c, char *text) const
{
    c.as_player().player_analyser(text);
}

bool PlayerKind::talks_too_fast(Character c) const
{
    c->data[CHD_SAYCOUNT] += CNTSAY;
    if (c->data[CHD_SAYCOUNT] > MAXSAY) {
        c.log(0, "Oops, you're a bit too fast for me!\n");
        return true;
    }
    return false;
}

/* a player's state: away from keyboard, a follower of the Purple One */
void PlayerKind::tell_status(Character c, Character viewer) const
{
    if (c->data[CHD_AFK]) {
        if (c->text[0][0]) {
            viewer.log(0, "%s is away from keyboard; Message:\n", c->name);
            viewer.log(3, "  \"%s\"\n", c->text[0]);
        } else {
            viewer.log(0, "%s is away from keyboard.\n", c->name);
        }
    }

    if (c->kindred & KIN_PURPLE) {
        viewer.log(0, "%s is a follower of the Purple One.\n", c->reference);
    }
}

/* a player's past: deaths, saves, the Purples of Honor, a god's mark (text 3) */
void PlayerKind::tell_history(Character c, Character viewer) const
{
    const char *killer;

    if (c->data[CHD_DEATHS] && !c.is_god()) {
        if (!c->data[CHD_KILLEDBY]) {
            killer = "unknown causes";
        } else if (c->data[CHD_KILLEDBY] >= MAXCHARS) {
            killer = Character(c->data[CHD_KILLEDBY] & 0xffff)->reference;
        } else {
            killer = CharTemplate((int)c->data[CHD_KILLEDBY])->reference;
        }

        viewer.log(1, "%s died %d times, the last time on the day %d of the year %d, killed by %s %s.\n", c->reference,
                   c->data[CHD_DEATHS], c->data[CHD_DEATHDATE] % 300, c->data[CHD_DEATHDATE] / 300, killer,
                   get_area_m(c->data[CHD_DEATHAREA] % MAPX, c->data[CHD_DEATHAREA] / MAPX, 1));
    }

    if (c->data[CHD_SAVED] && !c.is_god()) {
        viewer.log(1, "%s was saved from death %d times.\n", c->reference, c->data[CHD_SAVED]);
    }

    if (c.has(CF_POH)) {
        if (c.has(CF_POH_LEADER)) {
            viewer.log(0, "%s is a Leader among the Purples of Honor.\n", c->reference);
        } else {
            viewer.log(0, "%s is a Purple of Honor.\n", c->reference);
        }
    }

    if (c->text[3][0]) {
        viewer.log(0, "%s\n", c->text[3]);
    }
}
