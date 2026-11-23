/*
 * Server settings (see config.h).
 */
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

#include "app/config.h"
#include "core/server.h"

static std::map<std::string, std::string> settings;

static std::string trim(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");

    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

static bool quiet = false;

int config_load_quiet(void)
{
    int r;

    quiet = true;
    r = config_load("server.conf");
    quiet = false;
    return r;
}

int config_load(const char *file)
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

    if (!quiet) {
        xlog("Read %d setting(s) from %s", (int)settings.size(), file);
    }
    return bad ? -1 : 0;
}

const char *config_get(const char *key, const char *def)
{
    auto i = settings.find(key);

    return i == settings.end() ? def : i->second.c_str();
}
