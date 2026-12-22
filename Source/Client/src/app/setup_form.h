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
 * The setup screen's form on its 800 x 600 canvas: where the text fields, the
 * choices and the buttons are. The screen (setup_screen.cpp) asks what is
 * under the mouse, the picture (setup_view.cpp) is drawn from the same tables.
 */
#ifndef OPENMERC_CLIENT_SETUP_FORM_H
#define OPENMERC_CLIENT_SETUP_FORM_H

#include "game/layout.h" /* ui_rect */

inline constexpr int SETUP_CHAR_W = 6; /* the font's cell */

enum SetupField {
    FIELD_NAME,
    FIELD_PASSWORD,
    FIELD_DESCRIPTION,
    SETUP_FIELDS
};
inline constexpr struct {
    ui_rect at;
    int most; /* characters it takes */
} setup_fields[SETUP_FIELDS] = {
        {{240, 113, SETUP_CHAR_W * 38 + 8, 15}, 38},
        {{240, 137, SETUP_CHAR_W * 14 + 8, 15}, 14},
        {{130, 178, SETUP_CHAR_W * 90 + 8, 26}, 150}, /* two lines of 90 */
};

enum SetupButton {
    BUTTON_START,
    BUTTON_LOAD,
    BUTTON_SAVE,
    BUTTON_NEWS,
    BUTTON_HELP,
    BUTTON_QUIT,
    BUTTON_NEW,
    SETUP_BUTTONS
};
inline constexpr struct {
    ui_rect at;
    const char *label;
} setup_buttons[SETUP_BUTTONS] = {
        {{130, 525, 80, 18}, "Start"},       {{220, 525, 80, 18}, "Load"}, {{310, 525, 80, 18}, "Save"},
        {{400, 525, 80, 18}, "News"},        {{490, 525, 80, 18}, "Help"}, {{580, 525, 80, 18}, "Quit"},
        {{560, 87, 110, 18}, "New Account"},
};

/* the choices: rows of "(o) label", one of a group (or "[x] label" for a switch), with the group's title above */
enum SetupGroup {
    GROUP_RACE,   /* value 1..8 */
    GROUP_SEX,    /* 1 male, 2 female */
    GROUP_ALPHA,  /* Settings::do_alpha */
    GROUP_SOUND,  /* a switch */
    GROUP_SHADOWS /* a switch */
};
struct SetupChoice {
    SetupGroup group;
    int value;
    int x, y;
    const char *label;
};
inline constexpr int SETUP_ROW = 15;       /* from one choice to the next */
inline constexpr int SETUP_CHOICE_W = 150; /* a click anywhere on the label takes it */
inline constexpr SetupChoice setup_choices[] = {
        {GROUP_RACE, 1, 130, 236, "Templar"},
        {GROUP_RACE, 2, 130, 251, "Mercenary"},
        {GROUP_RACE, 3, 130, 266, "Harakim"},
        {GROUP_RACE, 4, 130, 287, "Seyan'Du"}, /* the earned ones, below a line */
        {GROUP_RACE, 5, 130, 302, "Arch-Templar"},
        {GROUP_RACE, 6, 130, 317, "Arch-Harakim"},
        {GROUP_RACE, 7, 130, 332, "Warrior"},
        {GROUP_RACE, 8, 130, 347, "Sorcerer"},
        {GROUP_SEX, 1, 330, 236, "Male"},
        {GROUP_SEX, 2, 330, 251, "Female"},
        {GROUP_ALPHA, 2, 330, 290, "Full Alpha"},
        {GROUP_ALPHA, 1, 330, 305, "Partial Alpha"},
        {GROUP_ALPHA, 0, 330, 320, "No Alpha"},
        {GROUP_SOUND, 0, 520, 236, "Sound Effects"},
        {GROUP_SHADOWS, 0, 520, 251, "Shadows"},
};

/* a point on a box, its right and bottom lines included */
constexpr bool on_box(const ui_rect &r, int x, int y)
{
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

#endif
