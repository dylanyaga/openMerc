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
 * GpuRenderer: the Renderer that draws on the GPU (SDL3's SDL_GPU API,
 * SPIR-V shaders, so Vulkan on every OS), started with -g. It owns the
 * device and presents its own frames; the window comes from the platform
 * (video_init_gpu). The skeleton so far: the device, the swapchain, a cleared
 * frame each flip(); the drawing calls do nothing yet, the sprites come from
 * the PNGs in gfx32/.
 */
#ifndef OPENMERC_GPU_RENDERER_H
#define OPENMERC_GPU_RENDERER_H

#include <SDL3/SDL.h>
#include "gfx/render.h"

class GpuRenderer final : public Renderer {
  public:
    int init(int x, int y) override;
    int resize(int w, int h, int integer_scale) override;
    void deinit(void) override;
    void init_sprites(void) override;
    void invalidate_cache(void) override;
    void invalidate_alpha(void) override;
    int isvisible(void) override;
    void flip(void) override;
    void savescreen(void) override;
    void fillrect(int xf, int yf, int xs, int ys, color_t col) override;
    void dimrect(int xf, int yf, int xs, int ys, color_t bg) override;
    void showbox(int xf, int yf, int xs, int ys, color_t col) override;
    void showbar(int xf, int yf, int xs, int ys, color_t col) override;
    void sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h) override;
    void sprite_rect_navy(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h) override;
    void tile_sprite(int nr, int sx, int sy, int w, int h, int shade) override;
    void copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff) override;
    void copyspritex(int nr, int xpos, int ypos, int effect) override;
    void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale) override;
    void alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff) override;
    void shadow_clear(void) override;
    void shadow(int nr, int xpos, int ypos, int xoff, int yoff) override;
    void show_iso_map(const color_t *src, int px, int py, int sx, int sy, int w, int h, int zoom) override;
    color_t get_avgcol(int nr) override;
    void put_char(int xpos, int ypos, char font, int c) override;
    void gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff) override;
    void puttext(int x, int y, int font, const char *text) override;
    int width(void) override;
    int height(void) override;
    void cycle_gamma(void) override;
    void log_stats(void) override;
    void init_failure_text(int code, char *buf, int len) override;

  private:
    SDL_Window *window = nullptr;
    SDL_GPUDevice *device = nullptr;
    int canvas_w = 0, canvas_h = 0;
    char error[256] = "";
};

#endif
