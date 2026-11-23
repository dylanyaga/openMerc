/*
 * The server console (merc-server serve): commands typed into the terminal
 * the server runs in, read between ticks. Type "help" for the list.
 */
#ifndef OPENMERC_CONSOLE_H
#define OPENMERC_CONSOLE_H

/* include <string> and <vector> before server.h (gendefs.h defines min/max macros) */
#include <string>
#include <vector>

void console_start(int port);   /* before the game loop */
void console_poll(void);    /* once per game loop pass: runs any complete lines typed */
void console_finish(void);  /* after the shutdown: last output to clients, close the socket */

/* tests: run one line in a capture session, return its output */
std::string console_test_command(const char *line);

/* the command names (Tab completion in merc-server attach) */
std::vector<std::string> console_command_names(void);
bool console_colour_wanted(void);

/* cli: run a client (attach.cpp) */
int cmd_attach(void);
int cmd_status(void);
int cmd_stop(const char *args);
/* one command on the running server's console (@once), its output
   printed; false if the console socket does not answer */
bool console_once(const std::string &command);

/* svr_god.cpp: the ban list, for the console */
int ban_character(const char *creator, int co, std::string &msg);
int ban_address(const char *creator, unsigned int addr, std::string &msg);
bool ban_remove(int nr);
std::vector<std::string> ban_list(void);

#endif
