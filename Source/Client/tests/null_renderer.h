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
    void tile_sprite(int) override
    {}
    void begin_world(const WorldView &) override
    {}
    void end_world(void) override
    {}
    void sprite(const WorldSprite &, Foot) override
    {}
    void floor(int nr, unsigned int effect, Foot foot) override
    {
        sprite({nr, effect}, foot);
    }
    void name(const char *, Foot) override
    {}
    void mark(char, color_t, Foot) override
    {}
    void shadow(const Caster &, Foot, int) override
    {}
    void shadow_on_wall(const Caster &, Foot, int, int, int, bool, int) override
    {}
    void light(const WorldLight &) override
    {}
    SpriteShape shape(int) override
    {
        return {};
    }
    bool on_sprite(int, int, int, int) override
    {
        return false;
    }
    void spell(int, int, bool, Foot, int) override
    {}
    void reflection(const WorldSprite &, Foot, int) override
    {}
    void mirror(const WorldSprite &, Foot, const Glass &, Foot, Foot) override
    {}
    void wind(int, int) override
    {}
    void weather(Weather, const WeatherGrid &, Foot) override
    {}
    void view_mask(Foot, int, int, int, int) override
    {}
    bool smooth(void) override
    {
        return false;
    }
    void icon(int, int, int, unsigned int, int) override
    {}
    void minimap(const Minimap &, int, int, int, int) override
    {}
    color_t get_avgcol(int) override
    {
        return 0;
    }
    void put_char(int, int, char, int) override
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
