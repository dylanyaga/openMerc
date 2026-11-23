/*
 * The merc-server commands (cli.cpp parses the command line and calls these).
 * All of them run in the data directory (the one holding .dat/).
 */
#ifndef OPENMERC_CLI_H
#define OPENMERC_CLI_H

#include <string>
#include <vector>

/* needs <string>, included before server.h (gendefs.h defines min/max macros) */

struct ServeOptions
{
	int port = 5555;
	bool allow_dirty = false;       /* start even if not shut down cleanly */
	bool restore_if_dirty = false;  /* if not shut down cleanly: restore the newest checkpoint, then start */
	const char *log_file = nullptr; /* nullptr: server.log (always also shown on the terminal) */
};

enum class MaintJob { populate, remove, wipe, lights, skills, load_chars, save_chars };

/* server.cpp */
int cmd_serve(const ServeOptions &opt);
int cmd_maintenance(MaintJob job, const char *log_file);

/* sim.cpp */
int cmd_simulate(long ticks, unsigned int seed, const char *script, const char *capture,
                 const char *world_out, const char *log_file);

/* admin.cpp: work on the files directly, also while the server runs */
int cmd_reset_password(const char *name);
int cmd_respawn(const char *what);
int cmd_init(const char *dest, const char *from);

/* merc-server migrate: create world.db or run its missing migrations (admin.cpp) */
int cmd_migrate(void);

/* merc-server api <path>: the web API's answer on this world (admin.cpp) */
int cmd_api(const char *path);

/* merc-server admin-user list|add|passwd|role|remove (admin.cpp) */
int cmd_admin_user(const std::vector<std::string> &args);

/* merc-server import-dat (import true) / export-dat: the players between
   .dat and world.db (admin.cpp) */
int cmd_players_dat(bool import);

/* admin.cpp: the same jobs on the arrays as mapped (used by the console) */
int admin_reset_password(const char *name, std::string &msg);
int admin_respawn(const char *what, bool server_running, std::string &msg);

/* cli.cpp: the command line (main.cpp) */
int cli_main(int argc, char *argv[]);

/* cli.cpp: the pid of a running merc-server for this data directory, or 0 */
int running_server_pid(void);

#endif
