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
 * The setup screen before the game: the account's name, password and
 * description, the race and gender of a new character, the options, and the
 * buttons (Start connects in the background; the screen stays until the login
 * has succeeded). Its questions and messages are drawn in its own style. What
 * it looks like is setup_view.cpp's. app().setup_screen.
 */
#ifndef OPENMERC_CLIENT_SETUP_SCREEN_H
#define OPENMERC_CLIENT_SETUP_SCREEN_H

#include <atomic>
#include <string>
#include <vector>

#include "app/screen.h"
#include "app/setup_form.h"

/* a message (OK) or a question (Yes, No) over the screen */
class SetupDialog {
  public:
    static constexpr int WIDTH = 420, MOST_LINES = 12, COLUMNS = (WIDTH - 40) / SETUP_CHAR_W;

    bool shown = false;
    bool question = false;
    bool error = false; /* the title in the error font */
    std::string title;
    std::vector<std::string> lines;
    ui_rect box = {}, yes = {}, no = {}; /* yes is the OK of a message, which has no no */
    int chosen = 1;                      /* what Enter presses: 1 = Yes or OK, 0 = No */
    int pressed = -1;                    /* the button held down: 1, 0 or -1 */
    int answer = -1;                     /* -1 while it is open, then 1 or 0 */

    void open(const char *title_text, const char *text, bool is_question, bool is_error);
    void key(int vk);
    void character(int c);
    void mouse(int x, int y, int state);
};

class SetupScreen final : public Screen {
  public:
    /* until the game starts (the login succeeded) or the player quits (app().quit is set) */
    void run(void);
    bool active(void) const
    {
        return active_;
    }

    void key_down(int vk) override;
    void character(int c) override;
    void mouse(int x, int y, int state) override;
    void wheel(int) override
    {}
    void close_request(void) override;

    /* over the screen while it is shown, else as the system's own boxes */
    void message(const char *title, const char *text, bool error);
    bool confirm(const char *title, const char *text);

    /* from the thread that connects */
    void set_status(const char *text);
    void set_motd(const char *text);
    void set_logged_in(void)
    {
        logged_in_ = true;
    }

    /* an account from or into a .moa file */
    void load_account(const char *file);
    void save_account(const char *file);
    /* Start: a race and gender where none is chosen, saved, connected in the background */
    void start(void);

    /* what the picture shows */
    SetupField focus(void) const
    {
        return focus_;
    }
    bool name_final(void) const; /* the server has taken the typed name: it is shown but not changed any more */
    const char *text(SetupField f) const;
    bool chosen(const SetupChoice &c) const;
    bool can_choose(const SetupChoice &c) const;
    bool over(const ui_rect &r) const
    {
        return on_box(r, mouse_x_, mouse_y_);
    }
    int pressed(void) const
    {
        return pressed_;
    }
    const SetupDialog &dialog(void) const
    {
        return dialog_;
    }
    std::string status(void) const;
    std::string motd(void) const;

  private:
    bool active_ = false;
    SetupField focus_ = FIELD_NAME;
    bool sound_ = false, shadows_ = false;
    int mouse_x_ = -1, mouse_y_ = -1;
    int pressed_ = -1; /* the button held down: it acts when it is released */
    SetupDialog dialog_;

    std::atomic<bool> logged_in_ = false;
    void *lock_ = nullptr; /* over the two texts: the thread writes them, the picture reads them */
    std::string status_ = "STATUS: OK", motd_;

    char *buffer(SetupField f) const;
    void keep_off_final_name(void);
    void choose(const SetupChoice &c);
    void press(int button);
    void new_account(void);
    void quit(void);
    void keep_options(void);
    bool ask(const char *title, const char *text, bool question, bool error);
};

/* the setup screen's Name field: a typed name equal to the account's (ignoring case), of a character that exists */
bool name_is_final(const char *typed, const char *account, unsigned int usnr);

void draw_setup(const SetupScreen &screen); /* (setup_view.cpp) */

#endif
