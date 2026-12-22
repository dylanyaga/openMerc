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
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "platform/keys.h"
#include "platform/platform.h"
#include "core/client.h"
#include "core/common.h" /* MNEWS, MHELP */
#include "gfx/render.h"
#include "app/app.h"
#include "app/client_root.h"
#include "app/races.h"
#include "app/setup_screen.h"

/* ---- the dialog ---- */

/* the text in lines of so many characters, broken at spaces, '\n' starts a new one; no empty lines at the end */
static std::vector<std::string> wrapped(const char *t, int columns, int most)
{
    std::vector<std::string> lines;

    while (*t && (int)lines.size() < most) {
        int n = 0, cut = -1;

        while (t[n] && t[n] != '\n' && n < columns) {
            if (t[n] == ' ') {
                cut = n;
            }
            n++;
        }
        if (t[n] && t[n] != '\n' && cut > 0) {
            n = cut; /* the last space that fits */
        }
        lines.emplace_back(t, (size_t)n);
        t += n;
        if (*t == ' ' || *t == '\n') {
            t++;
        }
    }
    while (!lines.empty() && lines.back().empty()) {
        lines.pop_back();
    }
    return lines;
}

void SetupDialog::open(const char *title_text, const char *text, bool is_question, bool is_error)
{
    static constexpr int button_w = 80, button_h = 18;

    *this = SetupDialog{};
    shown = true;
    question = is_question;
    error = is_error;
    title = title_text;
    lines = wrapped(text, COLUMNS, MOST_LINES);

    const int h = 36 + (int)lines.size() * 11 + 16 + button_h + 14;

    box = {(MODEX - WIDTH) / 2, (MODEY - h) / 2, WIDTH, h};
    yes = {question ? MODEX / 2 - button_w - 10 : (MODEX - button_w) / 2, box.y + h - button_h - 14, button_w,
           button_h};
    no = {MODEX / 2 + 10, yes.y, button_w, button_h};
}

void SetupDialog::key(int vk)
{
    if (vk == VK_ESCAPE) { /* No, or OK */
        answer = 0;
    } else if (question && (vk == VK_TAB || vk == VK_LEFT || vk == VK_RIGHT)) {
        chosen = !chosen;
    }
}

void SetupDialog::character(int c)
{
    if (c == VK_RETURN || c == ' ') {
        answer = chosen;
    } else if (question && (c == 'y' || c == 'Y')) {
        answer = 1;
    } else if (question && (c == 'n' || c == 'N')) {
        answer = 0;
    }
}

/* a button acts when it is released where it was pressed */
void SetupDialog::mouse(int x, int y, int state)
{
    const int at = on_box(yes, x, y) ? 1 : question && on_box(no, x, y) ? 0 : -1;

    if (state == MS_LB_DOWN) {
        pressed = at;
    } else if (state == MS_LB_UP) {
        if (pressed >= 0 && pressed == at) {
            answer = at;
        }
        pressed = -1;
    }
}

/* shows it and waits for the answer (or for the login to succeed) */
bool SetupScreen::ask(const char *title, const char *text_, bool question, bool error)
{
    dialog_.open(title, text_, question, error);
    pressed_ = -1;
    while (dialog_.answer < 0 && active_ && !logged_in_) {
        while (app().platform->pump_events()) {
        }
        draw_setup(*this);
        app().renderer->flip();
        app().platform->sleep(15);
    }
    dialog_.shown = false;
    return dialog_.answer == 1;
}

void SetupScreen::message(const char *title, const char *text_, bool error)
{
    if (active_) {
        ask(title, text_, false, error);
    } else {
        app().platform->message(title, text_, error);
    }
}

bool SetupScreen::confirm(const char *title, const char *text_)
{
    return active_ ? ask(title, text_, true, false) : app().platform->confirm(title, text_) != 0;
}

/* ---- the fields and the choices ---- */

bool name_is_final(const char *typed, const char *account, unsigned int usnr)
{
    if (!usnr || !*typed) {
        return false;
    }
    for (; *typed && *account; typed++, account++) {
        if (tolower((unsigned char)*typed) != tolower((unsigned char)*account)) {
            return false;
        }
    }
    return *typed == *account;
}

/* The server takes a typed name only while the character is new (CF_NEWUSER); it then stores exactly that name, only
   re-capitalised. So one equal to the account's was taken. A refused name does not match, and New Account resets the
   account: both can still be changed. */
bool SetupScreen::name_final(void) const
{
    const Settings &s = client().settings;

    return name_is_final(s.pdata.cname, s.okey.name, s.okey.usnr);
}

char *SetupScreen::buffer(SetupField f) const
{
    return f == FIELD_NAME       ? client().settings.pdata.cname
           : f == FIELD_PASSWORD ? client().login.passwd
                                 : client().settings.pdata.desc;
}

const char *SetupScreen::text(SetupField f) const
{
    return buffer(f);
}

void SetupScreen::keep_off_final_name(void)
{
    if (focus_ == FIELD_NAME && name_final()) {
        focus_ = FIELD_PASSWORD;
    }
}

bool SetupScreen::chosen(const SetupChoice &c) const
{
    switch (c.group) {
    case GROUP_RACE:
        return client().login.race == c.value;
    case GROUP_SEX:
        return client().login.sex == c.value;
    case GROUP_ALPHA:
        return client().settings.do_alpha == c.value;
    case GROUP_SOUND:
        return sound_;
    default:
        return shadows_;
    }
}

/* race and gender only for a new character: the server ignores them for one that exists */
bool SetupScreen::can_choose(const SetupChoice &c) const
{
    const bool new_character = !client().settings.okey.usnr;

    return c.group == GROUP_RACE ? race_choosable(c.value, new_character) : c.group == GROUP_SEX ? new_character : true;
}

void SetupScreen::choose(const SetupChoice &c)
{
    if (!can_choose(c)) {
        return;
    }
    switch (c.group) {
    case GROUP_RACE:
        client().login.race = c.value;
        break;
    case GROUP_SEX:
        client().login.sex = c.value;
        break;
    case GROUP_ALPHA:
        client().settings.do_alpha = c.value;
        break;
    case GROUP_SOUND:
        sound_ = !sound_;
        break;
    case GROUP_SHADOWS:
        shadows_ = !shadows_;
        break;
    }
}

/* ---- the buttons ---- */

void SetupScreen::keep_options(void)
{
    client().settings.dosound = sound_;
    client().settings.do_shadow = shadows_;
}

void SetupScreen::quit(void)
{
    keep_options();
    client().settings.save();
    app().quit = 1;
    active_ = false;
}

void SetupScreen::start(void)
{
    Login &login = client().login;

    if (client().net.status) {
        return; /* connecting already */
    }
    /* what is not chosen is drawn by lot; the screen goes on showing the player's choice: Start may be pressed again
       after a failed connection */
    srand((unsigned)time(NULL));
    const int sex = login.sex ? login.sex : borland_random(2) + 1;
    const int race = login.race ? login.race : borland_random(4) + 1;

    login.race_template = race_template(race, sex);
    client().settings.save();
    app().platform->thread_start(Connection::connect_thread, NULL, 16384);
}

void SetupScreen::new_account(void)
{
    key &okey = client().settings.okey;

    if (!confirm("Are you sure?", "Do you really want to create a new account?\n\n"
                                  "Your old account will no longer be accessible, unless you remembered to save it. "
                                  "You did save it, didn't you?\n") ||
        !confirm("Are you really sure?", "Have you read and understood the previous message?")) {
        return;
    }
    okey.usnr = okey.pass1 = okey.pass2 = 0;
    strcpy(okey.name, "New Account");
    client().settings.pdata.changed = 1;
    client().settings.pdata.cname[0] = 0; /* the old character's name is taken: the new one needs its own */
}

void SetupScreen::load_account(const char *file)
{
    if (confirm("Are you sure?",
                "Do you really want to load an account?\n\n"
                "Your old account will no longer be accessible if you didn't save it yet. You did save "
                "it, didn't you?\n")) {
        const Settings::Moa result = client().settings.load_account(file);

        if (result == Settings::Moa::cant_open) {
            message("Error", ("Could not open file \"" + std::string(file) + "\".").c_str(), true);
        } else if (result == Settings::Moa::too_short) {
            message("Error", ("\"" + std::string(file) + "\" is not a character file (too short).").c_str(), true);
        }
    }
    race_of_template(client().settings.okey.race, &client().login.race, &client().login.sex);
}

void SetupScreen::save_account(const char *file)
{
    const Settings::Moa result = client().settings.save_account(file);

    if (result == Settings::Moa::cant_open) {
        message("Error", ("Could not open file \"" + std::string(file) + "\".").c_str(), true);
    } else if (result == Settings::Moa::cant_write) {
        message("Error", ("Could not write \"" + std::string(file) + "\" (disk full?).").c_str(), true);
    } else {
        message("Done", ("Saved as \"" + std::string(file) + "\".").c_str(), false);
    }
}

void SetupScreen::press(int button)
{
    char file[256] = "";

    switch (button) {
    case BUTTON_START:
        keep_options();
        start();
        break;
    case BUTTON_LOAD:
        if (app().platform->file_dialog(0, file, sizeof(file))) {
            load_account(file);
        }
        break;
    case BUTTON_SAVE:
        snprintf(file, sizeof(file), "%.39s.moa", client().settings.okey.name);
        if (app().platform->file_dialog(1, file, sizeof(file))) {
            save_account(file);
        }
        break;
    case BUTTON_NEWS:
        app().platform->open_url(MNEWS);
        break;
    case BUTTON_HELP:
        app().platform->open_url(MHELP);
        break;
    case BUTTON_QUIT:
        quit();
        break;
    case BUTTON_NEW:
        new_account();
        break;
    }
}

/* ---- input ---- */

void SetupScreen::mouse(int x, int y, int state)
{
    mouse_x_ = x;
    mouse_y_ = y;
    if (dialog_.shown) {
        dialog_.mouse(x, y, state);
        return;
    }
    if (state == MS_LB_UP) { /* a button acts when it is released where it was pressed */
        const int button = pressed_;

        pressed_ = -1;
        if (button >= 0 && over(setup_buttons[button].at)) {
            press(button);
        }
        return;
    }
    if (state != MS_LB_DOWN) {
        return;
    }
    for (int f = 0; f < SETUP_FIELDS; f++) {
        if (over(setup_fields[f].at)) {
            if (f != FIELD_NAME || !name_final()) {
                focus_ = (SetupField)f;
            }
            return;
        }
    }
    for (int b = 0; b < SETUP_BUTTONS; b++) {
        if (over(setup_buttons[b].at)) {
            pressed_ = b;
            return;
        }
    }
    for (const SetupChoice &c : setup_choices) {
        if (x >= c.x && x < c.x + SETUP_CHOICE_W && y >= c.y - 2 && y < c.y - 2 + SETUP_ROW) {
            choose(c);
            return;
        }
    }
}

void SetupScreen::key_down(int vk)
{
    if (dialog_.shown) {
        dialog_.key(vk);
        return;
    }
    keep_off_final_name();
    if (vk == VK_BACK) {
        char *buf = buffer(focus_);

        if (*buf) {
            buf[strlen(buf) - 1] = 0;
            if (focus_ != FIELD_PASSWORD) {
                client().settings.pdata.changed = 1;
            }
        }
    } else if (vk == VK_TAB) {
        const int step = app().platform->key_down(VK_SHIFT) ? SETUP_FIELDS - 1 : 1;

        do {
            focus_ = (SetupField)((focus_ + step) % SETUP_FIELDS);
        } while (focus_ == FIELD_NAME && name_final());
    } else if (vk == VK_ESCAPE) {
        quit();
    }
}

void SetupScreen::character(int c)
{
    if (dialog_.shown) {
        dialog_.character(c);
        return;
    }
    keep_off_final_name();
    if (c == VK_RETURN) {
        press(BUTTON_START);
        return;
    }
    char *buf = buffer(focus_);
    const size_t len = strlen(buf);

    if (c < 32 || c > 126 || len >= (size_t)setup_fields[focus_].most) {
        return;
    }
    buf[len] = (char)c;
    buf[len + 1] = 0;
    if (focus_ != FIELD_PASSWORD) {
        client().settings.pdata.changed = 1;
    }
}

void SetupScreen::close_request(void)
{
    quit();
}

/* ---- the thread that connects ---- */

void SetupScreen::set_status(const char *text_)
{
    app().platform->mutex_lock(lock_);
    status_ = text_;
    app().platform->mutex_unlock(lock_);
}

void SetupScreen::set_motd(const char *text_)
{
    app().platform->mutex_lock(lock_);
    motd_ = text_;
    app().platform->mutex_unlock(lock_);
}

std::string SetupScreen::status(void) const
{
    app().platform->mutex_lock(lock_);
    std::string copy = status_;
    app().platform->mutex_unlock(lock_);
    return copy;
}

std::string SetupScreen::motd(void) const
{
    app().platform->mutex_lock(lock_);
    std::string copy = motd_;
    app().platform->mutex_unlock(lock_);
    return copy;
}

/* ---- the screen's life ---- */

void SetupScreen::run(void)
{
    if (!lock_) {
        lock_ = app().platform->mutex_create();
    }
    sound_ = client().settings.dosound != 0;
    shadows_ = client().settings.do_shadow != 0;
    race_of_template(client().settings.okey.race, &client().login.race, &client().login.sex);
    focus_ = FIELD_NAME;
    logged_in_ = false;
    active_ = true;
    app().platform->set_cursor(CT_NONE);

    while (active_ && !logged_in_) {
        while (active_ && app().platform->pump_events()) {
        }
        if (!active_) {
            break;
        }
        keep_off_final_name();
        draw_setup(*this);
        app().renderer->flip();
        app().platform->sleep(15);
    }
    if (logged_in_) {
        client().net.begin_game();
    }
    active_ = false;
    client().settings.save();
}

Screen &current_screen(void)
{
    if (app().setup_screen.active()) {
        return app().setup_screen;
    }
    return app().game_screen;
}
