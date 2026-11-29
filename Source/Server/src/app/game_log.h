/*
 * The server log's lines (game_log.cpp): xlog() about the server, chlog()
 * about a character, plog() about a connection; they go through app().log.
 */
#ifndef OPENMERC_GAME_LOG_H
#define OPENMERC_GAME_LOG_H

void xlog(const char *format, ...) __attribute__((format(printf, 1, 2)));
void chlog(int cn, const char *format, ...) __attribute__((format(printf, 2, 3)));
void plog(int nr, const char *format, ...) __attribute__((format(printf, 2, 3)));

#endif
