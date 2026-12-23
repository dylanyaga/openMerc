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
 * #help, from the commands' own help (game/commands/chat_command.h):
 * #help lists the commands the speaker may use, by section, sorted by
 * name, one line each (at most 48 columns, the old client's width:
 * tests/test_command_help.cpp checks); #help <command> explains one,
 * finding it the way the command lookup does.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "game/commands/commands.h"
#include "game/commands/chat_command.h"

std::string help_line(const ChatCommand &c)
{
    char head[64], line[128];

    snprintf(head, sizeof(head), "#%s%s%s", c.name, *c.args ? " " : "", c.args);
    snprintf(line, sizeof(line), "%-21s %s", head, c.summary);
    return line;
}

const ChatCommand *help_for(Character cn, const char *word)
{
    for (const ChatCommand *e : chat_commands()) {
        if (prefix(word, e->name) && command_allowed(e->who, cn->flags)) {
            return e->section ? e : nullptr;
        }
    }
    return nullptr;
}

void show_help(Character cn, const char *topic)
{
    char word[40];
    int m = 0;

    if (topic) {
        while (*topic == '#' || *topic == '/' || isspace((unsigned char)*topic)) {
            topic++;
        }
        while (isalnum((unsigned char)*topic) && m < (int)sizeof(word) - 1) {
            word[m++] = tolower((unsigned char)*topic++);
        }
    }
    word[m] = 0;

    if (*word) {
        const ChatCommand *h = help_for(cn, word);
        if (!h) {
            cn.log(0, "There is no command #%s. #help lists them.\n", word);
            return;
        }
        cn.log(1, "#%s%s%s\n", h->name, *h->args ? " " : "", h->args);
        cn.log(1, "%s\n", h->detail);
        return;
    }

    std::vector<const ChatCommand *> listed;
    for (const ChatCommand *e : chat_commands()) {
        if (e->section && command_allowed(e->who, cn->flags)) {
            listed.push_back(e);
        }
    }
    std::sort(listed.begin(), listed.end(), [](const ChatCommand *a, const ChatCommand *b) {
        if (a->section->order() != b->section->order()) {
            return a->section->order() < b->section->order();
        }
        return strcmp(a->name, b->name) < 0;
    });
    const HelpSection *shown = nullptr;
    for (const ChatCommand *e : listed) {
        const HelpSection *s = e->section;
        if (s != shown) {
            cn.log(s->font(), " \n");
            cn.log(s->font(), "%s\n", s->title() ? s->title() : "Commands:");
            shown = s;
        }
        cn.log(s->font(), "%s\n", help_line(*e).c_str());
    }
    cn.log(1, " \n");
    cn.log(1, "You can type / instead of # and shorten a command (#gt for #gtell). #help <command> tells more about "
              "one.\n");
}
