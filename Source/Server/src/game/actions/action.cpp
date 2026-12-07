/*
 * The actions by code (status2), and Action's shared parts (game/actions/action.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/actions/action.h"
#include "game/npc/driver.h"
#include "game/actions/attack/attack_action.h"
#include "game/actions/skill/skill_action.h"
#include "game/actions/misc/misc_action.h"
#include "game/actions/misc/go/go_action.h"
#include "game/actions/misc/gesture/gesture_action.h"
#include "game/actions/misc/go/pickup/pickup_action.h"
#include "game/actions/misc/go/drop/drop_action.h"
#include "game/actions/misc/go/give/give_action.h"
#include "game/actions/misc/go/use/use_action.h"
#include "game/actions/misc/gesture/bow/bow_action.h"
#include "game/actions/misc/gesture/wave/wave_action.h"

namespace {

const AttackAction attack_action(ACT_ATTACK, 0);
const AttackAction attack_surround_action(ACT_ATTACK_SURROUND, 1);
const AttackAction attack_other_action(ACT_ATTACK_OTHER, 0);
const PickupAction pickup_action;
const DropAction drop_action;
const GiveAction give_action;
const UseAction use_action;
const BowAction bow_action;
const WaveAction wave_action;
const SkillAction skill_action;

/* by code (status2) */
const Action *const actions[] = {
        &attack_action,          &pickup_action,       &drop_action, &give_action, &use_action,
        &attack_surround_action, &attack_other_action, &bow_action,  &wave_action, &skill_action};
static_assert(ACT_ATTACK == 0 && ACT_PICKUP == 1 && ACT_DROP == 2 && ACT_GIVE == 3 && ACT_USE == 4 &&
                      ACT_ATTACK_SURROUND == 5 && ACT_ATTACK_OTHER == 6 && ACT_BOW == 7 && ACT_WAVE == 8 &&
                      ACT_SKILL == 9,
              "actions[] follows the codes");

} // namespace

void Action::follow(Character) const
{}

const Action *action_by_code(int code)
{
    return code >= 0 && code < (int)ARRAYSIZE(actions) ? actions[code] : nullptr;
}

/* start misc action <what> (status2, see MiscMotion::end) towards the tile in
   front: the four straight facings only, not off the map. Facing right,
   the edge is checked with y against MAPX, as it always was. */
void Action::start_toward_front(Character cn, int what)
{
    switch (cn->dir) {
    case DX_UP:
        if (cn->y > 0) {
            cn->status = 160;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    case DX_DOWN:
        if (cn->y < MAPY - 1) {
            cn->status = 168;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    case DX_LEFT:
        if (cn->x > 0) {
            cn->status = 176;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    case DX_RIGHT:
        if (cn->y < MAPX - 1) {
            cn->status = 184;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    default:
        cn->cerrno = ERR_FAILED;
        break;
    }
}
