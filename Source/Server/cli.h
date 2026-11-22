/*
 * The merc-server commands (cli.cpp parses the command line and calls these).
 * All of them run in the data directory (the one holding .dat/).
 */
#ifndef OPENMERC_CLI_H
#define OPENMERC_CLI_H

struct ServeOptions
{
	bool daemon = true;             /* fork into the background */
	int port = 5555;
	bool allow_dirty = false;       /* start even if not shut down cleanly */
	const char *log_file = nullptr; /* nullptr: server.log (daemon) or stdout */
};

enum class MaintJob { populate, remove, wipe, lights, skills, load_chars, save_chars };

/* server.cpp */
int cmd_serve(const ServeOptions &opt);
int cmd_maintenance(MaintJob job, const char *log_file);

/* sim.cpp */
int cmd_simulate(long ticks, unsigned int seed, const char *script, const char *capture,
                 const char *log_file);

/* admin.cpp: work on the files directly, also while the server runs */
int cmd_reset_password(const char *name);
int cmd_respawn(const char *what);

/* cli.cpp: the pid of a running merc-server for this data directory, or 0 */
int running_server_pid(void);

#endif
