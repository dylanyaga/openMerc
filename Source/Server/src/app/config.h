/*
 * Server settings from server.conf in the server's directory (next to world.db).
 *
 * Format: one "key = value" per line; '#' starts a comment anywhere in a
 * line (so a value can't hold one); blank lines are ignored; the last of
 * duplicate keys wins. A missing file is fine: every setting has a default.
 * See server.conf.example for the known keys.
 *
 * One Config belongs to the application (app().config).
 */
#ifndef OPENMERC_CONFIG_H
#define OPENMERC_CONFIG_H

#include <map>
#include <string>

class Config {
  public:
    /* read the settings (forgets the old ones first); 0 = ok or no file, -1 = error */
    int load(const char *file);
    /* server.conf without the "Read N settings" line (CLI client commands); errors still show */
    int load_quiet(void);
    /* the value of key, or def if it isn't set; valid until the next load */
    const char *get(const char *key, const char *def) const;

  private:
    std::map<std::string, std::string> settings;
    bool quiet = false;
};

#endif
