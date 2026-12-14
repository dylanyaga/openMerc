/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The # commands in the order Character::command() tries them
 * (game/commands/chat_command.h): the first whose name the typed word
 * abbreviates and whose rank fits wins, so this order decides what an
 * abbreviation means.
 */
#include "core/server.h"
#include "game/commands/chat_command.h"

namespace {

/* a guard in the command order: a word it matches is an unknown command,
   whatever comes after it (#eras is not #erase, #s is not #shout). Not
   listed, no help. */
constexpr ChatCommand guard(const char *name, Who who)
{
    return {.name = name, .who = who, .run = [](Character c, CommandArgs &a) {
                c.log(0, "Unknown command #%s\n", a.arg[0]);
            }};
}

constexpr ChatCommand stop_eras = guard("eras", Who::god);
constexpr ChatCommand stop_passwor = guard("passwor", Who::god);
constexpr ChatCommand stop_purpl = guard("purpl", Who::not_god);
constexpr ChatCommand stop_peras = guard("peras", Who::god);
constexpr ChatCommand stop_rac = guard("rac", Who::anyone);
constexpr ChatCommand stop_rais = guard("rais", Who::anyone);
constexpr ChatCommand stop_s = guard("s", Who::anyone);
constexpr ChatCommand stop_u = guard("u", Who::anyone);

const ChatCommand *const commands[] = {
        &afk_command,
        &allow_command,
        &announce_command,
        &addban_command,
        &bow_command,
        &balance_command,
        &black_command,
        &build_command,
        &cap_command,
        &caution_command,
        &ccp_command,
        &closenemey_command,
        &create_command,
        &creator_flag_command,
        &deposit_command,
        &depot_command,
        &delban_command,
        &diffi_command,
        &effect_command,
        &emote_command,
        &enemy_command,
        &enter_command,
        &exit_command,
        &stop_eras,
        &erase_command,
        &fightback_command,
        &follow_command,
        &force_command,
        &gtell_command,
        &gold_command,
        &golden_command,
        &group_command,
        &gargoyle_command,
        &ggold_command,
        &give_command,
        &goto_command,
        &god_flag_command,
        &greatergod_flag_command,
        &greaterinv_command,
        &grolm_command,
        &grolminfo_command,
        &grolmstart_command,
        &help_command,
        &ignore_command,
        &iignore_command,
        &iinfo_command,
        &imp_immortal_command,
        &god_immortal_command,
        &imp_flag_command,
        &info_command,
        &init_command,
        &infrared_command,
        &invisible_command,
        &ipshow_command,
        &itell_command,
        &kick_command,
        &lag_command,
        &leave_command,
        &light_command,
        &look_command,
        &lookdepot_command,
        &lookinv_command,
        &lookequip_command,
        &looting_command,
        &lower_command,
        &luck_command,
        &listban_command,
        &listimps_command,
        &listgolden_command,
        &listblack_command,
        &mayhem_command,
        &mark_command,
        &me_command,
        &mirror_command,
        &noshout_command,
        &nostaff_command,
        &notell_command,
        &name_command,
        &nodesc_command,
        &nolist_command,
        &noluck_command,
        &nowho_command,
        &npclist_command,
        &stop_passwor,
        &god_password_command,
        &player_password_command,
        &poh_command,
        &pol_command,
        &prof_command,
        &god_purple_command,
        &stop_purpl,
        &player_purple_command,
        &stop_peras,
        &perase_command,
        &pktcnt_command,
        &pktcl_command,
        &stop_rac,
        &stop_rais,
        &raise_command,
        &recall_command,
        &respawn_command,
        &stop_s,
        &shout_command,
        &safe_command,
        &save_command,
        &seen_command,
        &send_command,
        &shutup_command,
        &skill_command,
        &skua_command,
        &slap_command,
        &sort_command,
        &soulstone_command,
        &speedy_command,
        &spellignore_command,
        &sprite_command,
        &stell_command,
        &stat_command,
        &staff_flag_command,
        &steal_command,
        &summon_command,
        &tell_command,
        &tavern_command,
        &temple_command,
        &thrall_command,
        &time_command,
        &tinfo_command,
        &stop_u,
        &unique_command,
        &usurp_command,
        &staff_who_command,
        &player_who_command,
        &wave_command,
        &weather_command,
        &withdraw_command,
        &write_command,
};

} // namespace

std::span<const ChatCommand *const> chat_commands()
{
    return commands;
}
