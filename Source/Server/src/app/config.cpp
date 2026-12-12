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
 * Server settings (see config.h).
 */
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <map>
#include <string>

#include "app/config.h"
#include "core/server.h"
#include "app/game_log.h"

/* the settings that are numbers (a typo in one is reported at load, never read as 0) */
static const char *const whole_numbers[] = {"web_port",           "web_timeout_ms",  "console_warnings", "log_keep",
                                            "checkpoint_minutes", "checkpoint_keep", "snapshot_seconds"};
static const char *const decimals[] = {"log_max_mb"};

static bool whole_number(const std::string &v, long &out)
{
    char *end;

    errno = 0;
    out = strtol(v.c_str(), &end, 10);
    return !v.empty() && !*end && errno == 0 && out >= INT_MIN && out <= INT_MAX;
}

static bool decimal(const std::string &v, double &out)
{
    char *end;

    errno = 0;
    out = strtod(v.c_str(), &end);
    return !v.empty() && !*end && errno == 0;
}

static std::string trim(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");

    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

int Config::load_quiet(void)
{
    int r;

    quiet = true;
    r = load("server.conf");
    quiet = false;
    return r;
}

int Config::load(const char *file)
{
    FILE *f = fopen(file, "r");
    char line[1024];
    int lineno = 0, bad = 0;

    settings.clear();
    if (!f) {
        if (errno == ENOENT) {
            if (!quiet) {
                xlog("No %s, using the default settings", file);
            }
            return 0;
        }
        xlog("Cannot read %s: %s", file, strerror(errno));
        return -1;
    }

    while (fgets(line, sizeof(line), f)) {
        std::string s(line);
        size_t eq;

        lineno++;
        s = trim(s.substr(0, s.find('#')));
        if (s.empty()) {
            continue;
        }
        eq = s.find('=');
        if (eq == std::string::npos || trim(s.substr(0, eq)).empty()) {
            xlog("%s:%d: expected \"key = value\"", file, lineno);
            bad++;
            continue;
        }
        settings[trim(s.substr(0, eq))] = trim(s.substr(eq + 1));
    }
    fclose(f);

    for (const char *key : whole_numbers) {
        long n;

        if (settings.count(key) && !whole_number(settings[key], n)) {
            xlog("%s: %s = \"%s\" is not a whole number, using the default", file, key, settings[key].c_str());
            bad++;
        }
    }
    for (const char *key : decimals) {
        double n;

        if (settings.count(key) && !decimal(settings[key], n)) {
            xlog("%s: %s = \"%s\" is not a number, using the default", file, key, settings[key].c_str());
            bad++;
        }
    }

    if (!quiet) {
        xlog("Read %d setting(s) from %s", (int)settings.size(), file);
    }
    return bad ? -1 : 0;
}

const char *Config::get(const char *key, const char *def) const
{
    auto i = settings.find(key);

    return i == settings.end() ? def : i->second.c_str();
}

int Config::get_int(const char *key, int def) const
{
    auto i = settings.find(key);
    long n;

    return i != settings.end() && whole_number(i->second, n) ? (int)n : def;
}

double Config::get_double(const char *key, double def) const
{
    auto i = settings.find(key);
    double n;

    return i != settings.end() && decimal(i->second, n) ? n : def;
}
