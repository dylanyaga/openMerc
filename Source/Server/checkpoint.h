/*
 * World checkpoints: consistent copies of the seven data files.
 *
 * The live .dat files are shared mmaps that the game changes in place, so
 * after a crash they can hold a half-done tick, and after a power cut the
 * files can even be from different moments. A checkpoint copies all seven
 * mappings between two ticks (one consistent instant), then a background
 * thread writes the copy to a temporary directory, fsyncs it and renames
 * it into place: a checkpoint is either complete or absent.
 *
 * With storage = sqlite a checkpoint is instead an online backup of
 * world.db (SQLite's backup API, on the background thread, no pause in the
 * game loop): the database's last committed snapshot. restore without a
 * name takes the newest checkpoint of the configured storage's kind.
 *
 * Settings (server.conf): checkpoint_minutes (default 15, 0 = off),
 * checkpoint_keep (default 4), checkpoint_dir (default .checkpoint).
 * `merc-server restore` copies one back (see cmd_restore).
 */
#ifndef OPENMERC_CHECKPOINT_H
#define OPENMERC_CHECKPOINT_H

/* serve: read the settings and take the first checkpoint (first=false: the
   world was just restored from the newest one, so don't add a copy of it) */
void checkpoint_start(bool first = true);
void checkpoint_configure(void); /* (re)read the settings (config reload) */
void checkpoint_poll(void);     /* once per game loop pass: take one when due */
bool checkpoint_now(void);      /* take one now (console save); false if one is still being written */
void checkpoint_finish(void);   /* wait for a checkpoint being written (shutdown) */

/* the newest complete checkpoint's name and age in seconds; false if none */
bool checkpoint_newest(char *name, int namesize, long *age);

/* merc-server restore [list|<name>] (server stopped); the directory the
   replaced files went to is put in moved (if given) */
int cmd_restore(const char *which, char *moved = nullptr, int movedsize = 0);

#endif
