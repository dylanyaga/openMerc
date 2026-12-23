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
 * The server log: xlog/chlog/plog (server.h) write stamped lines to it.
 * While serving, the log is a file (server.log or --log-file) that rotates
 * by size: past log_max_mb (server.conf, default 50, 0 = never) it is
 * renamed to <log>.1, older ones shift up to <log>.<log_keep> (default 5).
 * SIGHUP reopens the file (for an external logrotate). Before a log is
 * opened (CLI commands), lines go to stderr unstamped.
 *
 * The lines may come from any thread (the checkpoint writer logs too): one
 * lock guards the file, the terminal and the listener.
 *
 * One Log belongs to the application (app().log).
 */
#ifndef OPENMERC_LOG_H
#define OPENMERC_LOG_H

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
#include <signal.h>
#include <stdio.h>

/* which log lines are also shown on the terminal */
enum class LogEcho {
    none,
    warnings,
    all
};

/* gets every log line (stamped) while set, with the log lock held, maybe
   from another thread; then the log no longer prints to stdout itself */
typedef void (*LogListener)(const char *line, bool warn, LogEcho mode);

class Log {
  public:
    /* serve: read log_max_mb / log_keep / console_warnings / log_time_format
       (after app().config.load) */
    void configure(void);

    /* open the log: tee = write <file> (default server.log) and show it on
       the terminal (serve); else <file> if given, or the terminal */
    int open(const char *file, bool tee);
    /* serve's end: close the file (never stdout/stderr); lines after it go
       to stderr unstamped; safe to call twice */
    void close(void);

    /* one finished line: stamp it, write it to the log (and the terminal).
       warn: the caller judged it a warning (shown even while the console runs) */
    void line(const char *text, bool warn);

    /* would this server message count as a warning on the console? */
    static bool is_warning(const char *text);

    void set_echo(LogEcho mode);
    LogEcho echo(void) const;
    /* the terminal is the console now: it shows warnings, or nothing (server.conf console_warnings) */
    void echo_for_console(void);

    void set_listener(LogListener listener);
    const char *file_name(void) const; /* the log file being written */
    /* async-signal-safe: reopen at the next line */
    void request_reopen(void)
    {
        reopen = 1;
    }

    /* print a line on the terminal without mixing it into a log line being
       shown at the same time */
    void terminal_line(const char *text);
    /* run <f> holding the log lock (the console's line editor and its output) */
    void locked(const std::function<void()> &f);
    /* the last <n> lines of the current log file */
    std::vector<std::string> tail(int n);

  private:
    void rotate_locked(void);

    FILE *fp = nullptr;
    const char *path = "server.log";                /* reopened on SIGHUP */
    std::atomic<int> echo_mode{(int)LogEcho::none}; /* serve: which lines the terminal shows */
    std::mutex mutex;
    volatile sig_atomic_t reopen = 0; /* set by SIGHUP */
    long max_bytes = 0;               /* rotate past this size; 0 = never */
    int keep = 5;
    bool warnings = true;
    bool iso = false;               /* log_time_format = iso */
    LogListener listener = nullptr; /* the console, while serving */
};

#endif
