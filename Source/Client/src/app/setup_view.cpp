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
 * The setup screen's picture (app/setup_screen.h), on its 800 x 600 canvas.
 */
#include "core/compat.h"
#include <string.h>
#include "platform/platform.h"
#include "core/client.h"
#include "gfx/render.h"
#include "app/app.h"
#include "app/client_root.h"
#include "app/races.h"
#include "app/setup_screen.h"

static constexpr color_t PANEL = rgb(28, 34, 52), FRAME = rgb(200, 160, 70), /* gold, like the game's borders */
        FIELD = rgb(8, 10, 16), FOCUS = rgb(230, 200, 90), BUTTON = rgb(52, 62, 92), HOVER = rgb(78, 92, 132),
                         PRESSED = rgb(30, 36, 56), DIVIDER = rgb(114, 97, 61); /* the gold, dimmed */

enum Font {
    FONT_ERROR = 0,
    FONT_TEXT = 1,
    FONT_TITLE = 2,
    FONT_HINT = 3
};

static constexpr int BACKDROP = 5; /* the sprite of the 128 x 128 tile behind everything */

static void text(int x, int y, Font font, const std::string &s)
{
    app().renderer->puttext(x, y, font, s.c_str());
}

static void box(const ui_rect &r, color_t inside, color_t line)
{
    app().renderer->fillrect(r.x, r.y, r.w, r.h, inside);
    app().renderer->showbox(r.x, r.y, r.w, r.h, line);
}

static void draw_field(const SetupScreen &s, SetupField f)
{
    const ui_rect &r = setup_fields[f].at;
    std::string typed = s.text(f);

    if (f == FIELD_NAME && s.name_final()) { /* greyed out: it cannot be changed */
        box(r, PANEL, BUTTON);
        text(r.x + 4, r.y + 4, FONT_HINT, typed);
        return;
    }
    box(r, FIELD, s.focus() == f ? FOCUS : FRAME);
    /* an empty name of an account that exists: the character's name as a hint. It is never stored or sent: a character
       the server named can still be given one */
    if (f == FIELD_NAME && typed.empty() && client().settings.okey.usnr) {
        text(r.x + 4, r.y + 4, FONT_HINT, client().settings.okey.name);
    }
    if (f == FIELD_PASSWORD) {
        typed.assign(typed.size(), '*');
    }
    if (s.focus() == f && (app().platform->ticks_ms() / 500) % 2) { /* the caret */
        typed += '_';
    }
    text(r.x + 4, r.y + 4, FONT_TEXT, typed.substr(0, 90));
    if (f == FIELD_DESCRIPTION) {
        text(r.x + 4, r.y + 15, FONT_TEXT, typed.size() > 90 ? typed.substr(90) : "");
    }
}

/* "(o) label", or "[x] label" for a switch; one that cannot be chosen is dimmed, unless it is the one in use */
static void draw_choice(const SetupScreen &s, const SetupChoice &c)
{
    const bool on = s.chosen(c), a_switch = c.group == GROUP_SOUND || c.group == GROUP_SHADOWS;
    const std::string mark = a_switch ? (on ? "[x] " : "[ ] ") : (on ? "(o) " : "( ) ");

    text(c.x, c.y, FONT_TEXT, mark + c.label);
    if (!on && !s.can_choose(c)) {
        app().renderer->dimrect(c.x, c.y, (int)(strlen(c.label) + 4) * SETUP_CHAR_W, 9, PANEL);
    }
}

static void draw_button(const ui_rect &r, const std::string &label, bool hover, bool down, bool marked)
{
    box(r, down ? PRESSED : hover ? HOVER : BUTTON, hover || marked ? FOCUS : FRAME);
    text(r.x + (r.w - (int)label.size() * SETUP_CHAR_W) / 2 + down, r.y + 5 + down, FONT_TEXT, label);
}

/* what the server says: four lines at most, long ones are cut anywhere */
static void draw_message(int y, Font font, const std::string &s)
{
    const size_t columns = (540 - 8) / SETUP_CHAR_W;
    size_t at = 0;

    box({130, y, 540, 50}, FIELD, FRAME);
    for (int l = 0; l < 4 && at < s.size(); l++) {
        const std::string line = s.substr(at, std::min(s.find('\n', at), at + columns) - at);

        text(134, y + 4 + l * 11, font, line);
        at += line.size();
        at += at < s.size() && s[at] == '\n';
    }
}

static void draw_dialog(const SetupScreen &s)
{
    const SetupDialog &d = s.dialog();

    app().renderer->dimrect(0, 0, MODEX, MODEY, 0); /* the screen behind, halfway to black */
    box(d.box, PANEL, FRAME);
    text(MODEX / 2 - (int)d.title.size() * SETUP_CHAR_W / 2, d.box.y + 12, d.error ? FONT_ERROR : FONT_TITLE, d.title);
    for (size_t n = 0; n < d.lines.size(); n++) {
        text(d.box.x + 20, d.box.y + 36 + (int)n * 11, FONT_TEXT, d.lines[n]);
    }
    draw_button(d.yes, d.question ? "Yes" : "OK", s.over(d.yes), d.pressed == 1 && s.over(d.yes), d.chosen == 1);
    if (d.question) {
        draw_button(d.no, "No", s.over(d.no), d.pressed == 0 && s.over(d.no), d.chosen == 0);
    }
}

void draw_setup(const SetupScreen &s)
{
    const Login &login = client().login;
    const std::string status = s.status();

    app().renderer->tile_sprite(BACKDROP, 0, 0, 128, 128, 0);
    app().renderer->stone_rect(Stone::Navy, 100, 40, 600, 520); /* the game's navy stone */
    app().renderer->showbox(100, 40, 600, 520, FRAME);

    text(130, 92, FONT_TEXT, "Account:");
    text(240, 92, FONT_TITLE, client().settings.okey.name);
    text(130, 117, FONT_TEXT, "Name:");
    text(130, 141, FONT_TEXT, "Password:");
    text(130, 165, FONT_TEXT, "Description:");
    for (int f = 0; f < SETUP_FIELDS; f++) {
        draw_field(s, (SetupField)f);
    }

    text(130, 220, FONT_TITLE, "Race");
    text(330, 220, FONT_TITLE, "Gender");
    text(330, 274, FONT_TITLE, "Alpha");
    text(520, 220, FONT_TITLE, "Options");
    for (const SetupChoice &c : setup_choices) {
        draw_choice(s, c);
    }
    app().renderer->fillrect(130, 282, 16 * SETUP_CHAR_W, 1, DIVIDER); /* above the earned races */
    app().renderer->copyspritex(race_sprite(login.race, login.sex), 245, 261, 0);

    const bool bad = status.find("ERROR") != std::string::npos || status.find("exit") != std::string::npos;

    draw_message(375, bad ? FONT_ERROR : FONT_TEXT, status);
    draw_message(440, FONT_HINT, s.motd());

    for (int b = 0; b < SETUP_BUTTONS; b++) {
        const bool hover = !s.dialog().shown && s.over(setup_buttons[b].at);

        draw_button(setup_buttons[b].at, setup_buttons[b].label, hover, hover && s.pressed() == b, false);
    }
    text(130, 503, FONT_HINT, "Tab: next field   Enter: Start   Esc: Quit   Alt+Enter: window");
    if (s.dialog().shown) {
        draw_dialog(s);
    }
}
