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
 * In-game setup screen (account, options, Start/Quit), drawn in the game
 * window by setup_screen.cpp. Replaces the Win32 "Game Setup" dialog.
 */
#ifndef OPENMERC_SETUP_H
#define OPENMERC_SETUP_H

/* run the setup screen until the game starts (login succeeded) or the
   player quits (then `quit` is set) */
void setup_screen_run(void);

/* 1 while the setup screen has the input */
int setup_active(void);

/* input while active (from main.cpp's game_* handlers) */
void setup_key_down(int vk);
void setup_char(int c);
void setup_mouse(int x, int y, int state);
void setup_close_request(void);

/* from the connect thread (connection.cpp) */
void setup_status(const char *text);
void setup_motd(const char *text);
void setup_close(void); /* login succeeded */

/* options.cpp: is the Name field's typed name the server-accepted, final one
   (equal to the account's name ignoring case, on an existing account)? */
int name_is_final(const char *typed, const char *account, unsigned int usnr);
/* the server template for setup-screen race 1..4 and gender 1/2 (options.cpp) */
int race_template(int race, int sex);
/* Start on the setup screen: connect in the background (options.cpp) */
void setup_start(void);
/* the setup screen race 1..8 (0 = none) and gender of okey.race (options.cpp) */
void translate_okey2race(int *race_ptr, int *sex_ptr);
/* the forward-facing standing sprite of setup-screen race 1..8 and gender, 0 = none (options.cpp) */
int race_sprite(int race, int sex);
/* can setup-screen race 1..8 be chosen (new character, not an earned race) (options.cpp) */
int race_choosable(int race, unsigned int usnr);
/* message and Yes/No dialogs in the setup screen's style (system dialogs
   when the setup screen isn't shown) (setup_screen.cpp) */
void setup_message(const char *title, const char *text, int error);
int setup_confirm(const char *title, const char *text);

#endif
