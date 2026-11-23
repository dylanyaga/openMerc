/*
 * The merc-server commands (cli.cpp parses the command line and calls these).
 * All of them run in the data directory (the one holding world.db).
 */
#ifndef OPENMERC_CLI_H
#define OPENMERC_CLI_H

#include <string>
#include <vector>

/* needs <string>, included before server.h (gendefs.h defines min/max macros) */

struct ServeOptions {
    int port = 5555;
    /* --allow-dirty, --restore-if-dirty: accepted for old scripts and
	   service files, no effect since the world is in the database */
    bool allow_dirty = false;
    bool restore_if_dirty = false;
    const char *log_file = nullptr; /* nullptr: server.log (always also shown on the terminal) */
};

enum class MaintJob {
    populate,
    remove,
    wipe,
    lights,
    skills
};

/* serve.cpp */
int cmd_serve(const ServeOptions &opt);
int cmd_maintenance(MaintJob job, const char *log_file);

/* sim.cpp */
int cmd_simulate(long ticks, unsigned int seed, const char *script, const char *capture, const char *world_out,
                 const char *log_file);

/* admin_commands.cpp: work on the files directly, also while the server runs */
int cmd_reset_password(const char *name);
int cmd_respawn(const char *what);
int cmd_init(const char *dest, const char *from);

/* merc-server migrate: create world.db or run its missing migrations (admin_commands.cpp) */
int cmd_migrate(void);

/* merc-server api <path>: the web API's answer on this world (admin_commands.cpp) */
int cmd_api(const char *path);

/* merc-server admin-user list|add|passwd|role|remove (admin_commands.cpp) */
int cmd_admin_user(const std::vector<std::string> &args);

/* merc-server import-dat [dir]: an old world's .dat files into world.db
   (admin_commands.cpp) */
int cmd_import_dat(const char *dir);

/* admin_commands.cpp: the same jobs on the arrays as mapped (used by the console) */
int admin_reset_password(const char *name, std::string &msg);
int admin_respawn(const char *what, bool server_running, std::string &msg);

/* cli.cpp: the command line (main.cpp) */
int cli_main(int argc, char *argv[]);

/* cli.cpp: the pid of a running merc-server for this data directory, or 0 */
int running_server_pid(void);

#endif
