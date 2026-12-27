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
#include "app/app.h"
#include "app/races.h"

const char *const race_name[RACES + 1] = {
        "", "Templar", "Mercenary", "Harakim", "Seyan'Du", "Arch-Templar", "Arch-Harakim", "Warrior", "Sorcerer"};

/* by race: the server's templates and what they look like, male and female */
static const struct {
    int male, female;
    Picture male_look, female_look;
} races[RACES + 1] = {
        {},
        {3, 77, Picture::templar_m, Picture::templar_f},
        {2, 76, Picture::mercenary_m, Picture::mercenary_f},
        {4, 78, Picture::harakim_m, Picture::harakim_f},
        {13, 79, Picture::seyan_du_m, Picture::seyan_du_f},
        {544, 549, Picture::arch_templar_m, Picture::arch_templar_f},
        {545, 550, Picture::arch_harakim_m, Picture::arch_harakim_f},
        {547, 552, Picture::warrior_m, Picture::warrior_f},
        {546, 551, Picture::sorcerer_m, Picture::sorcerer_f},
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
    const int look = picture(sex == 2 ? races[race].female_look : races[race].male_look);

    return look ? look + 48 : 0; /* the eight standing pictures are 8 apart; the seventh faces the viewer */
}
