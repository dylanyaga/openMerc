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
 * The names of the characters seen: the server tells a name only when it is
 * asked (an AutoLook), so what is shown and not known yet is wanted, and the
 * frame loop asks for it. A number is given to another character later: the id
 * that comes with it tells them apart. client().world.names.
 */
#ifndef OPENMERC_CLIENT_KNOWN_NAMES_H
#define OPENMERC_CLIENT_KNOWN_NAMES_H

#include <string>
#include <vector>

class KnownNames {
  public:
    int wanted = 0; /* the last character shown without its name, 0 = none */

    /* the server's answer about character nr */
    void told(int nr, const char *name, unsigned short id);
    bool knows(int nr) const;

    /* the name of character nr, "" (and wanted) when it is not known */
    const std::string &of(int nr);
    /* what stands over it: its name, its health in percent, both or nothing, as the player has chosen */
    std::string label(int nr, unsigned short id, int percent, bool show_name, bool show_percent);

  private:
    struct Entry {
        bool known = false;
        std::string name;
        unsigned short id = 0;
    };
    std::vector<Entry> entries_; /* by character number */

    Entry &entry(int nr);
};

#endif
