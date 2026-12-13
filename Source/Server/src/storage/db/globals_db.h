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
 * The global record (struct global: counters, the clock, flags) and the
 * ban list (game/session/ban_list.h) in world.db (schema version 3), as
 * SlotTables (record_db.h).
 */
#ifndef OPENMERC_GLOBALS_DB_H
#define OPENMERC_GLOBALS_DB_H

#include <cstddef>
#include <vector>

#include "storage/db/record_db.h"

class BanList;
struct global;

/* the globals' fields, in table order, appended to out (see stored_bytes) */
void global_stored_bytes(const struct global &g, std::string &out);

/* game().world.globals as the one row of globals (GF_DIRTY too: set while a
   server runs, so a database left by a crash says so); loading keeps the
   i386 padding */
class GlobalsTable : public SlotTable {
  public:
    GlobalsTable();
    const char *name() const override
    {
        return "globals";
    }
    bool save_all(Db &db) override;
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    std::vector<unsigned char> copy_;
};

/* the ban list (positions kept; deleted entries not stored); an empty
   table loads as 0 (no bans) */
class BansTable : public SlotTable {
  public:
    explicit BansTable(BanList &list);
    const char *name() const override
    {
        return "bans";
    }
    bool save_all(Db &db) override;
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    BanList &list_;
    std::vector<unsigned char> copy_;
};

#endif
