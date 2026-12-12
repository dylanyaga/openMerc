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
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include "app/settings.h"

void Settings::load(void)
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

void Settings::save(void)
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

Settings::Moa Settings::load_account(const char *name)
{
    int handle, n, flag = 0;
    struct key k;

    handle = open(name, O_RDONLY | O_BINARY);
    if (handle == -1) {
        return Moa::cant_open;
    }

    if (lseek(handle, 0, SEEK_END) > (long)(sizeof(struct pdata) + sizeof(struct key))) {
        flag = 1;
    }
    lseek(handle, 0, SEEK_SET);

    if (!read_all(handle, &k, sizeof(k))) {
        close(handle);
        return Moa::too_short;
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
    return Moa::ok;
}

Settings::Moa Settings::save_account(const char *name)
{
    int handle, ok;

    handle = open(name, O_WRONLY | O_BINARY | O_CREAT | O_TRUNC, 0600);
    if (handle == -1) {
        return Moa::cant_open;
    }

    ok = write_all(handle, &okey, sizeof(struct key)) && write_all(handle, &pdata, sizeof(struct pdata));
    if (close(handle) != 0 || !ok) {
        return Moa::cant_write;
    }
    return Moa::ok;
}
