/*
 * Sound effects. Backend: sound_win32.c (DirectSound streaming, unchanged
 * from the original client); an SDL2 backend follows in Phase 4.
 */
#ifndef OPENMERC_SOUND_H
#define OPENMERC_SOUND_H

int init_sound(void);                          /* after the game window exists; 0 = ok */
int play_sound(char *file, int vol, int pan);  /* vol: DirectSound hundredths of dB (0 = full), pan: -10000..10000 */

#endif
