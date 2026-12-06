/*
 * The kinds of character (game/character_kind.h) and Character::kind().
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/character_kind.h"

namespace {

const PlayerKind player_kind;
const UsurpedKind usurped_kind;
const NpcKind npc_kind;

} // namespace

const CharacterKind &Character::kind() const
{
    if (is_player()) {
        return player_kind;
    }
    if (is_usurp()) {
        return usurped_kind;
    }
    return npc_kind;
}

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

void CharacterKind::spell_running_out(Character c, Item spell) const
{
    int co;

    if (c->temp == CT_COMPANION && (co = c->data[CHD_MASTER]) && (Character(co).sane() && Character(co).is_player()) &&
        (spell->temp == SK_BLESS || spell->temp == SK_PROTECT || spell->temp == SK_ENHANCE)) {
        Character(c.nr()).speak("My spell %s is running out, %s.", spell->name, Character(co)->name);
    }
}

void PlayerKind::spell_running_out(Character c, Item spell) const
{
    c.log(0, "%s is about to run out.\n", spell->name);
}

void UsurpedKind::spell_running_out(Character c, Item spell) const
{
    c.log(0, "%s is about to run out.\n", spell->name);
}
