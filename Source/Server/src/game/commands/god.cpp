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
 * The # commands #help lists for this section: the gods' commands (game/commands/chat_command.h).
 */
#include "core/server.h"
#include "game/commands/chat_command.h"
#include "core/helper.h"
#include "game/characters/do.h"
#include "game/god/god.h"
#include "game/items/items.h"
#include "game/skills/skill_driver.h"

static void run_black(Character c, CommandArgs &a)
{
    god_set_flag(c, Character(dbatoi(a.arg[1])), CF_BLACK);
}

const ChatCommand black_command{
        .name = "black",
        .who = Who::god,
        .section = &god_section,
        .args = "<player>",
        .summary = "toggle the black list",
        .detail = "Players on the black list wait longer in the login queue (#cap).",
        .run = run_black,
};

static void run_cap(Character c, CommandArgs &a)
{
    game().login.set_limit(c, atoi(a.arg[1]));
}

const ChatCommand cap_command{
        .name = "cap",
        .who = Who::god,
        .section = &god_section,
        .args = "<players>",
        .summary = "limit the players online",
        .detail =
                "From that many players on, the rest wait in a queue (staff and the golden list first; gods always get "
                "in). #cap 0 turns it off.",
        .run = run_cap,
};

static void run_create(Character c, CommandArgs &a)
{
    god_create(c, atoi(a.arg[1]));
}

const ChatCommand create_command{
        .name = "create",
        .who = Who::god,
        .section = &god_section,
        .args = "<template>",
        .summary = "make an item",
        .detail = "Puts a new item of that template (one that can be taken) in your backpack.",
        .run = run_create,
};

static void run_erase(Character c, CommandArgs &a)
{
    god_erase(c, Character(dbatoi(a.arg[1])), 0);
}

const ChatCommand erase_command{
        .name = "erase",
        .who = Who::god,
        .section = &god_section,
        .args = "<NPC>",
        .summary = "kill an NPC",
        .detail = "The NPC dies at once. For players use #perase.",
        .run = run_erase,
};

static void run_ggold(Character c, CommandArgs &a)
{
    god_gold_char(c, Character(c.char_from_arg(a.arg[1])), atoi(a.arg[2]), a.arg[3]);
}

const ChatCommand ggold_command{
        .name = "ggold",
        .who = Who::god,
        .section = &god_section,
        .args = "<char> <gold> [<silver>]",
        .summary = "give money",
        .detail = "Adds the money to the character's purse; they are told.",
        .run = run_ggold,
};

static void run_god_flag(Character c, CommandArgs &a)
{
    god_set_flag(c, Character(c.char_from_arg(a.arg[1])), CF_GOD);
}

const ChatCommand god_flag_command{
        .name = "god",
        .who = Who::god,
        .section = &god_section,
        .args = "<player>",
        .summary = "toggle god rights",
        .detail = "Makes the player a god, or no longer one.",
        .run = run_god_flag,
};

static void run_god_immortal(Character c, CommandArgs &a)
{
    god_set_flag(c, Character(c.char_from_arg(a.arg[1])), CF_IMMORTAL);
}

const ChatCommand god_immortal_command{
        .name = "immortal",
        .who = Who::god,
        .section = &god_section,
        .args = "[<char>]",
        .summary = "toggle immortal",
        .detail = "Makes the character immortal, or mortal again.",
        .run = run_god_immortal,
};

static void run_god_password(Character c, CommandArgs &a)
{
    god_change_pass(c, Character(dbatoi(a.arg[1])), a.arg[2]);
}

const ChatCommand god_password_command{
        .name = "password",
        .who = Who::god,
        .section = &god_section,
        .args = "<player> [<pw>]",
        .summary = "a player's password",
        .detail = "Sets the player's login password; without one it is removed.",
        .run = run_god_password,
};

static void run_god_purple(Character c, CommandArgs &a)
{
    god_set_purple(c, Character(c.char_from_arg(a.arg[1])));
}

const ChatCommand god_purple_command{
        .name = "purple",
        .who = Who::god,
        .section = &god_section,
        .args = "[<char>]",
        .summary = "toggle purple (PK)",
        .detail = "Makes the character a player killer of the Purple One, or no longer one.",
        .run = run_god_purple,
};

static void run_golden(Character c, CommandArgs &a)
{
    god_set_flag(c, Character(dbatoi(a.arg[1])), CF_GOLDEN);
}

const ChatCommand golden_command{
        .name = "golden",
        .who = Who::god,
        .section = &god_section,
        .args = "<player>",
        .summary = "toggle the golden list",
        .detail = "Players on the golden list get in first when the server is full (#cap) and log in even from banned "
                  "networks.",
        .run = run_golden,
};

static void run_grolmstart(Character c, CommandArgs &a)
{
    god_grolm_start(c);
}

const ChatCommand grolmstart_command{
        .name = "grolmstart",
        .who = Who::god,
        .section = &god_section,
        .summary = "send Grolmy on a run",
        .detail = "Sends Grolmy the runner out, if it is at home.",
        .run = run_grolmstart,
};

static void run_iinfo(Character c, CommandArgs &a)
{
    god_iinfo(c, Item(atoi(a.arg[1])));
}

const ChatCommand iinfo_command{
        .name = "iinfo",
        .who = Who::god,
        .section = &god_section,
        .args = "<item number>",
        .summary = "describe an item",
        .detail = "The item, its owner and its position.",
        .run = run_iinfo,
};

static void run_imp_flag(Character c, CommandArgs &a)
{
    god_set_flag(c, Character(c.char_from_arg(a.arg[1])), CF_IMP);
}

const ChatCommand imp_flag_command{
        .name = "imp",
        .who = Who::god,
        .section = &god_section,
        .args = "<player>",
        .summary = "toggle imp rights",
        .detail = "Makes the player an imp, or no longer one.",
        .run = run_imp_flag,
};

static void run_looting(Character c, CommandArgs &a)
{
    god_set_gflag(c, GF_LOOTING);
}

const ChatCommand looting_command{
        .name = "looting",
        .who = Who::god,
        .section = &god_section,
        .summary = "toggle grave looting",
        .detail = "When on, evil NPCs loot players' graves.",
        .run = run_looting,
};

static void run_lower(Character c, CommandArgs &a)
{
    exp_lower.apply(c, Character(c.char_from_arg(a.arg[1])), atoi(a.arg[2]));
}

const ChatCommand lower_command{
        .name = "lower",
        .who = Who::god,
        .section = &god_section,
        .args = "<char> <exp>",
        .summary = "take experience",
        .detail = "Takes that much experience from the character; they are told.",
        .run = run_lower,
};

static void run_mayhem(Character c, CommandArgs &a)
{
    god_set_gflag(c, GF_MAYHEM);
}

const ChatCommand mayhem_command{
        .name = "mayhem",
        .who = Who::god,
        .section = &god_section,
        .summary = "toggle mayhem",
        .detail = "When on, NPCs fight better and players regenerate as on a new moon.",
        .run = run_mayhem,
};

static void run_perase(Character c, CommandArgs &a)
{
    god_erase(c, Character(dbatoi(a.arg[1])), 1);
}

const ChatCommand perase_command{
        .name = "perase",
        .who = Who::god,
        .section = &god_section,
        .args = "<player>",
        .summary = "erase a player for good",
        .detail = "Logs the player out and deletes the character.",
        .run = run_perase,
};

static void run_safe(Character c, CommandArgs &a)
{
    god_set_flag(c, Character(c.char_from_arg(a.arg[1])), CF_SAFE);
}

const ChatCommand safe_command{
        .name = "safe",
        .who = Who::god,
        .section = &god_section,
        .args = "[<char>]",
        .summary = "toggle god safety",
        .detail = "A god who is not safe may attack anyone and be attacked by anyone.",
        .run = run_safe,
};

static void run_save(Character c, CommandArgs &a)
{
    god_save(c, Character(c.char_from_arg(a.arg[1])));
}

const ChatCommand save_command{
        .name = "save",
        .who = Who::god,
        .section = &god_section,
        .args = "<player>",
        .summary = "export a login file",
        .detail = "Writes <name>.moa into export_dir (server.conf), which the player loads in the client to get their "
                  "account back.",
        .run = run_save,
};

static void run_send(Character c, CommandArgs &a)
{
    god_goto(c, Character(dbatoi(a.arg[1])), a.arg[2], a.arg[3]);
}

const ChatCommand send_command{
        .name = "send",
        .who = Who::god,
        .section = &god_section,
        .args = "<char> <where>",
        .summary = "teleport someone",
        .detail = "#send <char> <char2> sends them to char2, #send <char> <x> <y> to a position.",
        .run = run_send,
};

static void run_skill(Character c, CommandArgs &a)
{
    god_skill(c, Character(c.char_from_arg(a.arg[1])), skill_lookup(a.arg[2]), atoi(a.arg[3]));
}

const ChatCommand skill_command{
        .name = "skill",
        .who = Who::god,
        .section = &god_section,
        .args = "<char> <skill> <value>",
        .summary = "set a skill",
        .detail = "Sets the character's skill (by name) to the value, 0 to 199.",
        .run = run_skill,
};

static void run_soulstone(Character c, CommandArgs &a)
{
    if (Item stone = make_soulstone(atoi(a.arg[1]))) {
        c.receive(stone);
    }
}

const ChatCommand soulstone_command{
        .name = "soulstone",
        .who = Who::god,
        .section = &god_section,
        .args = "<exp>",
        .summary = "make a soulstone",
        .detail = "Puts a soulstone holding that much experience in your backpack.",
        .run = run_soulstone,
};

static void run_staff_flag(Character c, CommandArgs &a)
{
    god_set_flag(c, Character(c.char_from_arg(a.arg[1])), CF_STAFF);
}

const ChatCommand staff_flag_command{
        .name = "staff",
        .who = Who::god,
        .section = &god_section,
        .args = "<player>",
        .summary = "toggle staff rights",
        .detail = "Makes the player a staff member, or no longer one.",
        .run = run_staff_flag,
};

static void run_summon(Character c, CommandArgs &a)
{
    god_summon(c, a.arg[1], a.arg[2], a.arg[3]);
}

const ChatCommand summon_command{
        .name = "summon",
        .who = Who::god,
        .section = &god_section,
        .args = "<name> [<rank> [<n>]]",
        .summary = "fetch a char",
        .detail = "Brings the character in front of you. With a second word (a rank number or another part of the "
                  "name) it "
                  "picks the n-th such character.",
        .run = run_summon,
};

static void run_tavern(Character c, CommandArgs &a)
{
    god_tavern(c);
}

const ChatCommand tavern_command{
        .name = "tavern",
        .who = Who::god_player,
        .section = &god_section,
        .summary = "log off at once",
        .detail = "Logs you off where you stand.",
        .run = run_tavern,
};

static void run_tinfo(Character c, CommandArgs &a)
{
    god_tinfo(c, atoi(a.arg[1]));
}

const ChatCommand tinfo_command{
        .name = "tinfo",
        .who = Who::god,
        .section = &god_section,
        .args = "<template>",
        .summary = "find an item of a template",
        .detail = "The first item of that template in the game, with its owner and position.",
        .run = run_tinfo,
};

static void run_unique(Character c, CommandArgs &a)
{
    god_unique(c);
}

const ChatCommand unique_command{
        .name = "unique",
        .who = Who::god,
        .section = &god_section,
        .summary = "who holds the unique items",
        .detail = "The unique items and who holds each of them.",
        .run = run_unique,
};
