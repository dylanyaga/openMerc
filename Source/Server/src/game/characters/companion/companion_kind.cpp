/*
 * CompanionKind's overrides (game/characters/companion/companion_kind.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/characters/companion/companion_kind.h"

void CompanionKind::spell_running_out(Character c, Item spell) const
{
    int co;

    if ((co = c->data[CHD_MASTER]) && (Character(co).sane() && Character(co).is_player()) &&
        (spell->temp == SK_BLESS || spell->temp == SK_PROTECT || spell->temp == SK_ENHANCE)) {
        Character(c.nr()).speak("My spell %s is running out, %s.", spell->name, Character(co)->name);
    }
}

Character CompanionKind::fights_for(Character c) const
{
    return c->data[NPD_DIEAT] == 0 ? Character(c->data[CHD_MASTER]) : c; /* a ghost companion: its master */
}

Character CompanionKind::answers_for(Character c) const
{
    return Character(c->data[CHD_MASTER]);
}
