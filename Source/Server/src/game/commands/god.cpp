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
#include "game/items/item_data.h"
#include "game/skills/skill_driver.h"

namespace {

void do_make_soulstone(Character cn, int cexp)
{
    int in, rank;

    in = Item::create(IT_SOULSTONE).nr();
    if (in) {
        rank = Ranks::rank_of(cexp);

        format_text(Item(in)->name, "Soulstone");
        format_text(Item(in)->reference, "soulstone");
        format_text(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, cexp);

        SoulstoneData(Item(in)).set_rank(rank);
        SoulstoneData(Item(in)).set_exp(cexp);
        Item(in)->temp = 0;
        Item(in)->driver = IDR_SOULSTONE;

        cn.take(Item(in));
    }
}

} // namespace

static void run_black(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_BLACK);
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
    int cn = c.nr();
    auto &arg = a.arg;
    game().login.set_limit(Character(cn), atoi(arg[1]));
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_create(Character(cn), atoi(arg[1]));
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_erase(Character(cn), Character(dbatoi(arg[1])), 0);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_gold_char(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]), arg[3]);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_GOD);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_IMMORTAL);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_change_pass(Character(cn), Character(dbatoi(arg[1])), arg[2]);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_purple(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(dbatoi(arg[1])), CF_GOLDEN);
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
    int cn = c.nr();
    god_grolm_start(Character(cn));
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_iinfo(Character(cn), atoi(arg[1]));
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_IMP);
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
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_LOOTING);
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
    int cn = c.nr();
    auto &arg = a.arg;
    exp_lower.apply(Character(cn), Character(Character(cn).char_from_arg(arg[1])), atoi(arg[2]));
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
    int cn = c.nr();
    god_set_gflag(Character(cn), GF_MAYHEM);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_erase(Character(cn), Character(dbatoi(arg[1])), 1);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_SAFE);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_save(Character(cn), Character(Character(cn).char_from_arg(arg[1])));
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_goto(Character(cn), Character(dbatoi(arg[1])), arg[2], arg[3]);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_skill(Character(cn), Character(Character(cn).char_from_arg(arg[1])), skill_lookup(arg[2]), atoi(arg[3]));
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
    int cn = c.nr();
    auto &arg = a.arg;
    do_make_soulstone(Character(cn), atoi(arg[1]));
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_set_flag(Character(cn), Character(Character(cn).char_from_arg(arg[1])), CF_STAFF);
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_summon(Character(cn), arg[1], arg[2], arg[3]);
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
    int cn = c.nr();
    god_tavern(Character(cn));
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
    int cn = c.nr();
    auto &arg = a.arg;
    god_tinfo(Character(cn), atoi(arg[1]));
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
    int cn = c.nr();
    god_unique(Character(cn));
}

const ChatCommand unique_command{
        .name = "unique",
        .who = Who::god,
        .section = &god_section,
        .summary = "who holds the unique items",
        .detail = "The unique items and who holds each of them.",
        .run = run_unique,
};
