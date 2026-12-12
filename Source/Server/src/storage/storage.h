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
 * Storage: where the game's state lives between runs.
 *
 * The game always works on the World in memory (world.h); the Storage
 * loads it at start-up, makes it durable while the game runs and at
 * shutdown, and is told about the moments a player's state should be safe
 * on disk. Game code calls storage() and never assumes what is behind it
 * (tests put their own in with storage_override).
 *
 * SqliteStorage, the one implementation: the whole world in world.db
 * (world_db.h; a new one is made by merc-server init, an old .dat world
 * brought in by import-dat). At start-up every table is loaded into an
 * empty World; while the game runs, a snapshot of everything that changed
 * is taken between ticks every snapshot_seconds (server.conf, 10) and
 * within a second of a login, logout, transfer or ban change, and written
 * by a thread in one transaction (snapshot.h). A crash loses at most those
 * seconds, and the database is always one consistent moment of the world.
 * (The .dat files and their DatStorage are gone.)
 *
 * The player hooks take character numbers. A hook may be called for a
 * character that isn't a player (e.g. a shopkeeper in transfer()); the
 * storage decides what to do with it.
 */
#ifndef OPENMERC_STORAGE_H
#define OPENMERC_STORAGE_H

#include <cstddef>

class Storage {
  public:
    virtual ~Storage() = default;

    virtual const char *name() const = 0;
    /* one line for the console's stats */
    virtual void describe(char *buf, size_t size) const = 0;

    /* the world: load at start-up (false: cannot run), write back (wait:
	   until it is on disk; periodic calls don't wait), and save and close
	   at shutdown (the World is freed) */
    virtual bool open() = 0;
    virtual void sync(bool wait) = 0;
    virtual void close() = 0;

    /* a player entered the game (a new character too: its keys were
	   just made) / left it (after plr_logout cleared its position) */
    virtual void player_login(int cn) = 0;
    virtual void player_logout(int cn) = 0;

    /* value moved between cn and co (give, shop, depot; co may be an NPC
	   or cn itself): what both own now belongs together */
    virtual void transfer(int cn, int co) = 0;

    /* something worth saving soon changed (an admin edit) */
    virtual void save_soon() = 0;

    /* between two ticks (Game::step) */
    virtual void tick() = 0;

    /* the ban list (game/session/ban_list.h): read at start-up, written after each change */
    virtual void load_bans() = 0;
    virtual void save_bans() = 0;
};

struct SqliteState; /* storage.cpp: the database, the writer, the tables */

class SqliteStorage : public Storage {
  public:
    SqliteStorage();
    ~SqliteStorage() override;
    const char *name() const override
    {
        return "sqlite";
    }
    void describe(char *buf, size_t size) const override;
    bool open() override;
    void sync(bool wait) override;
    void close() override;
    void tick() override;
    void player_login(int) override
    {
        want_ = true;
    }
    void player_logout(int) override
    {
        want_ = true;
    }
    void transfer(int, int) override
    {
        want_ = true;
    }
    void save_soon() override
    {
        want_ = true;
    }
    void load_bans() override
    {} /* loaded with the world in open() */
    void save_bans() override
    {
        want_ = true;
    }

    /* snapshots taken, records changed in them, and the writer's numbers */
    long snapshots() const
    {
        return snapshots_;
    }
    long changes() const
    {
        return changes_;
    }
    void stats(char *buf, size_t size) const;

  private:
    /* diff every table and hand the changes to the writer */
    void snapshot();

    SqliteState *s_;
    int interval_ = 0;  /* ticks between snapshots */
    int since_ = 0;     /* ticks since the last one */
    bool want_ = false; /* a login/logout/transfer/ban/edit: soon (within a second) */
    long snapshots_ = 0, changes_ = 0;
};

/* the storage the server uses */
Storage &storage();

/* checks server.conf's `storage` (only "sqlite" is left; "dat" explains
   import-dat); false (logged) otherwise */
bool storage_select(void);

/* tests: use <s> instead (nullptr: back to the selected one) */
void storage_override(Storage *s);

#endif
