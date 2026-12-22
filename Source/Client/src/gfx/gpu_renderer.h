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
 * (video_init_gpu). The frame is collected as coloured, textured quads
 * (sprites are RGBA textures made from the PNGs in gfx32/, loaded when first
 * drawn), drawn by flip() into a canvas-sized texture, which is then put
 * on the window (the whole-number scale or the largest fit, nearest filter).
 * Not drawn yet: light and colour effects, the shadow, the spell glow and the
 * minimap.
 */
#ifndef OPENMERC_GPU_RENDERER_H
#define OPENMERC_GPU_RENDERER_H

#include <SDL3/SDL.h>
#include <vector>
#include "gfx/render.h"
#include "gfx/gpu_textures.h"
#include "gfx/quad_batch.h"
#include "gfx/spell_pictures.h"
#include "gfx/wind_drift.h"

class GpuRenderer final : public Renderer {
  public:
    int init(int x, int y) override;
    int resize(int w, int h, int integer_scale) override;
    void deinit(void) override;
    void init_sprites(void) override;
    void invalidate_cache(void) override;
    void invalidate_alpha(void) override;
    void sprite_look(int alpha, unsigned int tint) override;
    int isvisible(void) override;
    void flip(void) override;
    void savescreen(void) override;
    void fillrect(int xf, int yf, int xs, int ys, color_t col) override;
    void dimrect(int xf, int yf, int xs, int ys, color_t bg) override;
    void showbox(int xf, int yf, int xs, int ys, color_t col) override;
    void showbar(int xf, int yf, int xs, int ys, color_t col) override;
    void sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h) override;
    void border_rect(Border border, int dx, int dy, int w, int h) override;
    void stone_rect(Stone stone, int dx, int dy, int w, int h) override;
    void tile_sprite(int nr, int sx, int sy, int w, int h, int shade) override;
    void copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff) override;
    void copysprite_lit(int nr, int effect, int xpos, int ypos, int xoff, int yoff,
                        const unsigned char corner[4]) override;
    void copyspritex(int nr, int xpos, int ypos, int effect) override;
    void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale) override;
    void alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff) override;
    bool spell_visuals(void) const override
    {
        return true;
    }
    void spell_visual(int kind, int age16, bool front, int xpos, int ypos, int xoff, int yoff, int body) override;
    void shadow_clear(void) override;
    void shadow(int nr, int xpos, int ypos, int xoff, int yoff) override;
    void show_iso_map(const color_t *src, int px, int py, int sx, int sy, int w, int h, int zoom) override;
    color_t get_avgcol(int nr) override;
    void put_char(int xpos, int ypos, char font, int c) override;
    void gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff) override;
    void puttext(int x, int y, int font, const char *text) override;
    void styled_char(int x, int y, int font, int c, const TextStyle &style) override;
    bool can_zoom() const override
    {
        return true;
    }
    void world_zoom(float zoom, int cx, int cy) override;
    void wind(int direction, int strength) override;
    void reflect(int nr, int effect, int xpos, int ypos, int xoff, int yoff, int wet) override;
    void weather(Weather what, const WeatherGrid &grid, int xoff, int yoff) override;
    bool clips_view(void) override
    {
        return true;
    }
    void view_mask(int xoff, int yoff, int rx, int ry, int rw, int rh) override;
    int width(void) override;
    int height(void) override;
    float cycle_gamma(void) override;
    void log_stats(void) override;
    void init_failure_text(int code, char *buf, int len) override;
    bool smooth(void) override
    {
        return vsync;
    }
    /* the canvas as width() x height() RGB bytes (waits for the GPU: the screen comparison and the screenshot) */
    bool read_canvas(std::vector<unsigned char> &rgb);

  private:
    void rect(int x, int y, int w, int h, color_t col, int alpha);
    void picture_part(const Texture &t, int sx, int sy, int sw, int sh, int x, int y, color_t tint);
    void picture_repeat(const Texture &t, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h, color_t tint);
    void dump_canvas(void);
    void make_canvas(void);

    SDL_Window *window = nullptr;
    SDL_GPUDevice *device = nullptr;
    SDL_GPUGraphicsPipeline *pipeline = nullptr, *pipeline_add = nullptr, *pipeline_sub = nullptr,
                            *pipeline_mul = nullptr;
    SDL_GPUSampler *sampler = nullptr;
    SDL_GPUSampler *sampler_repeat = nullptr; /* the same, the texture repeating */
    SDL_GPUTexture *canvas = nullptr, *white = nullptr;
    SDL_GPUBuffer *vertex_buffer = nullptr;
    SDL_GPUTransferBuffer *transfer = nullptr;
    int canvas_w = 0, canvas_h = 0;
    char error[256] = "";

    GpuTextures textures;
    QuadBatch quads; /* the frame so far */
    SpellPictures spells{quads};

    /* what the next copysprite()s are drawn like */
    int look_alpha_ = 0;                    /* 1..255, 0 = opaque */
    unsigned int look_tint_ = 0;            /* the colour they are multiplied by, 0 = none */
    int reflect_wet_ = 0;                   /* a reflection: the wetness at its tile */
    const unsigned char *lit_now = nullptr; /* a floor tile: the light at its corners */

    /* what the shader is told with every frame */
    float fog_world[2] = {0, 0};       /* the map position of the view's first tile, for the weather's noise */
    float ground_c_[2] = {0, 0};       /* what it adds to a screen pixel (at zoom 1) to get the world pixel */
    float ground_zoom_[3] = {1, 0, 0}; /* the world's zoom and its centre when the weather was drawn */
    WindDrift wind_drift_;             /* the wind as drawn: eased, and the clouds' offset */
    unsigned int wind_ticks_ = 0;      /* when it was last stepped */
    int gamma_level = 5000;

    bool vsync = false; /* the window is paced by the display: the game draws between ticks */
    int frames = 0, dump_at = -1, want_dump = 0;
};

/* starts app().renderer; when that is the GPU renderer and it cannot start (no Vulkan, say), says why on stderr
   and starts app().fallback_renderer (software) instead. 0 = fine, else the failure code, with its text in buf */
int start_renderer(int x, int y, char *buf, int len);

#endif
