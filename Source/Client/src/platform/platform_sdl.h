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
 * SdlPlatform: the Platform (platform.h) on SDL3, for every OS
 * (platform_sdl.cpp). Declared here so the picture tests can derive from it
 * and set the clock.
 */
#ifndef OPENMERC_PLATFORM_SDL_H
#define OPENMERC_PLATFORM_SDL_H

#include <atomic>
#include <stddef.h>
#include <SDL3/SDL.h>
#include "platform/platform.h"

class SdlPlatform : public Platform {
  public:
    void *window_create(void) override;
    void *video_init(int w, int h) override;
    void video_deinit(void) override;
    void frame_size(int w, int h, int integer_scale) override;
    void present_rect(int *x, int *y, int *w, int *h) override;
    void window_pixels(int *w, int *h) override;
    void window_min_size(int w, int h) override;
    void set_fullscreen(int on) override;
    int window_visible(void) override;
    int pump_events(void) override;
    int key_down(int vk) override;
    unsigned int ticks_ms(void) override;
    void sleep(int ms) override;
    void set_cursor(int n) override;
    void message(const char *title, const char *text, int error) override;
    int confirm(const char *title, const char *text) override;
    int thread_start(void (*fn)(void *), void *arg, int stack_size) override;
    void open_url(const char *url) override;
    void *mutex_create(void) override;
    void mutex_lock(void *m) override;
    void mutex_unlock(void *m) override;
    int file_dialog(int save, char *name, int len) override;

  private:
    SDL_Window *win = nullptr;

    int game_w = 800, game_h = 600;
    int fullscreen = 0;
    int video_ready = 0;
    int integer = 0; /* frame_size's integer_scale */

    SDL_Cursor *cursors[10] = {};
    int cur_cursor = -1;

    /* the character file dialog's answer (SDL calls back from its own thread) */
    std::atomic<int> dlg_done{0};
    int dlg_chosen = 0;
    char dlg_path[1024] = {};

    void switch_fullscreen(int on);
    void load_cursors(void);
    void mouse_event(SDL_Event *ev, int state);
    void handle_event(SDL_Event *ev);
    static void SDLCALL dialog_done(void *self, const char *const *files, int filter);
};

#endif
