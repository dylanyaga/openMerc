/*
 * Server settings from server.conf in the server's directory (next to world.db).
 *
 * Format: one "key = value" per line; '#' starts a comment; blank lines are
 * ignored. A missing file is fine: every setting has a default. See
 * server.conf.example for the known keys.
 */
#ifndef OPENMERC_CONFIG_H
#define OPENMERC_CONFIG_H

/* read the settings (call once at start-up); 0 = ok or no file, -1 = error */
int config_load(const char *file);

/* the same without the "Read N settings" line (CLI client commands); errors still show */
int config_load_quiet(void);

/* the value of key, or def if it isn't set */
const char *config_get(const char *key, const char *def);

#endif
