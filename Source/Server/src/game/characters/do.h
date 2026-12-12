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
 * Things players do by command (do.cpp): the Character methods say, shout,
 * speak, toggle_afk, ... are declared in core/entity/character.h; this is
 * the one free function.
 */
#ifndef OPENMERC_DO_H
#define OPENMERC_DO_H

/* a character number from a command argument: digits are the number, else
   the character so named (Character::find), none 0 */
int dbatoi(const char *text);

#endif
