/*
 * The server console (merc-server serve): commands typed into the terminal
 * the server runs in, read between ticks. Type "help" for the list.
 */
#ifndef OPENMERC_CONSOLE_H
#define OPENMERC_CONSOLE_H

void console_start(int port);   /* before the game loop */
void console_poll(void);    /* once per game loop pass: runs any complete lines typed */

#endif
