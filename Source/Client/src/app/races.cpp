/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "core/compat.h"
#include "app/races.h"

const char *const race_name[RACES + 1] = {
        "", "Templar", "Mercenary", "Harakim", "Seyan'Du", "Arch-Templar", "Arch-Harakim", "Warrior", "Sorcerer"};

/* by race: the server's templates and the first picture of the character's set, male and female */
static const struct {
    int male, female;
    int male_sprite, female_sprite;
} races[RACES + 1] = {
        {0, 0, 0, 0},
        {3, 77, 2000, 8144},
        {2, 76, 5072, 7120},
        {4, 78, 4048, 6096},
        {13, 79, 3024, 11216},
        {544, 549, 23504, 24528},
        {545, 550, 29648, 30672},
        {547, 552, 25552, 26576},
        {546, 551, 28624, 27600},
};

void race_of_template(int nr, int *race, int *sex)
{
    static constexpr int god_male = 543, god_female = 548; /* not one of the choices */

    *race = 0;
    *sex = nr == god_female ? 2 : 1;
    for (int r = 1; r <= RACES && nr != god_male; r++) {
        if (nr == races[r].male || nr == races[r].female) {
            *race = r;
            *sex = nr == races[r].male ? 1 : 2;
        }
    }
}

int race_template(int race, int sex)
{
    const auto &r = races[race >= 1 && race <= 4 ? race : 4];

    return sex == 1 ? r.male : r.female;
}

bool race_choosable(int race, bool new_character)
{
    return new_character && race >= 1 && race <= 3;
}

int race_sprite(int race, int sex)
{
    if (race < 1 || race > RACES) {
        return 0;
    }
    /* the eight standing pictures are 8 apart; the seventh faces the viewer */
    return (sex == 2 ? races[race].female_sprite : races[race].male_sprite) + 48;
}
