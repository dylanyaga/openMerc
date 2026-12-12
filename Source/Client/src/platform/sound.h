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
 * Sound effects. SdlSound (sound_sdl.cpp, SDL3 audio streams, replacing the
 * original client's DirectSound code: see the v2-legacy tag), made by
 * make_sdl_sound(); the program's entry installs it as app().sound. The
 * screen replay wraps it to record what is played.
 */
#ifndef OPENMERC_SOUND_H
#define OPENMERC_SOUND_H

#include <memory>

class Sound {
  public:
    virtual ~Sound() = default;

    virtual int init(void) = 0; /* after the game window exists; 0 = ok */
    /* vol: DirectSound hundredths of dB (0 = full), pan: -10000..10000;
       the channel used, -1 when all are busy */
    virtual int play(const char *file, int vol, int pan) = 0;
};

std::unique_ptr<Sound> make_sdl_sound(void);

#endif
