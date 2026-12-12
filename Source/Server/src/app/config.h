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
 * Server settings from server.conf in the server's directory (next to world.db).
 *
 * Format: one "key = value" per line; '#' starts a comment anywhere in a
 * line (so a value can't hold one); blank lines are ignored; the last of
 * duplicate keys wins. A missing file is fine: every setting has a default.
 * See server.conf.example for the known keys. A setting that must be a number
 * and isn't is reported at load, and its default is used.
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
    /* a whole number / a number: def if the key isn't set or its value isn't a
       number (load has already said so: a typo is never read as 0) */
    int get_int(const char *key, int def) const;
    double get_double(const char *key, double def) const;

  private:
    std::map<std::string, std::string> settings;
    bool quiet = false;
};

#endif
