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
 * The setup screen's races (1..8, 0 = none) and genders (1 = male, 2 =
 * female): the server's character templates they stand for, which of them a new
 * character may be, and their pictures.
 */
#ifndef OPENMERC_CLIENT_RACES_H
#define OPENMERC_CLIENT_RACES_H

inline constexpr int RACES = 8;
extern const char *const race_name[RACES + 1];

/* the race and gender of a server template (what the server sends at every login); 0 and male for one not listed */
void race_of_template(int nr, int *race, int *sex);
/* the template a new character of race 1..4 asks for; the server takes Templar, Mercenary and Harakim, and makes
   anything else a Mercenary */
int race_template(int race, int sex);
/* whether the race may be chosen: only for a new character, and only those three (the others are earned) */
bool race_choosable(int race, bool new_character);
/* the picture of one standing, facing the player; 0 = none */
int race_sprite(int race, int sex);

#endif
