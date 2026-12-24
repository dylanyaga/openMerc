/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Helpers below the game: the character's identity hash, the rank names, text
   helpers and checked I/O. */

#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <ctype.h>
#include <errno.h>

#include "core/server.h"
#include "app/game_log.h"
#include "core/helper.h"

int Character::identity() const
{
    int id = 0, n;
    unsigned int part;
    char name[40] = {}; /* the name up to its end: what lies after it is not part of it */

    memcpy(name, rec().name, strnlen(rec().name, sizeof name));
    for (n = 0; n < (int)sizeof(name); n += sizeof(int)) {
        memcpy(&part, &name[n], sizeof part);
        id ^= part;
    }

    id ^= rec().pass1;
    id ^= rec().pass2;

    return id;
}

std::string filled(const char *line, std::initializer_list<const char *> values)
{
    std::string text;
    auto value = values.begin();

    for (const char *p = line; *p; p++) {
        if (p[0] != '%' || p[1] != 's' || value == values.end()) {
            text += *p;
            continue;
        }
        text += *value ? *value : "";
        if (value + 1 != values.end()) {
            value++;
        }
        p++;
    }
    return text;
}

const char *who_rank_name[RANKS] = {
        " Pvt ",
        " PFC ",
        " LCp ",
        " Cpl ",
        " Sgt ",
        " SSg ",
        " MSg ",
        " 1Sg ",
        " SgM ",
        "2Lieu",
        "1Lieu",
        "Captn",

        "Major",
        "LtCol",
        "Colnl",
        "BrGen",
        "MaGen",
        "LtGen",
        "Genrl",
        "FDMAR",
        "KNIGT",
        //"BARON",                "EARLA",                "WARLD",	// SH 04.04.2000
        "BARON",
        " EARL",
        "WARLD", // SH 04.04.2000
};

/* Convert case in str as for a proper name: 1st is capital, others lower.
   BEWARE, this function changes its argument! */
void titlecase_str(char *str)
{
    if (*str) {
        *str = toupper((unsigned char)*str);
        for (str++; *str; str++) {
            *str = tolower((unsigned char)*str);
        }
    }
}

/* Returns 1 if the <abbr> is an abbreviation of <name> */
int prefix(const char *abbr, const char *name)
{
    if (!*abbr) {
        return 0;
    }
    for (; *abbr; abbr++, name++) {
        if (*abbr != *name) {
            return 0;
        }
    }
    return 1;
}

std::string ago(int ticks)
{
    const int mins = ticks / minutes(1), hrs = mins / 60, days = hrs / 24;

    if (mins <= 0) {
        return "just now";
    }
    if (mins < 60) {
        return std::to_string(mins) + " minutes ago";
    }
    if (hrs <= 36) {
        return std::to_string(hrs) + " hours ago";
    }
    return days <= 61 ? std::to_string(days) + " days ago" : std::to_string(days / 30) + " months ago"; /* about */
}

/* read()/write() with the result checked: one call, exactly like the plain
   function (the callers handled no errors), but a failed or short transfer
   is logged instead of silently ignored */
ssize_t xread(int fd, void *buf, size_t len)
{
    ssize_t ret = read(fd, buf, len);

    if (ret != (ssize_t)len) {
        xlog("read(%d, %zu bytes) returned %zd: %s", fd, len, ret, ret < 0 ? strerror(errno) : "short read");
    }
    return ret;
}

ssize_t xwrite(int fd, const void *buf, size_t len)
{
    ssize_t ret = write(fd, buf, len);

    if (ret != (ssize_t)len) {
        xlog("write(%d, %zu bytes) returned %zd: %s", fd, len, ret, ret < 0 ? strerror(errno) : "short write");
    }
    return ret;
}

std::string ordinal(int n)
{
    static const char *const endings[] = {"th", "st", "nd", "rd"};
    const int last = n % 10;

    return std::to_string(n) + endings[last <= 3 && n / 10 % 10 != 1 ? last : 0];
}
