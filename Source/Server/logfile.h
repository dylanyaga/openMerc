/*
 * The server log (server.cpp): xlog/chlog/plog write stamped lines to it.
 * While serving, the log is a file (server.log or --log-file) that rotates
 * by size: past log_max_mb (server.conf, default 50, 0 = never) it is
 * renamed to <log>.1, older ones shift up to <log>.<log_keep> (default 5).
 * SIGHUP reopens the file (for an external logrotate).
 */
#ifndef OPENMERC_LOGFILE_H
#define OPENMERC_LOGFILE_H

#include <functional>
#include <string>
#include <vector>

void log_configure(void);           /* serve: read log_max_mb / log_keep (after config_load) */

/* open the log: tee = write <file> (default server.log) and show it on the
   terminal (serve); else <file> if given, or the terminal */
int log_open(const char *file, bool tee);

/* would this server message count as a warning on the console? */
bool log_is_warning(const char *text);
/* which log lines are also shown on the terminal */
enum class LogEcho { none, warnings, all };
void log_set_echo(LogEcho mode);
bool log_warnings_wanted(void);     /* server.conf console_warnings (default on) */
LogEcho log_get_echo(void);

/* gets every log line (stamped) while set, with the log lock held, maybe
   from another thread; then the log no longer prints to stdout itself */
typedef void (*LogListener)(const char *line, bool warn, LogEcho mode);
void log_set_listener(LogListener listener);
const char *log_file_name(void);    /* the log file being written */
void log_reopen_request(void);      /* async-signal-safe: reopen at the next line */

/* print a line on the terminal without mixing it into a log line being
   shown at the same time (the checkpoint thread logs too) */
void log_terminal_line(const char *text);

/* run <f> holding the log lock (the console's line editor and its output) */
void log_locked(const std::function<void()> &f);

/* the last <n> lines of the current log file */
std::vector<std::string> log_tail(int n);

#endif
