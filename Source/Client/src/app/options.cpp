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

#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "platform/platform.h"
#include "app/setup_screen.h"
#include <time.h>
#pragma hdrstop
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "app/client_root.h"

static const char *load_msg = {
        "Do you really want to load an account?\n\n"
        "Your old account will no longer be accessible if you didn't save it yet. You did save it, didn't you?\n"};

/* the setup screen's Name field: a typed name equal to the account's name
   (ignoring case) was accepted by the server and is final (see
   setup_screen.cpp name_locked) */
int name_is_final(const char *typed, const char *account, unsigned int usnr)
{
    if (!usnr || !*typed) {
        return 0;
    }
    for (; *typed && *account; typed++, account++) {
        if (tolower((unsigned char)*typed) != tolower((unsigned char)*account)) {
            return 0;
        }
    }
    return *typed == *account;
}

/* the setup screen's race (1..8, 0 = none of them) and gender (1 = male,
   2 = female) of the character whose server template is client().settings.okey.race (the
   server sends it at every login). The template numbers are the server's
   (tchar.dat): 2/76 Mercenary, 3/77 Templar, 4/78 Harakim, 13/79 Seyan'Du,
   543/548 God, 544/549 Arch-Templar, 545/550 Arch-Harakim, 546/551
   Sorcerer, 547/552 Warrior (male/female). The old table mapped every
   female but the Mercenary to Mercenary and swapped Sorcerer and Warrior;
   the old dialog could not show races 5..8 at all. */
void translate_okey2race(int *race_ptr, int *sex_ptr)
{
    static const struct {
        int male, female, race;
    } classes[] = {
            {3, 77, 1},    {2, 76, 2},    {4, 78, 3},    {13, 79, 4},   {544, 549, 5},
            {545, 550, 6}, {547, 552, 7}, {546, 551, 8}, {543, 548, 0}, /* God: not one of the choices */
    };
    unsigned int n;

    for (n = 0; n < sizeof(classes) / sizeof(classes[0]); n++) {
        if (client().settings.okey.race == classes[n].male || client().settings.okey.race == classes[n].female) {
            *race_ptr = classes[n].race;
            *sex_ptr = client().settings.okey.race == classes[n].male ? 1 : 2;
            return;
        }
    }
    *race_ptr = 0; /* a new account, or a template not listed here */
    *sex_ptr = 1;
}

void load_char(char *name)
{
    char buf[256];

    if (!setup_confirm("Are you sure?", load_msg)) {
        return;
    }
    switch (client().settings.load_account(name)) {
    case Settings::Moa::cant_open:
        sprintf(buf, "Could not open file \"%s\".", name);
        setup_message("Error", buf, 1);
        break;
    case Settings::Moa::too_short:
        sprintf(buf, "\"%s\" is not a character file (too short).", name);
        setup_message("Error", buf, 1);
        break;
    default:
        break;
    }
}

void save_char(char *name)
{
    char buf[256];

    switch (client().settings.save_account(name)) {
    case Settings::Moa::cant_open:
        sprintf(buf, "Could not open file \"%s\".", name);
        setup_message("Error", buf, 1);
        break;
    case Settings::Moa::cant_write:
        sprintf(buf, "Could not write \"%s\" (disk full?).", name);
        setup_message("Error", buf, 1);
        break;
    default:
        sprintf(buf, "Saved as \"%s\".", name);
        setup_message("Done", buf, 0);
        break;
    }
}

/* the server's template for a new character of setup-screen race 1..4
   (Templar, Mercenary, Harakim, Seyan'Du) and gender 1 = male, 2 = female;
   the server only accepts Templar, Mercenary or Harakim, anything else
   becomes a Mercenary */
int race_template(int r, int s)
{
    static const int male[4] = {3, 2, 4, 13}, female[4] = {77, 76, 78, 79};

    if (r < 1 || r > 4) {
        r = 4;
    }
    return s == 1 ? male[r - 1] : female[r - 1];
}

/* can setup-screen race 1..8 be chosen: only for a new character (usnr 0),
   and only Templar, Mercenary or Harakim (the others are earned in the
   game; the server turns any other request into a Mercenary) */
int race_choosable(int r, unsigned int usnr)
{
    return !usnr && r >= 1 && r <= 3;
}

/* the standing, forward-facing sprite (south-west on the map) of setup-
   screen race 1..8 and gender (2 = female, else male); 0 for none. The
   base sprites are the player templates' (tchar.dat, see
   translate_okey2race); a character's eight standing frames follow its
   base sprite 8 apart, and +48 is the one facing the viewer. */
int race_sprite(int r, int s)
{
    static const int base[9][2] = {
            {0, 0},         {2000, 8144}, /* Templar */
            {5072, 7120},                 /* Mercenary */
            {4048, 6096},                 /* Harakim */
            {3024, 11216},                /* Seyan'Du */
            {23504, 24528},               /* Arch-Templar */
            {29648, 30672},               /* Arch-Harakim */
            {25552, 26576},               /* Warrior */
            {28624, 27600},               /* Sorcerer */
    };

    if (r < 1 || r > 8) {
        return 0;
    }
    return base[r][s == 2] + 48;
}

/* Start pressed on the setup screen (account fields already read into
   client().settings.pdata/client().login.passwd): pick race/gender, save, and connect in the background.
   login.race and login.sex stay the screen's choice: the screen is still shown while
   connecting, and Start may be pressed again after a failed connection */
void setup_start(void)
{
    int r = client().login.race, s = client().login.sex;

    srand((unsigned)time(NULL));

    if (s == 0) {
        s = borland_random(2) + 1;
    }
    if (r == 0) {
        r = borland_random(4) + 1;
    }
    client().login.race_template = race_template(r, s);

    client().settings.save();
    app().platform->thread_start(Connection::connect_thread, NULL, 16384);
}

void options(void)
{
    setup_screen_run();
    client().settings.save();
}
