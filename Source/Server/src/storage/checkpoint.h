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
 * World checkpoints: copies of world.db to go back to.
 *
 * world.db itself is always one consistent moment (every snapshot is one
 * transaction), so a crash needs no checkpoint; they are for going back
 * further (a bad edit, a broken world). A checkpoint is an online backup
 * of world.db (SQLite's backup API, on a background thread, no pause in
 * the game loop): the database's last committed snapshot, written to a
 * temporary directory, fsynced and renamed into place, so it is either
 * complete or absent. restore without a name takes the newest.
 *
 * Settings (server.conf): checkpoint_minutes (default 15, 0 = off),
 * checkpoint_keep (default 4), checkpoint_dir (default .checkpoint).
 * `merc-server restore` copies one back (see cmd_restore).
 *
 * One Checkpointer belongs to the application (app().checkpoints).
 */
#ifndef OPENMERC_CHECKPOINT_H
#define OPENMERC_CHECKPOINT_H

#include <atomic>
#include <chrono>
#include <ctime>
#include <string>
#include <thread>

class Checkpointer {
  public:
    /* waits for a checkpoint still being written (exit) */
    ~Checkpointer()
    {
        finish();
    }

    /* serve: read the settings and take the first checkpoint */
    void start(bool first = true);
    void configure(void); /* (re)read the settings (config reload) */
    void poll(void);      /* once per game loop pass: take one when due */
    bool now(void);       /* take one now (console save); false if one is still being written */
    void finish(void);    /* wait for a checkpoint being written (shutdown) */

    /* the newest complete checkpoint in server.conf's checkpoint_dir: its
       name and age in seconds; false if none */
    bool newest(char *name, int namesize, long *age) const;

  private:
    bool take(void);
    void write(std::string db, std::string name, int ticker, std::chrono::steady_clock::time_point began);

    std::string dir = ".checkpoint"; /* the writer reads dir and keep: configure() waits for it */
    int minutes = 15;
    int keep = 4;
    time_t next_due = 0;

    std::thread writer;
    std::atomic<bool> writing{false};
};

/* merc-server restore [list|<name>] (server stopped); the directory the
   replaced files went to is put in moved (if given) */
int cmd_restore(const char *which, char *moved = nullptr, int movedsize = 0);

#endif
