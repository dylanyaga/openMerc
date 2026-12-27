/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <filesystem>
#include "Common/sprite_numbers.h"
#include "core/common.h"
#include "app/cmdline.h"
#include "app/app.h"

/* the built-in server (common.h, set by make SERVER=host[:port]) */
ServerAddress::ServerAddress(void) : host(MHOST), port(MPORT)
{}

static const char *skip_space(const char *s)
{
    while (isspace((unsigned char)*s)) {
        s++;
    }
    return s;
}

/* copies the next word of s into out (at most size-1 characters); returns
   the text after it, or NULL when there is no word */
static const char *word(const char *s, char *out, size_t size)
{
    size_t n = 0;

    s = skip_space(s);
    if (!*s) {
        return NULL;
    }
    while (*s && !isspace((unsigned char)*s)) {
        if (n + 1 < size) {
            out[n++] = *s;
        }
        s++;
    }
    out[n] = 0;
    return s;
}

int parse_cmd(const char *s)
{
    char buf[160];

    s = skip_space(s);
    while (*s) {
        if (*s != '-') {
            return -2;
        }
        s++;
        switch (tolower((unsigned char)*s++)) {
        case 'd': {
            /* the graphics folder, with a '/' at the end (app().data_dir holds 256) */
            char dir[150];

            if (!(s = word(s, dir, sizeof(dir)))) {
                return -1;
            }
            snprintf(app().data_dir, sizeof(dir) + 2, "%s%s", dir, dir[strlen(dir) - 1] == '/' ? "" : "/");
            break;
        }
        case 'h':
            if (!skip_space(s)[0]) { /* no name: the one there is stays */
                return -1;
            }
            s = word(s, app().server.host, sizeof(app().server.host));
            break;
        case 'p':
            if (!(s = word(s, buf, sizeof(buf)))) {
                return -1;
            }
            app().server.port = atoi(buf);
            if (app().server.port < 1 || app().server.port > 65535) {
                return -1;
            }
            break;
        default:
            return -1;
        }
        s = skip_space(s);
    }
    return 1;
}

std::string sprites_folder(void)
{
    /* from Source/Client/build/linux, which is the current folder of the running game */
    static const char *const source = "../../../../Resources/Sprites";
    std::error_code ec;

    if (!app().data_dir[0] &&
        std::filesystem::is_regular_file(std::filesystem::path(source) / SPRITE_NUMBERS_FILE, ec)) {
        return source;
    }
    return std::string(app().data_dir) + "sprites";
}
