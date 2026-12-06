/*
 * SkillAction's steps (game/actions/skill/skill_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/skill/skill_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void SkillAction::finish(Character cn) const
{
    game().map.notice_see(cn);

    cn.use_skill(cn->skill_target2); // skill_driver sets errno
}

void SkillAction::start(Character cn) const
{
    if (cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    switch (cn->dir) {
    case DX_UP:
        cn->status = 160;
        cn->status2 = ACT_SKILL;
        return;
    case DX_DOWN:
        cn->status = 168;
        cn->status2 = ACT_SKILL;
        return;
    case DX_LEFT:
        cn->status = 176;
        cn->status2 = ACT_SKILL;
        return;
    case DX_RIGHT:
        cn->status = 184;
        cn->status2 = ACT_SKILL;
        return;
    }
    cn->cerrno = ERR_FAILED;
}
