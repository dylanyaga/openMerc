/*
 * Sound effects. Backend: sound_sdl.cpp (SDL3 audio streams), replacing the
 * original client's DirectSound code (see the v2-legacy tag).
 */
#ifndef OPENMERC_SOUND_H
#define OPENMERC_SOUND_H

/* C linkage: the screen replay wraps play_sound at link time (-Wl,--wrap) */
extern "C" {

int init_sound(void); /* after the game window exists; 0 = ok */
int play_sound(const char *file, int vol,
               int pan); /* vol: DirectSound hundredths of dB (0 = full), pan: -10000..10000 */
}

#endif
