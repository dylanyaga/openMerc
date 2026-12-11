#include "core/compat.h"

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

extern char history[20][128];
extern int hist_len[20];
extern char words[2048][40];
extern char passwd[15];

extern int quit;

extern int do_alpha;
extern int do_shadow;
extern int ui_classic; /* game/layout.h */

extern int so_status;

struct key okey;
struct pdata pdata = {"", "", "", 0};

//--------------
// option flags
//--------------

extern int domusic, dosound, smode;
extern char host_addr[];
int race = 0, sex = 0;

const char *new_msg1 = {
        "Do you really want to create a new account?\n\n"
        "Your old account will no longer be accessible, unless you remembered to save it. You did save it, "
        "didn't you?\n"};

const char *new_msg2 = {"Have you read and understood the previous message?"};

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
   2 = female) of the character whose server template is okey.race (the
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
        if (okey.race == classes[n].male || okey.race == classes[n].female) {
            *race_ptr = classes[n].race;
            *sex_ptr = okey.race == classes[n].male ? 1 : 2;
            return;
        }
    }
    *race_ptr = 0; /* a new account, or a template not listed here */
    *sex_ptr = 1;
}

void load_options(void)
{
    int n, handle, flag = 0;

    handle = open("merc.dat", O_RDONLY | O_BINARY);
    if (handle != -1) {
        if (read(handle, history, sizeof(history)) != sizeof(history)) {
            flag = 1;
        }
        if (read(handle, hist_len, sizeof(hist_len)) != sizeof(hist_len)) {
            flag = 1;
        }
        if (read(handle, words, sizeof(words)) != sizeof(words)) {
            flag = 1;
        }
        if (read(handle, &domusic, sizeof(domusic)) != sizeof(domusic)) {
            flag = 1;
        }
        if (read(handle, &dosound, sizeof(dosound)) != sizeof(dosound)) {
            flag = 1;
        }
        if (read(handle, &pdata, sizeof(pdata)) != sizeof(pdata)) {
            flag = 1;
        }
        if (read(handle, &okey, sizeof(okey)) != sizeof(okey)) {
            flag = 1;
        }
        if (read(handle, &do_alpha, sizeof(do_alpha)) != sizeof(do_alpha)) {
            do_alpha = 2;
        }
        if (read(handle, &do_shadow, sizeof(do_shadow)) != sizeof(do_shadow)) {
            do_shadow = 1;
        }
        /* added 2026: older files end before it (the modern layout then) */
        if (read(handle, &ui_classic, sizeof(ui_classic)) != sizeof(ui_classic)) {
            ui_classic = 0;
        }
        close(handle);
    } else {
        flag = 1;
    }

    if (flag) {
        /* flag=1; */
        memset(history, 0, sizeof(history));
        memset(hist_len, 0, sizeof(hist_len));
        memset(words, 0, sizeof(words));
        domusic = 0;
        dosound = 1;
        do_alpha = 2;
        do_shadow = 1;
        ui_classic = 0;
        memset(&pdata, 0, sizeof(pdata));
        pdata.show_names = 1;
        for (n = 0; n < 12; n++) {
            pdata.xbutton[n].skill_nr = -1;
            strcpy(pdata.xbutton[n].name, "-");
        }
        memset(&okey, 0, sizeof(okey));
        strcpy(okey.name, "New Account");
    }
}

/* merc.dat holds the login key: write a new copy beside it and put it in place
   only when every byte was written, so a full disk never loses the old one */
void save_options(void)
{
    int handle, ok;

    handle = open("merc.dat.new", O_WRONLY | O_BINARY | O_CREAT | O_TRUNC, 0666);
    if (handle == -1) {
        return;
    }
    ok = write_all(handle, history, sizeof(history)) && write_all(handle, hist_len, sizeof(hist_len)) &&
         write_all(handle, words, sizeof(words)) && write_all(handle, &domusic, sizeof(domusic)) &&
         write_all(handle, &dosound, sizeof(dosound)) && write_all(handle, &pdata, sizeof(pdata)) &&
         write_all(handle, &okey, sizeof(okey)) && write_all(handle, &do_alpha, sizeof(do_alpha)) &&
         write_all(handle, &do_shadow, sizeof(do_shadow)) && write_all(handle, &ui_classic, sizeof(ui_classic));
    if (close(handle) != 0) {
        ok = 0;
    }
    if (!ok) {
        remove("merc.dat.new");
        return;
    }
#ifdef _WIN32
    remove("merc.dat"); /* MSVCRT rename() does not replace a file */
#endif
    rename("merc.dat.new", "merc.dat");
}

void load_char(char *name)
{
    int handle, n, flag = 0;
    char buf[256];
    struct key k;

    if (!setup_confirm("Are you sure?", load_msg)) {
        return;
    }

    handle = open(name, O_RDONLY | O_BINARY);
    if (handle == -1) {
        sprintf(buf, "Could not open file \"%s\".", name);
        setup_message("Error", buf, 1);
        return;
    }

    if (lseek(handle, 0, SEEK_END) > (long)(sizeof(struct pdata) + sizeof(struct key))) {
        flag = 1;
    }
    lseek(handle, 0, SEEK_SET);

    if (!read_all(handle, &k, sizeof(k))) {
        close(handle);
        sprintf(buf, "\"%s\" is not a character file (too short).", name);
        setup_message("Error", buf, 1);
        return;
    }
    okey = k;
    if (read(handle, &pdata, sizeof(struct pdata)) != sizeof(struct pdata) || flag) {
        pdata.hide = 0;
        pdata.show_names = 1;
        pdata.show_proz = 1;
        pdata.cname[0] = 0;
        pdata.ref[0] = 0;
        pdata.desc[0] = 0;
        pdata.changed = 0;

        for (n = 0; n < 12; n++) {
            pdata.xbutton[n].skill_nr = -1;
            strcpy(pdata.xbutton[n].name, "-");
        }
    }

    close(handle);

    pdata.changed = 1;
}

void save_char(char *name)
{
    int handle, ok;
    char buf[256];

    handle = open(name, O_WRONLY | O_BINARY | O_CREAT | O_TRUNC, 0600);
    if (handle == -1) {
        sprintf(buf, "Could not open file \"%s\".", name);
        setup_message("Error", buf, 1);
        return;
    }

    ok = write_all(handle, &okey, sizeof(struct key)) && write_all(handle, &pdata, sizeof(struct pdata));
    if (close(handle) != 0 || !ok) {
        sprintf(buf, "Could not write \"%s\" (disk full?).", name);
        setup_message("Error", buf, 1);
        return;
    }

    sprintf(buf, "Saved as \"%s\".", name);
    setup_message("Done", buf, 0);
}

void so_connect(void *unused);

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

/* sent with the login (protocol.cpp) */
int login_race = 0;

/* Start pressed on the setup screen (account fields already read into
   pdata/passwd): pick race/gender, save, and connect in the background.
   race and sex stay the screen's choice: the screen is still shown while
   connecting, and Start may be pressed again after a failed connection */
void setup_start(void)
{
    int r = race, s = sex;

    randomize();

    if (s == 0) {
        s = random(2) + 1;
    }
    if (r == 0) {
        r = random(4) + 1;
    }
    login_race = race_template(r, s);

    save_options();
    plat_thread_start(so_connect, NULL, 16384);
}

void options(void)
{
    setup_screen_run();
    save_options();
}
