/*
 * The special NPC behaviour tables (npc_special.h); they replace the
 * switches on NPD_SPECIAL / NPD_SPECIALSUB in driver.cpp.
 */
#include "core/server.h"
#include "game/npc/npc.h"
#include "game/npc/npc_special.h"

int npc_cityguard_see(int cn, int co, int flag); /* driver.cpp */

namespace {

const NpcSpecial specials[] = {
        /* NSP_NONE */ {nullptr, nullptr, nullptr},
        /* NSP_STUNRUN */ {npc_stunrun_high, npc_stunrun_low, npc_stunrun_msg},
        /* NSP_CITYATTACK */ {npc_cityattack_high, npc_cityattack_low, npc_cityattack_msg},
        /* NSP_MALTE */ {npc_malte_high, npc_malte_low, npc_malte_msg},
};
static_assert(NSP_STUNRUN == 1 && NSP_CITYATTACK == 2 && NSP_MALTE == 3, "specials[] follows the NSP_ numbers");

int outpostguard_see(int cn, int co)
{
    return npc_cityguard_see(cn, co, 0);
}

int cityguard_see(int cn, int co)
{
    return npc_cityguard_see(cn, co, 1);
}

const NpcSpecialSub subs[] = {
        /* NSS_NONE */ {nullptr},
        /* NSS_OUTPOSTGUARD */ {outpostguard_see},
        /* NSS_SHIVA */ {nullptr},
        /* NSS_CITYGUARD */ {cityguard_see},
        /* NSS_FLAME */ {nullptr},
        /* NSS_UNIQUEWARN */ {nullptr},
};
static_assert(NSS_OUTPOSTGUARD == 1 && NSS_CITYGUARD == 3 && NSS_UNIQUEWARN == 5, "subs[] follows the NSS_ numbers");

} // namespace

const NpcSpecial *npc_special(int nr)
{
    if (nr < 1 || nr >= (int)(sizeof(specials) / sizeof(specials[0]))) {
        return nullptr;
    }
    return &specials[nr];
}

const NpcSpecialSub *npc_special_sub(int nr)
{
    if (nr < 1 || nr >= (int)(sizeof(subs) / sizeof(subs[0]))) {
        return nullptr;
    }
    return &subs[nr];
}
