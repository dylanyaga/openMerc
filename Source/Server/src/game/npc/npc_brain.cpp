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
