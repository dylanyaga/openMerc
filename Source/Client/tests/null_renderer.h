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
 * The unit tests' Renderer: draws nothing. test_client.cpp's main installs
 * one as app().renderer for every case.
 */
#ifndef OPENMERC_NULL_RENDERER_H
#define OPENMERC_NULL_RENDERER_H

#include <stdio.h>
#include "gfx/render.h"

class NullRenderer : public Renderer {
  public:
    int init(int, int) override
    {
        return 0;
    }
    int resize(int, int, int) override
    {
        return 0;
    }
    void deinit(void) override
    {}
    int isvisible(void) override
    {
        return 0;
    }
    void flip(void) override
    {}
    void savescreen(void) override
    {}
    void fillrect(int, int, int, int, color_t) override
    {}
    void dimrect(int, int, int, int, color_t) override
    {}
    void showbox(int, int, int, int, color_t) override
    {}
    void showbar(int, int, int, int, color_t) override
    {}
    void border_rect(Border, int, int, int, int) override
    {}
    void stone_rect(Stone, int, int, int, int) override
    {}
    void tile_sprite(int, int, int) override
    {}
    void world_zoom(float, int, int) override
    {}
    void copysprite(int, int, int, int, int, int) override
    {}
    /* (a double that keeps the sprites need not know the light) */
    void copysprite_lit(int nr, int effect, int x, int y, int xoff, int yoff, const unsigned char[4]) override
    {
        copysprite(nr, effect, x, y, xoff, yoff);
    }
    void sprite_look(int, unsigned int) override
    {}
    void spell_visual(int, int, bool, int, int, int, int, int) override
    {}
    void reflect(int, int, int, int, int, int, int) override
    {}
    void wind(int, int) override
    {}
    void weather(Weather, const WeatherGrid &, int, int) override
    {}
    void view_mask(int, int, int, int, int, int) override
    {}
    bool smooth(void) override
    {
        return false;
    }
    void copyspritex(int, int, int, int) override
    {}
    void copyspritex_scaled(int, int, int, int, int) override
    {}
    void shadow(int, int, int, int, int) override
    {}
    void show_iso_map(const color_t *, int, int, int, int, int, int, int) override
    {}
    color_t get_avgcol(int) override
    {
        return 0;
    }
    void put_char(int, int, char, int) override
    {}
    void gputtext(int, int, int, const char *, int, int) override
    {}
    void puttext(int, int, int, const char *) override
    {}
    void styled_char(int, int, int, int, const TextStyle &) override
    {}
    int width(void) override
    {
        return 800;
    }
    int height(void) override
    {
        return 600;
    }
    float cycle_gamma(void) override
    {
        return 1.0f;
    }
    void init_failure_text(int, char *buf, int len) override
    {
        snprintf(buf, len, "NullRenderer");
    }
};

#endif
