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
 * The # commands (also typed with /): every command is a ChatCommand value
 * (its name, rank, #help text and what it runs), found by
 * Character::command() (game/commands/commands.cpp), which splits the typed line and
 * runs the first command whose name the typed word abbreviates and whose
 * rank fits (Who, game/commands/commands.h). The order of chat_commands()
 * (chat_command.cpp) decides what an abbreviation means; a guard in it ends
 * the search ("Unknown command"), which keeps short forms like #eras from
 * meaning #erase.
 *
 * The commands of a #help section share one file (game/commands/imp.cpp,
 * ...). Adding a command: its object there, its declaration below and its
 * place in chat_commands() (among the names with the same first letters).
 */
#ifndef OPENMERC_COMMANDS_CHAT_COMMAND_H
#define OPENMERC_COMMANDS_CHAT_COMMAND_H

#include <span>

#include "game/commands/commands.h"

class Character;

/* a #help list heading */
class HelpSection {
  public:
    constexpr HelpSection(int order, const char *title, int font) : order_(order), title_(title), font_(font)
    {}
    /* the sections are listed in this order */
    constexpr int order() const
    {
        return order_;
    }
    /* nullptr: the everyday commands ("Commands:") */
    constexpr const char *title() const
    {
        return title_;
    }
    /* the log font of its lines */
    constexpr int font() const
    {
        return font_;
    }

  private:
    int order_;
    const char *title_;
    int font_;
};

inline constexpr HelpSection player_section(0, nullptr, 1);
inline constexpr HelpSection poh_leader_section(1, "Purple of Honour leader:", 1);
inline constexpr HelpSection staff_section(2, "Staff:", 2);
inline constexpr HelpSection imp_section(3, "Imps:", 3);
inline constexpr HelpSection god_section(4, "Gods:", 3);
inline constexpr HelpSection god_debug_section(5, "Gods, for debugging:", 3);
inline constexpr HelpSection creator_section(6, "Creators:", 3);
inline constexpr HelpSection greater_god_section(7, "Greater gods:", 3);

struct ChatCommand {
    const char *name;
    /* who may use it */
    Who who;
    /* #help: the section it is listed under (nullptr: not listed, no help) */
    const HelpSection *section = nullptr;
    /* "" or e.g. "<player> <text>" */
    const char *args = "";
    /* the #help list line, after the name and args */
    const char *summary = "";
    /* #help <command> */
    const char *detail = "";
    void (*run)(Character c, CommandArgs &a);
};

/* every command, in the order Character::command() tries them */
std::span<const ChatCommand *const> chat_commands();

/* player.cpp */
extern const ChatCommand afk_command;
extern const ChatCommand allow_command;
extern const ChatCommand balance_command;
extern const ChatCommand bow_command;
extern const ChatCommand deposit_command;
extern const ChatCommand depot_command;
extern const ChatCommand emote_command;
extern const ChatCommand fightback_command;
extern const ChatCommand follow_command;
extern const ChatCommand gold_command;
extern const ChatCommand group_command;
extern const ChatCommand gtell_command;
extern const ChatCommand help_command;
extern const ChatCommand ignore_command;
extern const ChatCommand iignore_command;
extern const ChatCommand lag_command;
extern const ChatCommand me_command;
extern const ChatCommand noshout_command;
extern const ChatCommand notell_command;
extern const ChatCommand player_password_command;
extern const ChatCommand player_purple_command;
extern const ChatCommand player_who_command;
extern const ChatCommand seen_command;
extern const ChatCommand shout_command;
extern const ChatCommand skua_command;
extern const ChatCommand sort_command;
extern const ChatCommand spellignore_command;
extern const ChatCommand tell_command;
extern const ChatCommand time_command;
extern const ChatCommand wave_command;
extern const ChatCommand withdraw_command;

/* staff.cpp */
extern const ChatCommand announce_command;
extern const ChatCommand caution_command;
extern const ChatCommand info_command;
extern const ChatCommand look_command;
extern const ChatCommand shutup_command;
extern const ChatCommand staff_who_command;
extern const ChatCommand stell_command;

/* imp.cpp */
extern const ChatCommand addban_command;
extern const ChatCommand ccp_command;
extern const ChatCommand delban_command;
extern const ChatCommand enemy_command;
extern const ChatCommand enter_command;
extern const ChatCommand exit_command;
extern const ChatCommand force_command;
extern const ChatCommand gargoyle_command;
extern const ChatCommand give_command;
extern const ChatCommand goto_command;
extern const ChatCommand grolm_command;
extern const ChatCommand grolminfo_command;
extern const ChatCommand imp_immortal_command;
extern const ChatCommand infrared_command;
extern const ChatCommand invisible_command;
extern const ChatCommand ipshow_command;
extern const ChatCommand itell_command;
extern const ChatCommand kick_command;
extern const ChatCommand leave_command;
extern const ChatCommand listban_command;
extern const ChatCommand listblack_command;
extern const ChatCommand listgolden_command;
extern const ChatCommand listimps_command;
extern const ChatCommand luck_command;
extern const ChatCommand mark_command;
extern const ChatCommand mirror_command;
extern const ChatCommand name_command;
extern const ChatCommand nodesc_command;
extern const ChatCommand nolist_command;
extern const ChatCommand noluck_command;
extern const ChatCommand nostaff_command;
extern const ChatCommand nowho_command;
extern const ChatCommand npclist_command;
extern const ChatCommand raise_command;
extern const ChatCommand recall_command;
extern const ChatCommand respawn_command;
extern const ChatCommand slap_command;
extern const ChatCommand sprite_command;
extern const ChatCommand temple_command;
extern const ChatCommand thrall_command;
extern const ChatCommand usurp_command;
extern const ChatCommand write_command;

/* god.cpp */
extern const ChatCommand black_command;
extern const ChatCommand cap_command;
extern const ChatCommand create_command;
extern const ChatCommand erase_command;
extern const ChatCommand ggold_command;
extern const ChatCommand god_flag_command;
extern const ChatCommand god_immortal_command;
extern const ChatCommand god_password_command;
extern const ChatCommand god_purple_command;
extern const ChatCommand golden_command;
extern const ChatCommand grolmstart_command;
extern const ChatCommand iinfo_command;
extern const ChatCommand imp_flag_command;
extern const ChatCommand looting_command;
extern const ChatCommand lower_command;
extern const ChatCommand mayhem_command;
extern const ChatCommand perase_command;
extern const ChatCommand safe_command;
extern const ChatCommand save_command;
extern const ChatCommand send_command;
extern const ChatCommand skill_command;
extern const ChatCommand soulstone_command;
extern const ChatCommand staff_flag_command;
extern const ChatCommand summon_command;
extern const ChatCommand tavern_command;
extern const ChatCommand tinfo_command;
extern const ChatCommand unique_command;

/* god_debug.cpp */
extern const ChatCommand closenemey_command;
extern const ChatCommand diffi_command;
extern const ChatCommand effect_command;
extern const ChatCommand init_command;
extern const ChatCommand pktcl_command;
extern const ChatCommand pktcnt_command;
extern const ChatCommand prof_command;
extern const ChatCommand speedy_command;
extern const ChatCommand stat_command;
extern const ChatCommand weather_command;

/* greater_god.cpp */
extern const ChatCommand creator_flag_command;
extern const ChatCommand greatergod_flag_command;
extern const ChatCommand greaterinv_command;
extern const ChatCommand lookdepot_command;
extern const ChatCommand lookequip_command;
extern const ChatCommand lookinv_command;
extern const ChatCommand steal_command;

/* creator.cpp */
extern const ChatCommand build_command;
extern const ChatCommand light_command;

/* poh_leader.cpp */
extern const ChatCommand poh_command;
extern const ChatCommand pol_command;

#endif
