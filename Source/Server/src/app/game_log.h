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
 * The server log's lines (game_log.cpp): xlog() about the server, chlog()
 * about a character, plog() about a connection; they go through app().log.
 */
#ifndef OPENMERC_GAME_LOG_H
#define OPENMERC_GAME_LOG_H

void xlog(const char *format, ...) __attribute__((format(printf, 1, 2)));
void chlog(int cn, const char *format, ...) __attribute__((format(printf, 2, 3)));
void plog(int nr, const char *format, ...) __attribute__((format(printf, 2, 3)));

#endif
