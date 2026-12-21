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
#include <string>
#include "Common/toml.h"
#include "app/settings.h"

namespace {

void set_defaults(Settings &s)
{
    memset(s.history, 0, sizeof(s.history));
    memset(s.hist_len, 0, sizeof(s.hist_len));
    memset(s.words, 0, sizeof(s.words));
    s.domusic = 0;
    s.dosound = 1;
    s.do_alpha = 2;
    s.do_shadow = 1;
    memset(&s.pdata, 0, sizeof(s.pdata));
    s.pdata.show_names = 1;
    for (int n = 0; n < 12; n++) {
        s.pdata.xbutton[n].skill_nr = -1;
        strcpy(s.pdata.xbutton[n].name, "-");
    }
    memset(&s.okey, 0, sizeof(s.okey));
    strcpy(s.okey.name, "New Account");
}

/* the numbers and texts of a settings file, each only when the file has it */
struct Reader {
    TomlTable t;

    int64_t number(const char *key, int64_t keep) const
    {
        const TomlValue *v = toml_find(t, key);

        return v && v->type == TomlValue::Type::integer ? v->integer : keep;
    }
    void text(const char *key, char *out, size_t size) const
    {
        const TomlValue *v = toml_find(t, key);

        if (v && v->type == TomlValue::Type::string) {
            snprintf(out, size, "%s", v->string.c_str());
        }
    }
};

void put_text(FILE *f, const char *key, const char *text, size_t size)
{
    std::string quoted = toml_quote((const unsigned char *)text, strnlen(text, size));

    fprintf(f, "%s = %s\n", key, quoted.c_str());
}

/* the Borland client's merc.dat: its fields one after the other, the records packed */
bool load_legacy(Settings &s)
{
    int handle = open("merc.dat", O_RDONLY | O_BINARY);
    bool ok = handle != -1;

    if (!ok) {
        return false;
    }
    ok = read(handle, s.history, sizeof(s.history)) == sizeof(s.history) &&
         read(handle, s.hist_len, sizeof(s.hist_len)) == sizeof(s.hist_len) &&
         read(handle, s.words, sizeof(s.words)) == sizeof(s.words) &&
         read(handle, &s.domusic, sizeof(s.domusic)) == sizeof(s.domusic) &&
         read(handle, &s.dosound, sizeof(s.dosound)) == sizeof(s.dosound) &&
         read(handle, &s.pdata, sizeof(s.pdata)) == sizeof(s.pdata) &&
         read(handle, &s.okey, sizeof(s.okey)) == sizeof(s.okey);
    if (ok) {
        if (read(handle, &s.do_alpha, sizeof(s.do_alpha)) != sizeof(s.do_alpha)) {
            s.do_alpha = 2;
        }
        if (read(handle, &s.do_shadow, sizeof(s.do_shadow)) != sizeof(s.do_shadow)) {
            s.do_shadow = 1;
        }
    }
    close(handle);
    return ok;
}

} // namespace

void Settings::load(void)
{
    set_defaults(*this);

    FILE *f = fopen("merc.toml", "rb");

    if (!f) { /* a client from before the text file: read its merc.dat once and write the new file */
        if (load_legacy(*this)) {
            save();
        } else {
            set_defaults(*this);
        }
        return;
    }
    std::string text;
    char buf[4096];
    size_t n;

    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        text.append(buf, n);
    }
    fclose(f);

    Reader r;
    std::string err;

    if (!toml_parse(text, r.t, err)) {
        return; /* a damaged file: the defaults */
    }
    domusic = (decltype(domusic))r.number("music", domusic);
    dosound = (decltype(dosound))r.number("sound", dosound);
    do_alpha = (decltype(do_alpha))r.number("alpha", do_alpha);
    do_shadow = (decltype(do_shadow))r.number("shadow", do_shadow);
    pdata.hide = (decltype(pdata.hide))r.number("hide", pdata.hide);
    pdata.show_names = (decltype(pdata.show_names))r.number("show_names", pdata.show_names);
    pdata.show_proz = (decltype(pdata.show_proz))r.number("show_percent", pdata.show_proz);
    pdata.changed = (decltype(pdata.changed))r.number("changed", pdata.changed);
    pdata.hide = pdata.hide != 0; /* an old merc.dat read at the wrong offset left numbers like 1 << 24 in these */
    pdata.show_names = pdata.show_names != 0;
    pdata.show_proz = pdata.show_proz != 0;
    r.text("name", pdata.cname, sizeof(pdata.cname));
    r.text("reference", pdata.ref, sizeof(pdata.ref));
    r.text("description", pdata.desc, sizeof(pdata.desc));
    okey.usnr = (decltype(okey.usnr))r.number("key_usnr", okey.usnr);
    okey.pass1 = (decltype(okey.pass1))r.number("key_pass1", okey.pass1);
    okey.pass2 = (decltype(okey.pass2))r.number("key_pass2", okey.pass2);
    okey.race = (decltype(okey.race))r.number("key_race", okey.race);
    r.text("key_name", okey.name, sizeof(okey.name));

    if (const TomlValue *v = toml_find(r.t, "buttons")) {
        for (size_t k = 0; k < v->array.size() && k < 12; k++) {
            const TomlValue &row = v->array[k];

            if (row.array.size() == 2 && row.array[0].type == TomlValue::Type::string &&
                row.array[1].type == TomlValue::Type::integer) {
                snprintf(pdata.xbutton[k].name, sizeof(pdata.xbutton[k].name), "%s", row.array[0].string.c_str());
                pdata.xbutton[k].skill_nr = (int)row.array[1].integer;
            }
        }
    }
    if (const TomlValue *v = toml_find(r.t, "history")) {
        for (size_t k = 0; k < v->array.size() && k < 20; k++) {
            if (v->array[k].type == TomlValue::Type::string) {
                snprintf(history[k], sizeof(history[k]), "%s", v->array[k].string.c_str());
                hist_len[k] = (int)strlen(history[k]);
            }
        }
    }
    if (const TomlValue *v = toml_find(r.t, "words")) {
        for (size_t k = 0; k < v->array.size() && k < MWORD; k++) {
            if (v->array[k].type == TomlValue::Type::string) {
                snprintf(words[k], sizeof(words[k]), "%s", v->array[k].string.c_str());
            }
        }
    }
}

void Settings::save(void)
{
    FILE *f = fopen("merc.toml.new", "wb");

    if (!f) {
        return;
    }
    fprintf(f, "# openMerc client settings\nmusic = %d\nsound = %d\nalpha = %d\nshadow = %d\n", domusic, dosound,
            do_alpha, do_shadow);
    fprintf(f, "hide = %d\nshow_names = %d\nshow_percent = %d\nchanged = %d\n", pdata.hide, pdata.show_names,
            pdata.show_proz, (int)pdata.changed);
    put_text(f, "name", pdata.cname, sizeof(pdata.cname));
    put_text(f, "reference", pdata.ref, sizeof(pdata.ref));
    put_text(f, "description", pdata.desc, sizeof(pdata.desc));
    fprintf(f, "key_usnr = %u\nkey_pass1 = %u\nkey_pass2 = %u\nkey_race = %d\n", okey.usnr, okey.pass1, okey.pass2,
            okey.race);
    put_text(f, "key_name", okey.name, sizeof(okey.name));
    fprintf(f, "buttons = [\n");
    for (int k = 0; k < 12; k++) {
        std::string q = toml_quote((const unsigned char *)pdata.xbutton[k].name,
                                   strnlen(pdata.xbutton[k].name, sizeof(pdata.xbutton[k].name)));

        fprintf(f, "  [%s, %d],\n", q.c_str(), pdata.xbutton[k].skill_nr);
    }
    fprintf(f, "]\nhistory = [\n");
    for (int k = 0; k < 20; k++) {
        size_t typed = hist_len[k] > 0 && hist_len[k] < (int)sizeof(history[k]) ? (size_t)hist_len[k] : 0;
        std::string q = toml_quote((const unsigned char *)history[k], strnlen(history[k], typed));

        fprintf(f, "  %s,\n", q.c_str());
    }
    fprintf(f, "]\nwords = [\n");
    for (int k = 0; k < MWORD; k++) {
        if (words[k][0]) {
            std::string q = toml_quote((const unsigned char *)words[k], strnlen(words[k], sizeof(words[k])));

            fprintf(f, "  %s,\n", q.c_str());
        }
    }
    fprintf(f, "]\n");
    bool ok = !ferror(f);

    if (fclose(f) != 0) {
        ok = false;
    }
    if (!ok) { /* a full disk never loses the old file */
        remove("merc.toml.new");
        return;
    }
#ifdef _WIN32
    remove("merc.toml"); /* MSVCRT rename() does not replace a file */
#endif
    rename("merc.toml.new", "merc.toml");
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
