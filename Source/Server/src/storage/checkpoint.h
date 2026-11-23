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
 */
#ifndef OPENMERC_CHECKPOINT_H
#define OPENMERC_CHECKPOINT_H

/* serve: read the settings and take the first checkpoint */
void checkpoint_start(bool first = true);
void checkpoint_configure(void); /* (re)read the settings (config reload) */
void checkpoint_poll(void);      /* once per game loop pass: take one when due */
bool checkpoint_now(void);       /* take one now (console save); false if one is still being written */
void checkpoint_finish(void);    /* wait for a checkpoint being written (shutdown) */

/* the newest complete checkpoint's name and age in seconds; false if none */
bool checkpoint_newest(char *name, int namesize, long *age);

/* merc-server restore [list|<name>] (server stopped); the directory the
   replaced files went to is put in moved (if given) */
int cmd_restore(const char *which, char *moved = nullptr, int movedsize = 0);

#endif
