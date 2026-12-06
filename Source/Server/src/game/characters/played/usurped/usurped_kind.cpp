/*
 * UsurpedKind's overrides (game/characters/played/usurped/usurped_kind.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/characters/played/usurped/usurped_kind.h"
#include "net/connection.h"
#include "app/game.h"

/* the god who usurped it goes back to his own body (or, without one, logs out) */
void UsurpedKind::give_back_connection(Character co) const
{
    int nr, c2;

    c2 = co->data[CHD_USURP];

    if (Character(c2).sane()) {
        nr = co->player;

        Character(c2)->player = nr;
        game().net.connection(nr).usnr = c2;
        Character(c2)->flags &= ~(CF_CCP);

    } else {
        game().login.leave(co->player);
    }
}
