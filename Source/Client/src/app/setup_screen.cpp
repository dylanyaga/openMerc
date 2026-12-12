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
 * In-game setup screen: account, password, race, options, Start/Quit,
 * Load/Save (.moa), Help/News. Drawn into the game's 800x600 frame with the
 * game's own font and handled by the game's input, so it works with every
 * platform backend. It replaces the Win32 "Game Setup" dialog (merc.rc
 * OPTIONS) and keeps its behaviour: the rules below follow the original
 * dialog procedure (OptionsProc).
 */
#include "core/compat.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "platform/platform.h"
#include "platform/keys.h"
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "app/setup_screen.h"
#include "app/client_root.h"
#include "app/app.h"

/* game state the screen edits (options.cpp, connection.cpp, main.cpp) */
static const char *const new_msg1 = {
        "Do you really want to create a new account?\n\n"
        "Your old account will no longer be accessible, unless you remembered to save it. You did save it, "
        "didn't you?\n"};
static const char *const new_msg2 = {"Have you read and understood the previous message?"};

void load_char(char *name);
void save_char(char *name);

#define RGB565(r, g, b) ((unsigned short)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

#define COL_BACK    RGB565(16, 20, 32)
#define COL_PANEL   RGB565(28, 34, 52)
#define COL_FRAME   RGB565(200, 160, 70) /* gold, like the game UI's borders */
#define COL_FIELD   RGB565(8, 10, 16)
#define COL_FOCUS   RGB565(230, 200, 90)
#define COL_BUTTON  RGB565(52, 62, 92)
#define COL_HOVER   RGB565(78, 92, 132)
#define COL_PRESSED RGB565(30, 36, 56)

#define FONT_TEXT  1
#define FONT_TITLE 2
#define FONT_HINT  3
#define FONT_ERROR 0

#define CW 6 /* font cell width */

/* text fields */
#define F_NAME  0
#define F_PASS  1
#define F_DESC  2
#define NFIELDS 3

static const int field_max[NFIELDS] = {38, 14, 150};

/* The server takes a typed name only while the character is new
   (CF_NEWUSER); once it accepts one, it stores exactly that name, only
   re-capitalised. So a typed name equal to the account's name (ignoring
   case) was accepted and is final: the field is shown but can't be edited.
   A rejected name doesn't match, and New Account resets the account, so
   both stay editable. */
static int name_locked(void)
{
    return name_is_final(client().settings.pdata.cname, client().settings.okey.name, client().settings.okey.usnr);
}

/* keep the focus off a locked Name field */
static void fix_focus(void)
{
    if (app().setup.focus == F_NAME && name_locked()) {
        app().setup.focus = F_PASS;
    }
}

/* ---- layout ---- */

struct rect {
    int x, y, w, h;
};

static const struct rect field_rect[NFIELDS] = {
        {240, 113, CW * 38 + 8, 15}, /* name */
        {240, 137, CW * 14 + 8, 15}, /* password */
        {130, 178, CW * 90 + 8, 26}, /* description, two lines of 90 */
};

/* race radio buttons: dialog race numbers 1..8 */
static const char *const race_name[9] = {
        "", "Templar", "Mercenary", "Harakim", "Seyan'Du", "Arch-Templar", "Arch-Harakim", "Warrior", "Sorcerer"};
/* the backdrop tile's sprite number: unused in gx00/pnglib; see draw() */
#define SPR_SETUP_BACK 5

#define RACE_X      130
#define RACE_Y      236
#define RACE_DIV    6                   /* gap with a line between the basic races (1..3) and the earned ones */
#define COL_DIVIDER RGB565(114, 97, 61) /* the gold frame, dimmed */

/* the chosen race's character, in the gap between the race and gender columns */
#define FIGURE_X 245
#define FIGURE_Y 261

#define SEX_X   330
#define SEX_Y   236
#define ALPHA_X 330
#define ALPHA_Y 290
#define OPT_X   520
#define OPT_Y   236

#define ROW 15

/* the y of race option n: the earned races sit below the divider */
static int race_y(int n)
{
    return RACE_Y + (n - 1) * ROW + (n >= 4 ? RACE_DIV : 0);
}

enum {
    B_START,
    B_LOAD,
    B_SAVE,
    B_NEWS,
    B_HELP,
    B_QUIT,
    B_NEW,
    NBUTTONS
};
static const struct rect button_rect[NBUTTONS] = {
        {130, 525, 80, 18}, {220, 525, 80, 18}, {310, 525, 80, 18}, {400, 525, 80, 18},
        {490, 525, 80, 18}, {580, 525, 80, 18}, {560, 87, 110, 18},
};
static const char *const button_name[NBUTTONS] = {"Start", "Load", "Save", "News", "Help", "Quit", "New Account"};

/* the open dialog (see setup_message/setup_confirm below) */
#define DLG_W     420
#define DLG_LINES 12
#define DLG_COLS  ((DLG_W - 40) / CW)
#define DLG_BW    80

static struct {
    int on;      /* a dialog is shown */
    int confirm; /* Yes/No (else OK) */
    int error;   /* title in the error font */
    int answer;  /* -1 while open, then 1 = OK/Yes, 0 = No */
    int sel;     /* the button Enter presses: 1 = Yes/OK, 0 = No */
    int pressed; /* button held down: 1, 0, or -1 */
    const char *title;
    char line[DLG_LINES][DLG_COLS + 1];
    int lines;
    struct rect box, yes, no;
} dlg;

static void dlg_mouse(int x, int y, int state);
static void dlg_key(int vk);
static void dlg_char(int c);

static int inside(const struct rect *r, int x, int y)
{
    return x >= r->x && x <= r->x + r->w && y >= r->y && y <= r->y + r->h;
}

/* ---- connect thread interface ---- */

void setup_status(const char *text)
{
    app().platform->mutex_lock(app().setup.lock);
    strncpy(app().setup.status, text, sizeof(app().setup.status) - 1);
    app().setup.status[sizeof(app().setup.status) - 1] = 0;
    app().platform->mutex_unlock(app().setup.lock);
}

void setup_motd(const char *text)
{
    app().platform->mutex_lock(app().setup.lock);
    strncpy(app().setup.motd, text, sizeof(app().setup.motd) - 1);
    app().setup.motd[sizeof(app().setup.motd) - 1] = 0;
    app().platform->mutex_unlock(app().setup.lock);
}

void setup_close(void)
{
    app().setup.close_requested = 1;
}

int setup_active(void)
{
    return app().setup.active;
}

/* ---- drawing ---- */

static void text(int x, int y, int font, const char *s)
{
    app().renderer->puttext(x, y, font, (char *)s);
}

/* wrapped text in a box: '\n' starts a new line, long lines wrap */
static void text_box(int x, int y, int w, int lines, int font, const char *s)
{
    char line[128];
    int cols = (w - 8) / CW, n, l;

    if (cols > (int)sizeof(line) - 1) {
        cols = sizeof(line) - 1;
    }
    for (l = 0; l < lines && *s; l++) {
        for (n = 0; n < cols && s[n] && s[n] != '\n'; n++) {
            line[n] = s[n];
        }
        line[n] = 0;
        text(x + 4, y + 4 + l * 11, font, line);
        s += n;
        if (*s == '\n') {
            s++;
        }
    }
}

static void draw_field(int f)
{
    const struct rect *r = &field_rect[f];
    const char *src = f == F_NAME   ? client().settings.pdata.cname
                      : f == F_PASS ? client().login.passwd
                                    : client().settings.pdata.desc;
    char buf[160];
    int n, len = strlen(src);

    if (f == F_NAME && name_locked()) {
        /* final name: greyed out, not editable */
        app().renderer->fillrect(r->x, r->y, r->w, r->h, COL_PANEL);
        app().renderer->showbox(r->x, r->y, r->w, r->h, COL_BUTTON);
        text(r->x + 4, r->y + 4, FONT_HINT, src);
        return;
    }

    app().renderer->fillrect(r->x, r->y, r->w, r->h, COL_FIELD);
    app().renderer->showbox(r->x, r->y, r->w, r->h, app().setup.focus == f ? COL_FOCUS : COL_FRAME);

    /* empty Name field of an existing account: the character's current name
	   as a hint in the hint colour. Display only, never stored or sent: the
	   field stays what the player typed, so a character the server named
	   (still CF_NEWUSER) can be given a name later, as before */
    if (f == F_NAME && len == 0 && client().settings.okey.usnr) {
        text(r->x + 4, r->y + 4, FONT_HINT, client().settings.okey.name);
    }

    for (n = 0; n < len && n < (int)sizeof(buf) - 2; n++) {
        buf[n] = f == F_PASS ? '*' : src[n];
    }
    if (app().setup.focus == f && (app().platform->ticks_ms() / 500) % 2) {
        buf[n++] = '_';
    }
    buf[n] = 0;

    if (f == F_DESC) {
        char l1[91], l2[91];

        memset(l1, 0, sizeof(l1));
        memset(l2, 0, sizeof(l2));
        memcpy(l1, buf, min(n, 90));
        if (n > 90) {
            memcpy(l2, buf + 90, min(n - 90, 90));
        }
        text(r->x + 4, r->y + 4, FONT_TEXT, l1);
        text(r->x + 4, r->y + 15, FONT_TEXT, l2);
    } else {
        text(r->x + 4, r->y + 4, FONT_TEXT, buf);
    }
}

static void draw_option(int x, int y, int radio, int on, const char *label)
{
    char buf[64];

    sprintf(buf, radio ? "(%c) %s" : "[%c] %s", on ? (radio ? 'o' : 'x') : ' ', label);
    text(x, y, FONT_TEXT, buf);
}

/* a race or gender option that can't be chosen is dimmed (still bright if
   it is the current one: an existing character's race) */
static void draw_choice(int x, int y, int on, int choosable, const char *label)
{
    draw_option(x, y, 1, on, label);
    if (!on && !choosable) {
        app().renderer->dimrect(x, y, (int)(strlen(label) + 4) * CW, 9, COL_PANEL); /* the glyphs are 9 high */
    }
}

static void draw_button(int b)
{
    const struct rect *r = &button_rect[b];
    int len = strlen(button_name[b]);
    int hover = !dlg.on && inside(r, app().setup.mouse_x, app().setup.mouse_y);
    int down = app().setup.pressed == b && hover;

    app().renderer->fillrect(r->x, r->y, r->w, r->h, down ? COL_PRESSED : hover ? COL_HOVER : COL_BUTTON);
    app().renderer->showbox(r->x, r->y, r->w, r->h, hover ? COL_FOCUS : COL_FRAME);
    text(r->x + (r->w - len * CW) / 2 + down, r->y + 5 + down, FONT_TEXT, button_name[b]);
}

static void draw(void)
{
    char buf[256], st[256], md[256];
    int n;

    /* backdrop: a 128x128 seamless tile (res/setup_back.png, shipped as
	   gfx/00005.png: the client loads a sprite from gfx/<nr>.png first) */
    app().renderer->tile_sprite(SPR_SETUP_BACK, 0, 0, 128, 128, 0);
    app().renderer->sprite_rect_navy(1, 505, 5, 270, 204, 100, 40, 600, 520); /* the game's navy stone */
    app().renderer->showbox(100, 40, 600, 520, COL_FRAME);

    sprintf(buf, MNAME " v%d.%02d.%02d  --  Game Options", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);
    text(400 - strlen(buf) * CW / 2, 55, FONT_TITLE, buf);

    text(130, 92, FONT_TEXT, "Account:");
    text(240, 92, FONT_TITLE, client().settings.okey.name);

    text(130, 117, FONT_TEXT, "Name:");
    text(130, 141, FONT_TEXT, "Password:");
    text(130, 165, FONT_TEXT, "Description:");
    fix_focus();
    for (n = 0; n < NFIELDS; n++) {
        draw_field(n);
    }

    text(RACE_X, RACE_Y - 16, FONT_TITLE, "Race");
    for (n = 1; n <= 8; n++) {
        draw_choice(RACE_X, race_y(n), client().login.race == n, race_choosable(n, client().settings.okey.usnr),
                    race_name[n]);
    }
    app().renderer->fillrect(RACE_X, race_y(4) - RACE_DIV / 2 - 2, 16 * CW, 1, COL_DIVIDER);
    app().renderer->copyspritex(race_sprite(client().login.race, client().login.sex), FIGURE_X, FIGURE_Y,
                                0); /* 0: full light, no border */

    text(SEX_X, SEX_Y - 16, FONT_TITLE, "Gender");
    draw_choice(SEX_X, SEX_Y, client().login.sex == 1, !client().settings.okey.usnr, "Male");
    draw_choice(SEX_X, SEX_Y + ROW, client().login.sex == 2, !client().settings.okey.usnr, "Female");

    text(ALPHA_X, ALPHA_Y - 16, FONT_TITLE, "Alpha");
    draw_option(ALPHA_X, ALPHA_Y, 1, client().settings.do_alpha == 2, "Full Alpha");
    draw_option(ALPHA_X, ALPHA_Y + ROW, 1, client().settings.do_alpha == 1, "Partial Alpha");
    draw_option(ALPHA_X, ALPHA_Y + 2 * ROW, 1, client().settings.do_alpha == 0, "No Alpha");

    text(OPT_X, OPT_Y - 16, FONT_TITLE, "Options");
    draw_option(OPT_X, OPT_Y, 0, app().setup.opsound, "Sound Effects");
    draw_option(OPT_X, OPT_Y + ROW, 0, app().setup.opshadow, "Shadows");
    draw_option(OPT_X, OPT_Y + 2 * ROW, 0, app().setup.opclassic, "Classic 800x600");

    app().platform->mutex_lock(app().setup.lock);
    strcpy(st, app().setup.status);
    strcpy(md, app().setup.motd);
    app().platform->mutex_unlock(app().setup.lock);

    app().renderer->fillrect(130, 375, 540, 50, COL_FIELD);
    app().renderer->showbox(130, 375, 540, 50, COL_FRAME);
    text_box(130, 375, 540, 4, strstr(st, "ERROR") || strstr(st, "exit") ? FONT_ERROR : FONT_TEXT, st);

    app().renderer->fillrect(130, 440, 540, 50, COL_FIELD);
    app().renderer->showbox(130, 440, 540, 50, COL_FRAME);
    text_box(130, 440, 540, 4, FONT_HINT, md);

    for (n = 0; n < NBUTTONS; n++) {
        draw_button(n);
    }
    text(130, 503, FONT_HINT, "Tab: next field   Enter: Start   Esc: Quit   Alt+Enter: window");
}

/* ---- actions (as in the original dialog) ---- */

static void apply_options(void)
{
    client().settings.dosound = app().setup.opsound;
    client().settings.do_shadow = app().setup.opshadow;
    client().settings.ui_classic = app().setup.opclassic;
}

static void do_quit(void)
{
    apply_options();
    client().settings.save();
    app().quit = 1;
    app().setup.active = 0;
}

static void do_start(void)
{
    if (client().net.status) {
        return; /* already connecting */
    }
    apply_options();
    setup_start();
}

static void do_new_account(void)
{
    if (!setup_confirm("Are you sure?", new_msg1)) {
        return;
    }
    if (!setup_confirm("Are you really sure?", new_msg2)) {
        return;
    }
    client().settings.okey.usnr = 0;
    client().settings.okey.pass1 = 0;
    client().settings.okey.pass2 = 0;
    client().settings.pdata.changed = 1;
    strcpy(client().settings.okey.name, "New Account");
    client().settings.pdata.cname[0] = 0; /* the old character's name is taken: the new one needs its own */
}

static void do_load(void)
{
    char name[256] = "";

    if (app().platform->file_dialog(0, name, sizeof(name))) {
        load_char(name);
    }
    translate_okey2race(&client().login.race, &client().login.sex);
}

static void do_save(void)
{
    char name[256];

    snprintf(name, sizeof(name), "%s.moa", client().settings.okey.name);
    if (app().platform->file_dialog(1, name, sizeof(name))) {
        save_char(name);
    }
}

/* race and gender are chosen only for a new character (the server ignores
   them for an existing one); the options that can't be chosen are dimmed
   and clicks on them do nothing */
static void choose_sex(int s)
{
    if (!client().settings.okey.usnr) {
        client().login.sex = s;
    }
}

static void choose_race(int r)
{
    if (race_choosable(r, client().settings.okey.usnr)) {
        client().login.race = r;
    }
}

static void button(int b)
{
    switch (b) {
    case B_START:
        do_start();
        break;
    case B_LOAD:
        do_load();
        break;
    case B_SAVE:
        do_save();
        break;
    case B_NEWS:
        app().platform->open_url(MNEWS);
        break;
    case B_HELP:
        app().platform->open_url(MHELP);
        break;
    case B_QUIT:
        do_quit();
        break;
    case B_NEW:
        do_new_account();
        break;
    }
}

/* ---- input ---- */

void setup_mouse(int x, int y, int state)
{
    int n;

    app().setup.mouse_x = x;
    app().setup.mouse_y = y;

    if (dlg.on) {
        dlg_mouse(x, y, state);
        return;
    }

    /* buttons act on release over the same button, like Windows buttons */
    if (state == MS_LB_UP) {
        n = app().setup.pressed;
        app().setup.pressed = -1;
        if (n >= 0 && inside(&button_rect[n], x, y)) {
            button(n);
        }
        return;
    }
    if (state != MS_LB_DOWN) {
        return;
    }

    for (n = 0; n < NFIELDS; n++) {
        if (inside(&field_rect[n], x, y)) {
            if (!(n == F_NAME && name_locked())) {
                app().setup.focus = n;
            }
            return;
        }
    }
    for (n = 0; n < NBUTTONS; n++) {
        if (inside(&button_rect[n], x, y)) {
            app().setup.pressed = n;
            return;
        }
    }

    /* option rows: click anywhere on the label */
    if (x >= RACE_X && x < RACE_X + 150 && y >= race_y(1) - 2 && y < race_y(8) - 2 + ROW) {
        for (n = 1; n <= 8; n++) {
            if (y >= race_y(n) - 2 && y < race_y(n) - 2 + ROW) {
                choose_race(n);
            }
        }
    } else if (y >= SEX_Y - 2 && y < SEX_Y - 2 + 2 * ROW && x >= SEX_X && x < SEX_X + 150) {
        choose_sex((y - SEX_Y + 2) / ROW + 1);
    } else if (y >= ALPHA_Y - 2 && y < ALPHA_Y - 2 + 3 * ROW && x >= ALPHA_X && x < ALPHA_X + 150) {
        client().settings.do_alpha = 2 - (y - ALPHA_Y + 2) / ROW;
    } else if (y >= OPT_Y - 2 && y < OPT_Y - 2 + ROW && x >= OPT_X && x < OPT_X + 150) {
        app().setup.opsound = 1 - app().setup.opsound;
    } else if (y >= OPT_Y - 2 + ROW && y < OPT_Y - 2 + 2 * ROW && x >= OPT_X && x < OPT_X + 150) {
        app().setup.opshadow = 1 - app().setup.opshadow;
    } else if (y >= OPT_Y - 2 + 2 * ROW && y < OPT_Y - 2 + 3 * ROW && x >= OPT_X && x < OPT_X + 150) {
        app().setup.opclassic = 1 - app().setup.opclassic;
    }
}

static char *field_buf(int f)
{
    return f == F_NAME   ? client().settings.pdata.cname
           : f == F_PASS ? client().login.passwd
                         : client().settings.pdata.desc;
}

void setup_key_down(int vk)
{
    char *buf;
    int len;

    if (dlg.on) {
        dlg_key(vk);
        return;
    }
    fix_focus();
    buf = field_buf(app().setup.focus);
    len = strlen(buf);

    switch (vk) {
    case 8: /* Backspace */
        if (len) {
            buf[len - 1] = 0;
            if (app().setup.focus != F_PASS) {
                client().settings.pdata.changed = 1;
            }
        }
        break;
    case 9: /* Tab, Shift+Tab */
        app().setup.focus = (app().setup.focus + (app().platform->key_down(VK_SHIFT) ? NFIELDS - 1 : 1)) % NFIELDS;
        if (app().setup.focus == F_NAME && name_locked()) {
            app().setup.focus = (app().setup.focus + (app().platform->key_down(VK_SHIFT) ? NFIELDS - 1 : 1)) % NFIELDS;
        }
        break;
    case 27: /* Esc: like the dialog's Cancel */
        do_quit();
        break;
    }
}

void setup_char(int c)
{
    char *buf;
    int len;

    if (dlg.on) {
        dlg_char(c);
        return;
    }
    fix_focus();
    buf = field_buf(app().setup.focus);
    len = strlen(buf);

    if (c == 13) /* Enter: the dialog's default button */
    {
        do_start();
        return;
    }
    if (c < 32 || c > 126 || len >= field_max[app().setup.focus]) {
        return;
    }
    buf[len] = (char)c;
    buf[len + 1] = 0;
    if (app().setup.focus != F_PASS) {
        client().settings.pdata.changed = 1;
    }
}

void setup_close_request(void)
{
    do_quit();
}

/* ---- dialogs in the setup screen's style ----
   setup_message() / setup_confirm() replace the system message boxes while
   the setup screen is shown: a panel over the dimmed screen, with its own
   event loop until it is answered (Enter = OK/Yes, Esc = No, Left/Right/
   Tab move between Yes and No, Y/N). Outside the setup screen they fall
   back to the system dialogs (app().platform->message/confirm). */

/* word-wrap text into dlg.line ('\n' starts a new line) */
static void dlg_wrap(const char *t)
{
    dlg.lines = 0;
    while (*t && dlg.lines < DLG_LINES) {
        int n = 0, cut = -1;

        while (t[n] && t[n] != '\n' && n < DLG_COLS) {
            if (t[n] == ' ') {
                cut = n;
            }
            n++;
        }
        if (t[n] && t[n] != '\n' && cut > 0) {
            n = cut; /* break at the last space that fits */
        }
        memcpy(dlg.line[dlg.lines], t, n);
        dlg.line[dlg.lines++][n] = 0;
        t += n;
        if (*t == ' ' || *t == '\n') {
            t++;
        }
    }
    while (dlg.lines && !dlg.line[dlg.lines - 1][0]) {
        dlg.lines--; /* no empty lines at the end */
    }
}

static void dlg_layout(void)
{
    int h = 36 + dlg.lines * 11 + 16 + 18 + 14;

    dlg.box.w = DLG_W;
    dlg.box.h = h;
    dlg.box.x = (800 - DLG_W) / 2;
    dlg.box.y = (600 - h) / 2;
    dlg.yes.w = dlg.no.w = DLG_BW;
    dlg.yes.h = dlg.no.h = 18;
    dlg.yes.y = dlg.no.y = dlg.box.y + h - 18 - 14;
    if (dlg.confirm) {
        dlg.yes.x = 400 - DLG_BW - 10;
        dlg.no.x = 400 + 10;
    } else {
        dlg.yes.x = 400 - DLG_BW / 2;
        dlg.no.x = -1000; /* no No button */
    }
}

static void dlg_button(const struct rect *r, int which, const char *label)
{
    int hover = inside(r, app().setup.mouse_x, app().setup.mouse_y);
    int down = dlg.pressed == which && hover;
    int len = strlen(label);

    app().renderer->fillrect(r->x, r->y, r->w, r->h, down ? COL_PRESSED : hover ? COL_HOVER : COL_BUTTON);
    app().renderer->showbox(r->x, r->y, r->w, r->h, hover || dlg.sel == which ? COL_FOCUS : COL_FRAME);
    text(r->x + (r->w - len * CW) / 2 + down, r->y + 5 + down, FONT_TEXT, label);
}

static void dlg_draw(void)
{
    const struct rect *b = &dlg.box;
    int n;

    app().renderer->dimrect(0, 0, 800, 600, 0); /* the screen behind, halfway to black */
    app().renderer->fillrect(b->x, b->y, b->w, b->h, COL_PANEL);
    app().renderer->showbox(b->x, b->y, b->w, b->h, COL_FRAME);
    text(400 - (int)strlen(dlg.title) * CW / 2, b->y + 12, dlg.error ? FONT_ERROR : FONT_TITLE, dlg.title);
    for (n = 0; n < dlg.lines; n++) {
        text(b->x + 20, b->y + 36 + n * 11, FONT_TEXT, dlg.line[n]);
    }
    if (dlg.confirm) {
        dlg_button(&dlg.yes, 1, "Yes");
        dlg_button(&dlg.no, 0, "No");
    } else {
        dlg_button(&dlg.yes, 1, "OK");
    }
}

static void dlg_mouse(int x, int y, int state)
{
    if (state == MS_LB_DOWN) {
        dlg.pressed = inside(&dlg.yes, x, y) ? 1 : dlg.confirm && inside(&dlg.no, x, y) ? 0 : -1;
    } else if (state == MS_LB_UP) {
        if (dlg.pressed == 1 && inside(&dlg.yes, x, y)) {
            dlg.answer = 1;
        } else if (dlg.pressed == 0 && inside(&dlg.no, x, y)) {
            dlg.answer = 0;
        }
        dlg.pressed = -1;
    }
}

static void dlg_key(int vk)
{
    switch (vk) {
    case 27: /* Esc: No (or OK) */
        dlg.answer = 0;
        break;
    case 9:  /* Tab */
    case 37: /* Left */
    case 39: /* Right */
        if (dlg.confirm) {
            dlg.sel = !dlg.sel;
        }
        break;
    }
}

static void dlg_char(int c)
{
    if (c == 13 || c == ' ') {
        dlg.answer = dlg.sel;
    } else if (dlg.confirm && (c == 'y' || c == 'Y')) {
        dlg.answer = 1;
    } else if (dlg.confirm && (c == 'n' || c == 'N')) {
        dlg.answer = 0;
    }
}

static int run_dialog(const char *title, const char *t, int confirm, int error)
{
    memset(&dlg, 0, sizeof(dlg));
    dlg.title = title;
    dlg.confirm = confirm;
    dlg.error = error;
    dlg.answer = -1;
    dlg.sel = 1;
    dlg.pressed = -1;
    dlg_wrap(t);
    dlg_layout();
    app().setup.pressed = -1;
    dlg.on = 1;

    while (dlg.answer < 0 && app().setup.active && !app().setup.close_requested) {
        while (app().platform->pump_events()) {
        }
        draw();
        dlg_draw();
        app().renderer->flip();
        app().platform->sleep(15);
    }
    dlg.on = 0;
    return dlg.answer == 1;
}

void setup_message(const char *title, const char *t, int error)
{
    if (!app().setup.active) {
        app().platform->message(title, t, error);
        return;
    }
    run_dialog(title, t, 0, error);
}

int setup_confirm(const char *title, const char *t)
{
    if (!app().setup.active) {
        return app().platform->confirm(title, t);
    }
    return run_dialog(title, t, 1, 0);
}

/* ---- main loop ---- */

void setup_screen_run(void)
{
    if (!app().setup.lock) {
        app().setup.lock = app().platform->mutex_create();
    }

    app().setup.opsound = client().settings.dosound;
    app().setup.opshadow = client().settings.do_shadow;
    app().setup.opclassic = client().settings.ui_classic;
    translate_okey2race(&client().login.race, &client().login.sex);
    app().setup.focus = F_NAME;
    app().setup.close_requested = 0;
    app().setup.active = 1;
    app().platform->set_cursor(CT_NONE);

    while (app().setup.active && !app().setup.close_requested) {
        while (app().platform->pump_events()) {
            if (!app().setup.active) {
                break;
            }
        }
        if (!app().setup.active) {
            break;
        }
        draw();
        app().renderer->flip();
        app().platform->sleep(15);
    }
    app().setup.active = 0;
}

/* ---- the Screen the platform's events go to ---- */

void SetupScreen::key_down(int vk)
{
    setup_key_down(vk);
}

void SetupScreen::character(int c)
{
    setup_char(c);
}

void SetupScreen::mouse(int x, int y, int state)
{
    setup_mouse(x, y, state);
}

void SetupScreen::close_request(void)
{
    setup_close_request();
}

Screen &current_screen(void)
{
    if (setup_active()) {
        return app().setup_screen;
    }
    return app().game_screen;
}
