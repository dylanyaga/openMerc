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

    for (n = 0; n < 40; n += sizeof(int)) {
        memcpy(&part, &rec().name[n], sizeof part);
        id ^= part;
    }

    id ^= rec().pass1;
    id ^= rec().pass2;

    return id;
}

/* CS, 991128: Ranks rearranged for clarity */
const char *rank_name[RANKS] = {
        "Private",
        "Private First Class",
        "Lance Corporal", // 0 1 2
        "Corporal",
        "Sergeant",
        "Staff Sergeant", // 3 4 5
        "Master Sergeant",
        "First Sergeant",
        "Sergeant Major", // 6 7 8
        "Second Lieutenant",
        "First Lieutenant",
        "Captain", // 9 10 11

        "Major",
        "Lieutenant Colonel",
        "Colonel", // 12 13 14
        "Brigadier General",
        "Major General",
        "Lieutenant General", // 15 16 17
        "General",
        "Field Marshal",
        "Knight of openMerc", // 18 19 20
        "Baron of openMerc",
        "Earl of openMerc",
        "Warlord of openMerc" // 21 22 23
};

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
        *str = toupper(*str);
        for (str++; *str; str++) {
            *str = tolower(*str);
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

/* Convert a time difference in ticks to a number of months, days, hours, minutes */
/* NOTE: The time string returned is a shared static, so it will not keep fresh
   if someone else calls this function. */
char *ago_string(int dt)
{
    int minutes, hours, days, months;
    static char when_string[100];

    minutes = dt / (60 * TICKS);
    if (minutes <= 0) {
        strcpy(when_string, "just now");
    } else if (minutes < 60) {
        sprintf(when_string, "%d minutes ago", minutes);
    } else {
        hours = minutes / 60;
        if (hours <= 36) {
            sprintf(when_string, "%d hours ago", hours);
        } else {
            days = hours / 24;
            if (days <= 61) {
                sprintf(when_string, "%d days ago", days);
            } else {
                months = days / 30; // This is sloppy, I know.
                sprintf(when_string, "%d months ago", months);
            }
        }
    }
    return when_string;
}

/*
 #define SIZE 50

   void test_filesend(int nr,int size)
   {
        static char buf[16384];
        int n,trans;
        static int sent=0;

        for (n=0; n<sizeof(buf); n++) buf[n]=RANDOM(256);

        sent+=size/3;

        trans=(SIZE*game().net.connection(nr).rtick)-sent;

        if (trans<5) return;

        trans=min(1024,trans);

        plog(nr,"trans=%d, allow=%d, sent=%d",trans,(SIZE*game().net.connection(nr).rtick),sent);

        buf[0]=SV_IGNORE;
 *(unsigned int*)(buf+1)=trans;
        xsend(nr,buf,trans);
        sent+=trans;

   }*/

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
