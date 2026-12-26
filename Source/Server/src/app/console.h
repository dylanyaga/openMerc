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
 * The server console (merc-server serve): commands typed into the terminal
 * the server runs in, or typed in `merc-server attach` sessions on the
 * console socket, read between ticks. Type "help" for the list.
 *
 * One Console belongs to the application (app().console).
 */
#ifndef OPENMERC_CONSOLE_H
#define OPENMERC_CONSOLE_H

#include <ctime>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "app/log.h"

class Character; /* core/entity.h */

class LineEditor;

class Console {
  public:
    Console();
    ~Console();

    void start(int port); /* before the game loop */
    void poll(void);      /* once per game loop pass: runs any complete lines typed */
    void finish(void);    /* after the shutdown: last output to clients, close the socket */

    /* tests: run one line in a capture session, return its output */
    std::string test_command(const char *line);

    /* the command names (Tab completion in merc-server attach) */
    static std::vector<std::string> command_names(void);
    static bool colour_wanted(void);

    /* an attached client that takes no output for this many seconds is dropped */
    int reader_patience = 60;

  private:
    /* who is typing: the terminal the server runs in, or a client that
       attached through the console socket (merc-server attach / status / stop) */
    struct Session {
        int fd = -1;            /* socket; -1 = the terminal (stdin/stdout) */
        bool input = true;      /* still reading (terminal: stdin usable) */
        bool once = false;      /* "@once <command>": run it, reply, close (status, stop) */
        bool closing = false;   /* close once the output is sent */
        bool following = false; /* log follow: every log line until Enter */
        std::string in, outbuf; /* typed, not yet a line / to send */
        time_t warn_minute = 0; /* warnings shown this minute (at most WARNINGS_PER_MINUTE) */
        int warn_shown = 0;
        time_t stuck_since = 0; /* it takes no output since then; 0 = it does */
    };
    /* prefix: may be shortened (only commands that change nothing) */
    struct Command {
        const char *name;
        void (Console::*run)(const char *args);
        bool prefix;
        /* its lines in the help: how it is typed, what it does (none: another name of a command) */
        std::vector<std::pair<const char *, const char *>> help;
    };
    static const Command commands[];

    void terminal_write_locked(const std::string &text);
    void announce_shutdown(long left);
    void shutdown_countdown(void);
    void out(const char *format, ...) __attribute__((format(printf, 2, 3)));
    void out_text(const std::string &text);
    void answer(int status, const std::string &msg);
    static void log_listener(const char *line, bool warn, LogEcho mode); /* the Log's listener */
    void log_line(const char *line, bool warn, LogEcho mode);
    Character find_player(const char *name);
    Character find_char(const char *what);
    std::vector<std::string> complete_line(const std::string &line);
    void run_line(std::string line);
    void open_socket(void);
    void flush_session(Session &s);
    void run_lines(Session &s);

    void cmd_help(const char *);
    void cmd_who(const char *);
    void cmd_stats(const char *);
    void cmd_say(const char *text);
    void cmd_kick(const char *name);
    void cmd_players(const char *text);
    void cmd_player(const char *who);
    void cmd_player_set(const char *what);
    void cmd_load_content_live(const char *dir);
    void cmd_reset_password_live(const char *name);
    void cmd_respawn_live(const char *what);
    void cmd_log(const char *args);
    void cmd_info(const char *what);
    void cmd_find(const char *text);
    void cmd_ban(const char *what);
    void cmd_unban(const char *what);
    void cmd_bans(const char *);
    void cmd_config(const char *args);
    void cmd_save(const char *);
    void cmd_shutdown(const char *args);
    void cmd_detach(const char *);

    time_t started = 0;
    std::list<Session> sessions; /* the terminal first */
    std::mutex sessions_mutex;   /* the log listener runs on other threads too */
    Session *current = nullptr;  /* the session whose command is running */
    bool failed = false;         /* ... and whether it could not be done */
    int listen_fd = -1;

    std::unique_ptr<LineEditor> editor; /* the terminal's input line, if it is a tty */
    bool colour = false;                /* warnings in colour on the terminal */

    /* a shutdown with a countdown (shutdown <minutes> [reason]) */
    time_t shutdown_at = 0; /* 0 = none planned */
    std::string shutdown_reason;
    long shutdown_next = 0; /* next warning at this many seconds left */
};

/* cli: run a client (attach.cpp) */
int cmd_attach(void);
int cmd_status(void);
int cmd_stop(const char *args);
/* The last byte of the reply to an @once command: whether it was done. */
inline constexpr char ONCE_DONE = 0x06, ONCE_FAILED = 0x15; /* ASCII's ACK and NAK */

/* one command on the running server's console (@once), its output printed. The exit status: 0 done, 1 not; -1 when the
   console socket does not answer */
int console_once(const std::string &command);

#endif
