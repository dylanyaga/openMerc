/*
 * The server log (server.cpp): xlog/chlog/plog write stamped lines to it.
 * While serving, the log is a file (server.log or --log-file) that rotates
 * by size: past log_max_mb (server.conf, default 50, 0 = never) it is
 * renamed to <log>.1, older ones shift up to <log>.<log_keep> (default 5).
 * SIGHUP reopens the file (for an external logrotate).
 */
#ifndef OPENMERC_LOGFILE_H
#define OPENMERC_LOGFILE_H

#include <string>
#include <vector>

void log_configure(void);           /* serve: read log_max_mb / log_keep (after config_load) */
void log_set_echo(bool on);         /* also show log lines on the terminal */
const char *log_file_name(void);    /* the log file being written */
void log_reopen_request(void);      /* async-signal-safe: reopen at the next line */

/* the last <n> lines of the current log file */
std::vector<std::string> log_tail(int n);

#endif
