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
 * Platform layer: everything the game needs from the OS for its window,
 * display, input and timing. The game draws each frame into an 800x600
 * RGB565 buffer in memory (render.cpp) and hands it to present() once.
 *
 * The OS's side is four interfaces, installed in app() by the program's
 * entry (main_sdl.cpp): Platform (here; SdlPlatform on every OS), Sound
 * (sound.h), Socket (socket.h) and System (system.h, the per-OS services).
 * The game's side is the game_* functions below, which the backend calls.
 *
 * Key codes are Windows virtual-key codes (VK_*) on every platform: the game
 * logic is written against them (e.g. 'p' == VK_F1), so other backends
 * translate their key events to VK codes.
 */
#ifndef OPENMERC_PLATFORM_H
#define OPENMERC_PLATFORM_H

#include <stdint.h>

/* the OS's window, display, input, clock, dialogs and threads; SdlPlatform
   (platform_sdl.h) on every OS, installed as app().platform */
class Platform {
  public:
    virtual ~Platform() = default;

    /* create the (still hidden) game window; returns the backend's handle */
    virtual void *window_create(void) = 0;

    /* show the w x h game window, starting as a normal window (the setup screen);
       the frame is scaled to fit with black bars. 0 = ok */
    virtual int video_init(int w, int h) = 0;
    virtual void video_deinit(void) = 0;
    /* for a renderer that presents by itself (the GPU one): show the window
       like video_init, but without the SDL renderer and texture; returns the
       window (an SDL_Window *) or NULL. Mouse positions are mapped to the
       frame by present_rect() */
    virtual void *video_init_gpu(int w, int h) = 0;
    /* where the frame lies in the window, in window pixels: the largest
       whole-number scale that fits (video_resize's integer_scale) or the
       largest size of the same shape, centred */
    virtual void present_rect(int *x, int *y, int *w, int *h) = 0;
    /* a new frame size: integer_scale = shown at the largest whole-number
       scale that fits (sharp pixels), else stretched with black bars */
    virtual int video_resize(int w, int h, int integer_scale) = 0;
    virtual void window_pixels(int *w, int *h) = 0; /* the window's size in pixels */
    virtual void window_min_size(int w, int h) = 0; /* the smallest window (0, 0: none) */

    /* switch between borderless fullscreen and a window (also Alt+Enter) */
    virtual void set_fullscreen(int on) = 0;

    /* present one finished w x h RGB565 frame */
    virtual void present(const uint16_t *fb, int w, int h) = 0;

    /* 0 while the window is minimised (nothing needs to be drawn) */
    virtual int window_visible(void) = 0;

    /* handle at most one pending window event; returns 1 if one was handled */
    virtual int pump_events(void) = 0;

    /* 1 while the key (VK code) is held down */
    virtual int key_down(int vk) = 0;

    virtual unsigned int ticks_ms(void) = 0;
    virtual void sleep(int ms) = 0;

    /* mouse cursor n (resource cursors 1..9, 0 = none) */
    virtual void set_cursor(int n) = 0;

    /* total physical RAM in bytes */
    virtual unsigned long long total_ram(void) = 0;

    /* put a w x h RGB565 frame on the clipboard as an image; 0 = ok */
    virtual int copy_screenshot(const uint16_t *fb, int w, int h) = 0;

    /* message box; error!=0 shows it as an error */
    virtual void message(const char *title, const char *text, int error) = 0;

    /* yes/no question; returns 1 for yes */
    virtual int confirm(const char *title, const char *text) = 0;

    /* run fn(arg) on a new thread; 0 = ok */
    virtual int thread_start(void (*fn)(void *), void *arg, int stack_size) = 0;

    /* open a web page in the user's browser */
    virtual void open_url(const char *url) = 0;

    /* mutex for data shared with the connect thread */
    virtual void *mutex_create(void) = 0;
    virtual void mutex_lock(void *m) = 0;
    virtual void mutex_unlock(void *m) = 0;

    /* modal file dialog for character files (*.moa); save!=0 for "save as".
       name: in = suggested file name (save), out = chosen path. 1 = chosen */
    virtual int file_dialog(int save, char *name, int len) = 0;
};

/* ---- implemented by the game, called by the backend ---- */

int game_main(char *cmdline);             /* program entry after platform start-up */
void game_key_down(int vk);               /* VK code */
void game_char(int c);                    /* typed character */
void game_mouse(int x, int y, int state); /* game coordinates (0..w-1, 0..h-1), MS_* state */
void game_close_request(void);            /* window close button */
void game_window_resized(void);           /* the window changed size (fullscreen, resized) */
void game_mouse_wheel(int dir);           /* the wheel turned: 1 away from the player (up), -1 towards */

#endif
