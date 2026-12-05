/*
 * The NPC brains by NPD_SPECIAL number and the sights by NPD_SPECIALSUB
 * number (npc_brain.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/npc/npc_brain.h"
#include "app/game_log.h"

namespace {

/* an NPD_SPECIAL number nobody knows: logged, nothing done */
class UnknownBrain final : public NpcBrain {
  public:
    int high(Character npc) const override
    {
        chlog(npc.nr(), "unknown special driver %d", npc->data[NPD_SPECIAL]);
        return 0;
    }
    void low(Character npc) const override
    {
        chlog(npc.nr(), "unknown special driver %d", npc->data[NPD_SPECIAL]);
    }
    int msg(Character npc, int, int, int, int, int) const override
    {
        chlog(npc.nr(), "unknown special driver %d", npc->data[NPD_SPECIAL]);
        return 0;
    }
};

const GenericBrain generic;
const StunrunBrain stunrun;
const CityAttackBrain cityattack;
const MalteBrain malte;
const UnknownBrain unknown;

const NpcBrain *const brains[] = {
        /* NSP_NONE */ &generic,
        /* NSP_STUNRUN */ &stunrun,
        /* NSP_CITYATTACK */ &cityattack,
        /* NSP_MALTE */ &malte,
};
static_assert(NSP_NONE == 0 && NSP_STUNRUN == 1 && NSP_CITYATTACK == 2 && NSP_MALTE == 3,
              "brains[] follows the NSP_ numbers");

const CityGuardSight outpostguard(0);
const CityGuardSight cityguard(1);

const NpcSight *const sights[] = {
        /* NSS_NONE */ nullptr,
        /* NSS_OUTPOSTGUARD */ &outpostguard,
        /* NSS_SHIVA */ nullptr,
        /* NSS_CITYGUARD */ &cityguard,
        /* NSS_FLAME */ nullptr,
        /* NSS_UNIQUEWARN */ nullptr,
};
static_assert(NSS_OUTPOSTGUARD == 1 && NSS_CITYGUARD == 3 && NSS_UNIQUEWARN == 5, "sights[] follows the NSS_ numbers");

} // namespace

int NpcBrain::msg(Character npc, int type, int dat1, int dat2, int dat3, int dat4) const
{
    switch (type) {
    case NT_GOTHIT:
        return on_got_hit(npc, Character(dat1), dat2);
    case NT_GOTMISS:
        return on_got_miss(npc, Character(dat1));
    case NT_DIDHIT:
        return on_did_hit(npc, Character(dat1), dat2);
    case NT_DIDMISS:
        return on_did_miss(npc, Character(dat1));
    case NT_DIDKILL:
        return on_did_kill(npc, Character(dat1));
    case NT_GOTEXP:
        return on_got_exp(npc, dat1);
    case NT_SEEKILL:
        return on_see_kill(npc, Character(dat1), Character(dat2));
    case NT_SEEHIT:
        return on_see_hit(npc, Character(dat1), Character(dat2));
    case NT_SEEMISS:
        return on_see_miss(npc, Character(dat1), Character(dat2));
    case NT_GIVE:
        return on_give(npc, Character(dat1), dat2, dat3);
    case NT_SEE:
        return on_see(npc, Character(dat1));
    case NT_DIED:
        return on_died(npc, Character(dat1));
    case NT_SHOUT:
        return on_shout(npc, Character(dat1), dat2, dat3, dat4);
    case NT_HITME:
        return on_hit_me(npc, Character(dat1));
    default:
        xlog("Unknown NPC message for %d (%s): %d", npc.nr(), npc->name, type);
        return 0;
    }
}

int NpcBrain::on_got_hit(Character, Character, int) const
{
    return 0;
}
int NpcBrain::on_got_miss(Character, Character) const
{
    return 0;
}
int NpcBrain::on_did_hit(Character, Character, int) const
{
    return 0;
}
int NpcBrain::on_did_miss(Character, Character) const
{
    return 0;
}
int NpcBrain::on_did_kill(Character, Character) const
{
    return 0;
}
int NpcBrain::on_got_exp(Character, int) const
{
    return 0;
}
int NpcBrain::on_see_kill(Character, Character, Character) const
{
    return 0;
}
int NpcBrain::on_see_hit(Character, Character, Character) const
{
    return 0;
}
int NpcBrain::on_see_miss(Character, Character, Character) const
{
    return 0;
}
int NpcBrain::on_give(Character, Character, int, int) const
{
    return 0;
}
int NpcBrain::on_see(Character, Character) const
{
    return 0;
}
int NpcBrain::on_died(Character, Character) const
{
    return 0;
}
int NpcBrain::on_shout(Character, Character, int, int, int) const
{
    return 0;
}
int NpcBrain::on_hit_me(Character, Character) const
{
    return 0;
}

const NpcBrain &npc_brain(int nr)
{
    if (nr < 0 || nr >= (int)(sizeof(brains) / sizeof(brains[0]))) {
        return unknown;
    }
    return *brains[nr];
}

const NpcBrain &npc_brain(Character npc)
{
    return npc_brain((int)npc->data[NPD_SPECIAL]);
}

const NpcSight *npc_sight(int nr)
{
    if (nr < 1 || nr >= (int)(sizeof(sights) / sizeof(sights[0]))) {
        return nullptr;
    }
    return sights[nr];
}
