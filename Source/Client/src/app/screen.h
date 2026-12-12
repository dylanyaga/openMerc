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
 * The screen that has the input: the setup screen before the game starts, the
 * game screen after. Each takes the same five events from the platform (the
 * game_* callbacks of main.cpp hand them to current_screen()) and does what
 * its screen does with them.
 */
#ifndef OPENMERC_SCREEN_H
#define OPENMERC_SCREEN_H

class Screen {
  public:
    virtual ~Screen() = default;
    virtual void key_down(int vk) = 0;               /* a key pressed (Windows VK codes) */
    virtual void character(int c) = 0;               /* a character typed */
    virtual void mouse(int x, int y, int state) = 0; /* the mouse moved or a button changed (MS_*) */
    virtual void wheel(int dir) = 0;                 /* the mouse wheel, 1 = back */
    virtual void close_request(void) = 0;            /* the window's close button */
};

/* the account, options and Start/Quit screen (setup_screen.cpp) */
class SetupScreen final : public Screen {
  public:
    void key_down(int vk) override;
    void character(int c) override;
    void mouse(int x, int y, int state) override;
    void wheel(int) override
    {}
    void close_request(void) override;
};

/* the game itself: the panels, the chat line, the keys (main.cpp) */
class GameScreen final : public Screen {
  public:
    void key_down(int vk) override;
    void character(int c) override;
    void mouse(int x, int y, int state) override;
    void wheel(int dir) override;
    void close_request(void) override;
};

Screen &current_screen(void); /* the setup screen while it is active, else the game's */

#endif
