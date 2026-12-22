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
 * The unit tests' Platform: no window, no events, no dialogs; threads never
 * start (the connect thread stays unrun). test_client.cpp's main installs
 * one as app().platform for every case.
 */
#ifndef OPENMERC_NULL_PLATFORM_H
#define OPENMERC_NULL_PLATFORM_H

#include "platform/platform.h"

class NullPlatform : public Platform {
  public:
    void *window_create(void) override
    {
        return nullptr;
    }
    void *video_init(int, int) override
    {
        return nullptr;
    }
    void video_deinit(void) override
    {}
    void frame_size(int, int, int) override
    {}
    void present_rect(int *x, int *y, int *w, int *h) override
    {
        *x = *y = 0;
        *w = 800;
        *h = 600;
    }
    void window_pixels(int *w, int *h) override
    {
        *w = 800;
        *h = 600;
    }
    void window_min_size(int, int) override
    {}
    void set_fullscreen(int) override
    {}
    int window_visible(void) override
    {
        return 0;
    }
    int pump_events(void) override
    {
        return 0;
    }
    int key_down(int) override
    {
        return 0;
    }
    unsigned int ticks_ms(void) override
    {
        return 0;
    }
    void sleep(int) override
    {}
    void set_cursor(int) override
    {}
    void message(const char *, const char *, int) override
    {}
    int confirm(const char *, const char *) override
    {
        return 0;
    }
    int thread_start(void (*)(void *), void *, int) override
    {
        return 0;
    }
    void open_url(const char *) override
    {}
    void *mutex_create(void) override
    {
        return nullptr;
    }
    void mutex_lock(void *) override
    {}
    void mutex_unlock(void *) override
    {}
    int file_dialog(int, char *, int) override
    {
        return 0;
    }
};

#endif
