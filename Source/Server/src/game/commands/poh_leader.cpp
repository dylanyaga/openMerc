/*
 * The # commands #help lists for this section: the Purple of Honour leader's commands (game/commands/chat_command.h).
 */
#include "core/server.h"
#include "game/commands/chat_command.h"
#include "game/characters/do.h"
#include "game/god/god.h"

static void run_poh(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_POH);
}

const ChatCommand poh_command{
        .name = "poh",
        .who = Who::poh_leader,
        .section = &poh_leader_section,
        .args = "<player>",
        .summary = "add/remove a POH member",
        .detail = "Makes the player a member of the Purple of Honour, or no longer one.",
        .run = run_poh,
};

static void run_pol(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_POH_LEADER);
}

const ChatCommand pol_command{
        .name = "pol",
        .who = Who::poh_leader,
        .section = &poh_leader_section,
        .args = "<player>",
        .summary = "add/remove a POH leader",
        .detail = "Makes the player a leader of the Purple of Honour, or no longer one.",
        .run = run_pol,
};
