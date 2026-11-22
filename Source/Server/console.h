/*
 * The server console (merc-server serve): commands typed into the terminal
 * the server runs in, read between ticks. Type "help" for the list.
 */
#ifndef OPENMERC_CONSOLE_H
#define OPENMERC_CONSOLE_H

void console_start(int port);   /* before the game loop */
void console_poll(void);    /* once per game loop pass: runs any complete lines typed */

/* svr_god.cpp: the ban list, for the console */
#include <string>
#include <vector>
int ban_character(const char *creator, int co, std::string &msg);
int ban_address(const char *creator, unsigned int addr, std::string &msg);
bool ban_remove(int nr);
std::vector<std::string> ban_list(void);

#endif
