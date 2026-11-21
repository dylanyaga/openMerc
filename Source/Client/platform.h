/*
 * Platform layer: everything the game needs from the OS for its window,
 * display, input and timing. The game draws each frame into an 800x600
 * RGB565 buffer in memory (dd.c) and hands it to plat_present() once.
 *
 * Backends: platform_win32.c (GDI). An SDL2 backend follows in Phase 4.
 *
 * Key codes are Windows virtual-key codes (VK_*) on every platform: the game
 * logic is written against them (e.g. 'p' == VK_F1), so other backends
 * translate their key events to VK codes.
 */
#ifndef OPENMERC_PLATFORM_H
#define OPENMERC_PLATFORM_H

#include <stdint.h>

/* ---- implemented by the backend ---- */

/* create the (still empty) game window; returns the native handle, which
   the Win32 setup dialog uses as its parent */
void *plat_window_create(void);

/* show the window for play: borderless fullscreen with the w x h frame
   scaled to fit; Alt+Enter toggles a resizable window. 0 = ok */
int  plat_video_init(int w, int h);
void plat_video_deinit(void);

/* present one finished w x h RGB565 frame */
void plat_present(const uint16_t *fb, int w, int h);

/* 0 while the window is minimised (nothing needs to be drawn) */
int  plat_window_visible(void);

/* handle at most one pending window event; returns 1 if one was handled */
int  plat_pump_events(void);

/* 1 while the key (VK code) is held down */
int  plat_key_down(int vk);

unsigned int plat_ticks_ms(void);
void plat_sleep(int ms);

/* mouse cursor n (resource cursors 1..9, 0 = none) */
void plat_set_cursor(int n);

/* total physical RAM in bytes */
unsigned long long plat_total_ram(void);

/* put a w x h RGB565 frame on the clipboard as an image; 0 = ok */
int  plat_copy_screenshot(const uint16_t *fb, int w, int h);

/* ---- implemented by the game, called by the backend ---- */

void game_key_down(int vk);         /* VK code */
void game_char(int c);              /* typed character */
void game_mouse(int x, int y, int state);  /* game coordinates (0..w-1, 0..h-1), MS_* state */
void game_close_request(void);      /* window close button */

#endif
