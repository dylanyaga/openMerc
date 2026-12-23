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
 * The name filter (name_filter.h): the bad name and bad word lists.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "game/session/name_filter.h"
#include "game/npc/conversation.h"

/* the entries of an open list file */
static std::vector<std::string> read_list(FILE *fp)
{
    std::vector<std::string> out;
    char buf[80], *dst, *src;

    while (fgets(buf, 79, fp)) {
        buf[79] = 0; // fgets is silly.

        dst = src = buf;

        while (*src) {
            if (isspace((unsigned char)*src)) {
                src++;
                continue;
            }
            if (*src == '\r' || *src == '\n') {
                break;
            }
            *dst++ = *src++;
        }
        *dst = 0;

        if (strlen(buf) < 3) {
            continue;
        }
        out.push_back(buf);
    }
    return out;
}

void NameFilter::load_names(void)
{
    FILE *fp = fopen("badnames.txt", "r");

    if (!fp) {
        return;
    }
    names_ = read_list(fp);
    fclose(fp);
}

void NameFilter::load_words(void)
{
    words_.clear();

    FILE *fp = fopen("badwords.txt", "r");

    if (!fp) {
        return;
    }
    words_ = read_list(fp);
    fclose(fp);
}

bool NameFilter::is_bad_name(const char *name) const
{
    if (strlen(name) > 15) {
        return true;
    }
    for (const std::string &bad : names_) {
        if (strstr(name, bad.c_str())) {
            return true;
        }
    }
    return false;
}

bool NameFilter::is_bad_word(const char *sentence) const
{
    std::string temp = sentence;

    for (char &ch : temp) {
        ch = (char)tolower((unsigned char)ch);
    }
    for (const std::string &bad : words_) {
        if (temp.find(bad) != std::string::npos) {
            return true;
        }
    }
    return false;
}
