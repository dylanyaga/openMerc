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
 * (platform_sdl.cpp). Declared here so the screen replay can derive from it
 * and replace what it scripts (events, keys, the clock, dialogs).
 */
#ifndef OPENMERC_PLATFORM_SDL_H
#define OPENMERC_PLATFORM_SDL_H

#include <atomic>
#include <stddef.h>
#include <SDL3/SDL.h>
#include "platform/platform.h"

class SdlPlatform : public Platform {
  public:
    ~SdlPlatform() override;

    void *window_create(void) override;
    int video_init(int w, int h) override;
    void video_deinit(void) override;
    void *video_init_gpu(int w, int h) override;
    void present_rect(int *x, int *y, int *w, int *h) override;
    int video_resize(int w, int h, int integer_scale) override;
    void window_pixels(int *w, int *h) override;
    void window_min_size(int w, int h) override;
    void set_fullscreen(int on) override;
    void present(const uint16_t *fb, int w, int h) override;
    int window_visible(void) override;
    int pump_events(void) override;
    int key_down(int vk) override;
    unsigned int ticks_ms(void) override;
    void sleep(int ms) override;
    void set_cursor(int n) override;
    unsigned long long total_ram(void) override;
    int copy_screenshot(const uint16_t *fb, int w, int h) override;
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
    SDL_Renderer *ren = nullptr;
    SDL_Texture *tex = nullptr;

    int game_w = 800, game_h = 600;
    int fullscreen = 0;
    int video_ready = 0;
    int gpu_mode = 0; /* no SDL renderer: the GPU renderer presents */
    int integer = 0;  /* video_resize's integer_scale */

    const uint16_t *last_fb = nullptr; /* repainted when the window is exposed */

    SDL_Cursor *cursors[10] = {};
    int cur_cursor = -1;

    /* the screenshot on the clipboard, offered as PNG and BMP */
    void *clip_png = nullptr, *clip_bmp = nullptr;
    size_t clip_png_len = 0, clip_bmp_len = 0;

    /* the character file dialog's answer (SDL calls back from its own thread) */
    std::atomic<int> dlg_done{0};
    int dlg_chosen = 0;
    char dlg_path[1024] = {};

    void draw(const uint16_t *fb);
    void switch_fullscreen(int on);
    void load_cursors(void);
    void mouse_event(SDL_Event *ev, int state);
    void handle_event(SDL_Event *ev);
    static const void *SDLCALL clip_data(void *self, const char *mime, size_t *size);
    static void SDLCALL clip_cleanup(void *self);
    static void SDLCALL dialog_done(void *self, const char *const *files, int filter);
};

#endif
