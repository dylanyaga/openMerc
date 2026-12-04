/*
 * #help: the text for every # command, one row per row of god_commands[]
 * that has a handler (same name, same Who: tests/test_command_help.cpp
 * checks both ways), and the two ways of showing it: #help lists the
 * commands the speaker may use, by section, one line each (at most 48
 * columns, the old client's width); #help <command> explains one, finding
 * it the way the command lookup does.
 *
 * Adding a command: a row here too, in its section in alphabetical order.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/helper.h"
#include "game/commands.h"

using S = HelpSection;

const CommandHelp command_help[] = {
        /* ---- everyone ---- */
        {"afk", Who::any_player, S::player, "[<message>]", "away from keyboard",
         "Marks you as away. Who #tells you is told so, with your message (up to 48 characters) if you gave one. Say "
         "#afk again when you are back."},
        {"allow", Who::any_player, S::player, "<player>", "who may loot your grave",
         "Lets that player take the items from your grave after you die. One player at a time; #allow alone allows "
         "nobody again."},
        {"balance", Who::any_player, S::player, "", "bank balance and rent",
         "In a bank: your account's balance, your depot's rent, and what the bank sold or charged for the rent since "
         "you last asked."},
        {"bow", Who::not_shutup, S::player, "", "you bow", "You bow. Not while the gods keep you quiet."},
        {"deposit", Who::any_player, S::player, "<gold> [<silver>]", "money into the bank",
         "In a bank: moves that much money from your purse into your account."},
        {"depot", Who::any_player, S::player, "", "open your bank depot",
         "In a bank: opens your depot, where you can store up to 62 items for a rent per item."},
        {"emote", Who::anyone, S::player, "<text>", "act something out",
         "Everyone near you reads \"<your name> <text>.\", e.g. #emote smiles. The same as #me."},
        {"fightback", Who::anyone, S::player, "", "toggle fighting back",
         "Switches automatic fighting back on or off: when on (the start), you strike back at whoever attacks you."},
        {"follow", Who::any_player, S::player, "<player>|self", "walk after a player",
         "You walk after that player wherever they go. #follow self stops; #follow alone says whom you follow."},
        {"gold", Who::anyone, S::player, "<amount>", "gold from purse to hand",
         "Takes that many gold coins out of your purse onto your mouse cursor, to give to someone or drop. Your "
         "cursor must be empty."},
        {"gtell", Who::any_player, S::player, "<text>", "tell your group",
         "Sends the text to everyone in your group (#group)."},
        {"group", Who::any_player, S::player, "[<player>]", "group with a player",
         "Adds the player to your group, or removes them. The group works once both have added each other; up to 9 "
         "others, at most 3 ranks apart (more at the highest ranks). #group alone lists your group with hit points, "
         "endurance and mana."},
        {"help", Who::anyone, S::player, "[<command>]", "this list, or one command",
         "#help lists the commands you can use; #help <command> explains one."},
        {"ignore", Who::any_player, S::player, "[<player>]", "ignore tells and shouts",
         "Adds the player to your ignore list, or removes them: you no longer hear their #tell and #shout. Up to 10 "
         "names; #ignore alone shows the list."},
        {"iignore", Who::any_player, S::player, "[<player>]", "ignore all their talk",
         "Like #ignore, and you also stop hearing what they say near you. A list of its own, up to 10 names."},
        {"lag", Who::any_player, S::player, "<seconds>", "turn to stone when lagging",
         "When your connection lags more than that many seconds (3 to 20), your character turns to stone until it "
         "catches up, and nothing can attack it meanwhile. #lag 0 turns it off."},
        {"me", Who::anyone, S::player, "<text>", "act something out", "The same as #emote."},
        {"noshout", Who::any_player, S::player, "", "toggle hearing shouts",
         "Switches hearing other players' #shout off or on."},
        {"notell", Who::any_player, S::player, "", "toggle hearing tells",
         "Switches hearing #tell off or on. Gods still get through."},
        {"password", Who::anyone, S::player, "[<password>]", "set your password",
         "Sets the password this character asks for at login (up to 15 characters). #password alone removes it."},
        {"purple", Who::player_not_god, S::player, "", "join the Purple One",
         "Works only right after a priest of the Purple One offers it: you become a player killer, who may attack "
         "and be attacked by other purple players. #skua leaves again."},
        {"seen", Who::anyone, S::player, "<player>", "when a player was last on",
         "Tells you when that player last logged in or out."},
        {"shout", Who::anyone, S::player, "<text>", "talk to all players",
         "Every player hears it, unless they turned shouts off or ignore you. Costs 50 endurance."},
        {"skua", Who::anyone, S::player, "", "leave the Purple One",
         "Brings a purple player back to Skua, after 30 days without attacking a player (it says how many are "
         "left)."},
        {"sort", Who::anyone, S::player, "[<order>]", "sort your backpack",
         "Sorts your backpack by letters, the first counting most: w weapons, a armour, p potions and other items "
         "used up, h hit points, e endurance, m mana, v value. Ties go by value. Example: #sort wa."},
        {"spellignore", Who::any_player, S::player, "", "don't fight back at spells",
         "Switches whether a spell cast at you makes you fight back."},
        {"tell", Who::anyone, S::player, "<player> <text>", "tell a player privately",
         "Only that player reads it. Tells you if they are away (#afk)."},
        {"time", Who::anyone, S::player, "", "Astonian date and time", "The time and date in Astonia."},
        {"wave", Who::not_shutup, S::player, "", "you wave", "You wave. Not while the gods keep you quiet."},
        {"who", Who::anyone, S::player, "", "players online", "Lists the players online with rank and area."},
        {"withdraw", Who::any_player, S::player, "<gold> [<silver>]", "money from the bank",
         "In a bank: moves that much money from your account into your purse."},

        /* ---- Purple of Honour leader (and gods) ---- */
        {"poh", Who::poh_leader, S::poh_leader, "<player>", "add/remove a POH member",
         "Makes the player a member of the Purple of Honour, or no longer one."},
        {"pol", Who::poh_leader, S::poh_leader, "<player>", "add/remove a POH leader",
         "Makes the player a leader of the Purple of Honour, or no longer one."},

        /* ---- staff, imps and gods ---- */
        {"announce", Who::god_imp_usurp_staff, S::staff, "<text>", "message to all players",
         "Every player reads the text, in green."},
        {"caution", Who::god_imp_usurp_staff, S::staff, "<text>", "warning to all players",
         "Every player reads the text, in red."},
        {"info", Who::god_imp_usurp_staff, S::staff, "[<char>]", "a character's stats",
         "Rank, hit points, endurance, mana, speed and money; imps and gods see more (kills, luck, online time). "
         "Staff can look up players only, and nobody but gods can look up a god."},
        {"look", Who::god_imp_usurp_staff, S::staff, "[<char>]", "look at a character",
         "Shows the character as if you clicked on them, from anywhere."},
        {"shutup", Who::god_imp_usurp_staff, S::staff, "<char>", "toggle someone's voice",
         "Stops the character from talking, telling and shouting until the next Astonian day, or lets them again. "
         "Imps are told when staff use it."},
        {"stell", Who::god_imp_usurp_staff, S::staff, "<text>", "tell all staff",
         "Sends the text to every staff member, imp and god (unless they turned it off with #nostaff)."},
        {"who", Who::god_imp_usurp_staff, S::staff, "", "players, with numbers",
         "Lists the players online with their character numbers, experience and area. Imps and gods also see "
         "hidden players, usurped NPCs and invisible characters below their level."},

        /* ---- imps and gods ---- */
        {"addban", Who::god_imp, S::imp, "<player>", "ban a player's networks",
         "Bans every network (the first three numbers of an address) the player logged in from. #listban shows the "
         "list."},
        {"ccp", Who::imp, S::imp, "<char>", "toggle the CCP flag",
         "Toggles the flag that marks an imp's own body while usurping. For repairs only."},
        {"delban", Who::god_imp_usurp, S::imp, "<number>", "remove a ban",
         "Removes that entry (#listban shows the numbers) from the ban list."},
        {"enemy", Who::god_imp_usurp, S::imp, "<NPC> [<char>]", "make an NPC fight",
         "The NPC attacks the character, or stops if it already was its enemy. #enemy <NPC> alone lists its "
         "enemies."},
        {"enter", Who::god_imp, S::imp, "", "fake entering the game",
         "Makes you visible and listed again, and everyone is told you entered."},
        {"exit", Who::usurp, S::imp, "", "end #usurp",
         "Back to your own body, at the temple; the rights the NPC had are dropped."},
        {"force", Who::god_imp_usurp, S::imp, "<char> <text>", "make a char say something",
         "The character says the text as if they had typed it. Only gods may force players."},
        {"gargoyle", Who::god_imp, S::imp, "", "play a new gargoyle",
         "Makes a gargoyle and usurps it (#usurp). #exit to come back."},
        {"give", Who::god_imp_usurp, S::imp, "<char>", "give the held item",
         "Gives the item on your mouse cursor to the character."},
        {"goto", Who::god_imp_usurp, S::imp, "<where>", "go to a char or place",
         "#goto <char> goes to the character, #goto <x> <y> to a position, #goto n|e|s|w <steps> that far in that "
         "direction."},
        {"grolm", Who::god_imp, S::imp, "", "play a new grolm",
         "Makes a grolm and usurps it (#usurp). #exit to come back."},
        {"grolminfo", Who::god_imp, S::imp, "", "the grolm runner's state",
         "Where Grolmy the runner is (at home, out, coming back), its runs and the minutes since it was home."},
        {"immortal", Who::usurp, S::imp, "", "toggle immortal (usurping)",
         "While usurping: makes the NPC you play immortal, or mortal again."},
        {"infrared", Who::god_imp_usurp, S::imp, "[<char>]", "toggle seeing in the dark",
         "The character sees in the dark, or no longer does."},
        {"invisible", Who::god_imp_usurp, S::imp, "[<char>]", "toggle invisibility",
         "Makes the character invisible, or visible again. Only those of a higher level see an invisible "
         "character."},
        {"ipshow", Who::god_imp_usurp, S::imp, "<player>", "a player's addresses",
         "The last addresses the player logged in from."},
        {"itell", Who::god_imp_usurp, S::imp, "<text>", "tell all imps", "Sends the text to every imp and god."},
        {"kick", Who::god_imp_usurp, S::imp, "<player>", "throw a player out",
         "Logs the player out at once; they cannot log in again until the next Astonian day (about 80 minutes)."},
        {"leave", Who::god_imp, S::imp, "", "fake leaving the game",
         "Makes you invisible and hidden from #who, and everyone is told you left."},
        {"listban", Who::god_imp_usurp, S::imp, "", "show the ban list", "The banned networks, by number."},
        {"listblack", Who::god_imp_usurp, S::imp, "", "show the black list", "The players on the black list (#black)."},
        {"listgolden", Who::god_imp_usurp, S::imp, "", "show the golden list",
         "The players on the golden list (#golden)."},
        {"listimps", Who::god_imp_usurp, S::imp, "", "show all imps", "Every imp, online or not."},
        {"luck", Who::god_imp_usurp, S::imp, "<player> <value>", "set a player's luck",
         "Sets the player's luck (#info shows it). #noluck sets it negative."},
        {"mark", Who::god_imp_usurp, S::imp, "<player> [<text>]", "a note on a player",
         "Keeps a note on the player for the gods; #mark <player> alone removes it."},
        {"mirror", Who::god_imp_usurp, S::imp, "<player> [<bonus>]", "hostile copy",
         "Makes a copy of the player beside you that attacks them: their attributes and skills, bare-handed with "
         "their weapon skill plus the bonus, and your weapon and armour values."},
        {"name", Who::god_imp_usurp, S::imp, "<char> <name>", "rename a thrall",
         "Renames one of your thralls (gods: any character); 3 to 35 characters."},
        {"nodesc", Who::god_imp_usurp, S::imp, "<player>", "remove a description",
         "Replaces the player's description and stops them changing it; again to let them."},
        {"nolist", Who::god_imp, S::imp, "<player>", "hide from the web lists",
         "Hides the player from the web site's player lists, or shows them again."},
        {"noluck", Who::god_imp_usurp, S::imp, "<player> <value>", "set luck to -value",
         "Sets the player's luck to minus the value."},
        {"nostaff", Who::god_imp_usurp, S::imp, "", "toggle hearing #stell", "Switches hearing #stell off or on."},
        {"nowho", Who::god_imp, S::imp, "[<char>]", "toggle hidden from #who",
         "Hides the character from players' #who, or lists them again."},
        {"npclist", Who::god_imp_usurp, S::imp, "<name>", "find NPCs by name",
         "NPCs (C) and NPC templates (T) whose name contains the text (3 to 35 characters), with their numbers."},
        {"raise", Who::god_imp_usurp, S::imp, "<char> <exp>", "give experience",
         "Gives the character that much experience; the player is told."},
        {"recall", Who::god_imp_usurp, S::imp, "", "go to the temple", "Takes you to the temple at 512,512."},
        {"respawn", Who::god_imp_usurp, S::imp, "<template>", "respawn an NPC now",
         "The NPCs of that character template (#npclist shows the numbers) respawn at once."},
        {"slap", Who::god_imp_usurp, S::imp, "<char>", "slap someone",
         "Costs the character 5 hit points, endurance and mana; everyone near sees it."},
        {"sprite", Who::god_imp_usurp, S::imp, "<char> <0-31>", "change an NPC's look",
         "Gives the character another sprite set (not 14, which is world graphics). Gods may change players too."},
        {"temple", Who::god_imp_usurp, S::imp, "", "go to 800,800", "Takes you to the position 800,800."},
        {"thrall", Who::god_imp_usurp, S::imp, "<name> [<rank>]", "NPC copy as thrall",
         "Makes a harmless copy of an NPC that follows and protects you for up to a week. The second word, a rank "
         "number or another part of the name, picks among NPCs of that name."},
        {"usurp", Who::god_imp_usurp, S::imp, "<NPC>", "play an NPC",
         "You play the NPC; your own body waits, away, out of the world. #exit to come back."},
        {"write", Who::god_imp_usurp, S::imp, "<text>", "write a scroll",
         "Puts a parchment with the text (under 199 characters) in your backpack."},

        /* ---- gods ---- */
        {"black", Who::god, S::god, "<player>", "toggle the black list",
         "Players on the black list wait longer in the login queue (#cap)."},
        {"cap", Who::god, S::god, "<players>", "limit the players online",
         "From that many players on, the rest wait in a queue (staff and the golden list first; gods always get "
         "in). #cap 0 turns it off."},
        {"create", Who::god, S::god, "<template>", "make an item",
         "Puts a new item of that template (one that can be taken) in your backpack."},
        {"erase", Who::god, S::god, "<NPC>", "kill an NPC", "The NPC dies at once. For players use #perase."},
        {"ggold", Who::god, S::god, "<char> <gold> [<silver>]", "give money",
         "Adds the money to the character's purse; they are told."},
        {"god", Who::god, S::god, "<player>", "toggle god rights", "Makes the player a god, or no longer one."},
        {"golden", Who::god, S::god, "<player>", "toggle the golden list",
         "Players on the golden list get in first when the server is full (#cap) and log in even from banned "
         "networks."},
        {"grolmstart", Who::god, S::god, "", "send Grolmy on a run", "Sends Grolmy the runner out, if it is at home."},
        {"iinfo", Who::god, S::god, "<item number>", "describe an item", "The item, its owner and its position."},
        {"immortal", Who::god, S::god, "[<char>]", "toggle immortal", "Makes the character immortal, or mortal again."},
        {"imp", Who::god, S::god, "<player>", "toggle imp rights", "Makes the player an imp, or no longer one."},
        {"looting", Who::god, S::god, "", "toggle grave looting", "When on, evil NPCs loot players' graves."},
        {"lower", Who::god, S::god, "<char> <exp>", "take experience",
         "Takes that much experience from the character; they are told."},
        {"mayhem", Who::god, S::god, "", "toggle mayhem",
         "When on, NPCs fight better and players regenerate as on a new moon."},
        {"password", Who::god, S::god, "<player> [<pw>]", "a player's password",
         "Sets the player's login password; without one it is removed."},
        {"perase", Who::god, S::god, "<player>", "erase a player for good",
         "Logs the player out and deletes the character."},
        {"purple", Who::god, S::god, "[<char>]", "toggle purple (PK)",
         "Makes the character a player killer of the Purple One, or no longer one."},
        {"safe", Who::god, S::god, "[<char>]", "toggle god safety",
         "A god who is not safe may attack anyone and be attacked by anyone."},
        {"save", Who::god, S::god, "<player>", "export a login file",
         "Writes <name>.moa into export_dir (server.conf), which the player loads in the client to get their "
         "account back."},
        {"send", Who::god, S::god, "<char> <where>", "teleport someone",
         "#send <char> <char2> sends them to char2, #send <char> <x> <y> to a position."},
        {"skill", Who::god, S::god, "<char> <skill> <value>", "set a skill",
         "Sets the character's skill (by name) to the value, 0 to 199."},
        {"soulstone", Who::god, S::god, "<exp>", "make a soulstone",
         "Puts a soulstone holding that much experience in your backpack."},
        {"staff", Who::god, S::god, "<player>", "toggle staff rights",
         "Makes the player a staff member, or no longer one."},
        {"summon", Who::god, S::god, "<name> [<rank> [<n>]]", "fetch a char",
         "Brings the character in front of you. With a second word (a rank number or another part of the name) it "
         "picks the n-th such character."},
        {"tavern", Who::god_player, S::god, "", "log off at once", "Logs you off where you stand."},
        {"tinfo", Who::god, S::god, "<template>", "find an item of a template",
         "The first item of that template in the game, with its owner and position."},
        {"unique", Who::god, S::god, "", "who holds the unique items", "The unique items and who holds each of them."},

        /* ---- gods: debugging ---- */
        {"closenemey", Who::god, S::god_debug, "", "toggle NPCs' nearest enemy",
         "When on, fighting NPCs turn to the nearest enemy. (It reports itself as \"unknown\".)"},
        {"diffi", Who::god, S::god_debug, "<level>", "level of new pentagrams",
         "The level pentagrams placed in build mode get (21 until set)."},
        {"effect", Who::god, S::god_debug, "", "list the active effects", "Every effect in the game, by number."},
        {"init", Who::god, S::god_debug, "", "reload the name filters",
         "Reads the bad-names and bad-words lists again."},
        {"pktcl", Who::god, S::god_debug, "", "client commands to the log",
         "Writes how often each client command came in to the server log."},
        {"pktcnt", Who::god, S::god_debug, "", "packet counts to the log",
         "Writes the bytes sent per packet type to the server log."},
        {"prof", Who::god, S::god_debug, "", "toggle profiler reports",
         "Switches the profiler's reports to you on or off."},
        {"speedy", Who::god, S::god_debug, "", "toggle the load speed mode",
         "When on, the server sends less when it is heavily loaded."},
        {"stat", Who::god, S::god_debug, "", "server counts and flags",
         "Items, characters and effects in use, the moon, and the world flags."},
        {"top", Who::god, S::god_debug, "", "date and moon", "The Astonian date and the moon (never finished)."},

        /* ---- creators ---- */
        {"build", Who::creator, S::creator, "<mode>", "build mode",
         "Fills your backpack with building tools (0: map flags and grounds; other numbers: sets of walls and "
         "objects) and keeps your own items meanwhile. #build 0 in build mode ends it."},
        {"light", Who::creator, S::creator, "", "recompute all lights", "Recomputes the light of the whole map."},

        /* ---- greater gods ---- */
        {"creator", Who::greater_god, S::greater_god, "<player>", "toggle creator rights",
         "Makes the player a creator, or no longer one."},
        {"greatergod", Who::greater_god, S::greater_god, "<player>", "toggle greater god",
         "Makes the player a greater god, or no longer one."},
        {"greaterinv", Who::greater_god, S::greater_god, "<char>", "toggle greater invis",
         "Nobody sees the character at all; for yourself it also makes you invisible."},
        {"lookdepot", Who::greater_god, S::greater_god, "<player>", "a player's depot",
         "The items in the player's depot, with their numbers (for #steal)."},
        {"lookequip", Who::greater_god, S::greater_god, "<player>", "a player's worn items",
         "The items the player wears, with their numbers (for #steal)."},
        {"lookinv", Who::greater_god, S::greater_god, "<player>", "a player's backpack",
         "The items in the player's backpack, with their numbers (for #steal)."},
        {"steal", Who::greater_god, S::greater_god, "<player> <item>", "take a player's item",
         "Moves the item (its number from #lookinv, #lookdepot or #lookequip) into your backpack."},
};
const int command_help_count = (int)(sizeof(command_help) / sizeof(command_help[0]));

static const struct {
    const char *title;
    int font;
} sections[] = {
        {nullptr, 1},                    // player
        {"Purple of Honour leader:", 1}, // poh_leader
        {"Staff:", 2},                   // staff
        {"Imps:", 3},                    // imp
        {"Gods:", 3},                    // god
        {"Gods, for debugging:", 3},     // god_debug
        {"Creators:", 3},                // creator
        {"Greater gods:", 3},            // greater_god
};

std::string help_line(const CommandHelp &h)
{
    char head[64], line[128];

    snprintf(head, sizeof(head), "#%s%s%s", h.name, *h.args ? " " : "", h.args);
    snprintf(line, sizeof(line), "%-21s %s", head, h.summary);
    return line;
}

/* the help row of the command `word` means for this character, the way
   Character::command finds it; nullptr: no such command */
const CommandHelp *help_for(Character cn, const char *word)
{
    for (int n = 0; n < god_command_count; n++) {
        const GodCommand &e = god_commands[n];
        if (prefix(word, e.name) && command_allowed(e.who, cn->flags)) {
            if (!e.run) {
                return nullptr;
            }
            for (int k = 0; k < command_help_count; k++) {
                if (command_help[k].who == e.who && !strcmp(command_help[k].name, e.name)) {
                    return &command_help[k];
                }
            }
            return nullptr;
        }
    }
    return nullptr;
}

void show_help(Character cn, const char *topic)
{
    char word[40];
    int m = 0;

    if (topic) {
        while (*topic == '#' || *topic == '/' || isspace(*topic)) {
            topic++;
        }
        while (isalnum(*topic) && m < (int)sizeof(word) - 1) {
            word[m++] = tolower(*topic++);
        }
    }
    word[m] = 0;

    if (*word) {
        const CommandHelp *h = help_for(cn, word);
        if (!h) {
            cn.log(0, "There is no command #%s. #help lists them.\n", word);
            return;
        }
        cn.log(1, "#%s%s%s\n", h->name, *h->args ? " " : "", h->args);
        cn.log(1, "%s\n", h->detail);
        return;
    }

    for (int s = 0; s < (int)(sizeof(sections) / sizeof(sections[0])); s++) {
        bool shown = false;
        for (int k = 0; k < command_help_count; k++) {
            const CommandHelp &h = command_help[k];
            if ((int)h.section != s || !command_allowed(h.who, cn->flags)) {
                continue;
            }
            if (!shown) {
                cn.log(sections[s].font, " \n");
                cn.log(sections[s].font, "%s\n", sections[s].title ? sections[s].title : "Commands:");
                shown = true;
            }
            cn.log(sections[s].font, "%s\n", help_line(h).c_str());
        }
    }
    cn.log(1, " \n");
    cn.log(1, "You can type / instead of # and shorten a command (#gt for #gtell). #help <command> tells more about "
              "one.\n");
}
