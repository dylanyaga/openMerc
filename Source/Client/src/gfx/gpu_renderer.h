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
    void clouds(const unsigned char *cover, const unsigned char *light, const unsigned char *sheltered, int xoff,
                int yoff) override;
    void puddles(const unsigned char *wetness, const unsigned char *light, const unsigned char *sheltered, int xoff,
                 int yoff) override;
    void reflect(int nr, int effect, int xpos, int ypos, int xoff, int yoff, int wet) override;
    void snow(const unsigned char *strength, const unsigned char *light, const unsigned char *sheltered, int xoff,
              int yoff) override;
    void embers(const unsigned char *strength, const unsigned char *light, const unsigned char *sheltered, int xoff,
                int yoff) override;
    void glints(const unsigned char *strength, const unsigned char *light, const unsigned char *sheltered, int xoff,
                int yoff) override;
    void snow_ground(const unsigned char *depth, const unsigned char *light, const unsigned char *sheltered, int xoff,
                     int yoff) override;
    void rain(const unsigned char *strength, const unsigned char *light, const unsigned char *sheltered, int xoff,
              int yoff, bool ground) override;
    void fog(const unsigned char *density, const unsigned char *light, const unsigned char *sheltered, int xoff,
             int yoff) override;
    bool clips_view(void) override
    {
        return true;
    }
    void view_mask(int xoff, int yoff, int rx, int ry, int rw, int rh) override;
    int width(void) override;
    int height(void) override;
    void cycle_gamma(void) override;
    void log_stats(void) override;
    void init_failure_text(int code, char *buf, int len) override;
    bool smooth(void) override
    {
        return vsync;
    }
    /* the canvas as width() x height() RGB bytes (waits for the GPU: the screen comparison and the screenshot) */
    bool read_canvas(std::vector<unsigned char> &rgb);

  private:
    struct Vertex {
        float x, y, u, v;         /* canvas pixels, texture position 0..1 */
        unsigned char r, g, b, a; /* tint, multiplies the texture */
        unsigned int fx;          /* the sprite effect (light level and flags), see sprite.frag */
    };
    struct Batch { /* consecutive quads with one texture */
        SDL_GPUTexture *texture;
        int first, count;
        int mode; /* 0 blended, 1 added, 2 subtracted (the spell glow), 3 multiplied (showbar), 4 blended with the
                 texture repeating (the stone behind the world) */
    };
    struct Sprite {
        SDL_GPUTexture *texture = nullptr;
        int w = 0, h = 0; /* pixels */
        color_t avg = 0;
        bool tried = false;
    };

    const Sprite *sprite(int nr);
    const Sprite *load_sprite(Sprite &sp, const char *path, bool grey = false);
    Sprite font_grey[4]; /* the fonts as shading only (grey), for the text drawn in a chosen colour */
    SDL_GPUTexture *make_texture(int w, int h, SDL_GPUTextureUsageFlags usage);
    void quad(SDL_GPUTexture *tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
              color_t col, int alpha);
    /* what a kind has on top of the circle and sparks (spell_visual); top left of the character's tile sprite in
       rx, ry, t in seconds */
    /* a glowing edge round the character's sprite (drawn behind it), for the tile at xpos, ypos */
    void spell_outline(int body, int xpos, int ypos, int xoff, int yoff, float alpha, color_t inner, color_t outer);
    void spell_extra(int kind, bool front, float rx, float ry, float t, color_t glow, color_t head);
    void rune_circle(float cx, float cy, float angle, float alpha, color_t core, color_t edge);
    void quad_turned(SDL_GPUTexture *tex, float mx, float my, float w, float h, float sin_a, float cos_a, color_t col,
                     int alpha);
    void rect(int x, int y, int w, int h, color_t col, int alpha);
    void sprite_part(const Sprite *sp, int sx, int sy, int sw, int sh, float x, float y, float w, float h,
                     color_t tint);
    void sprite_repeat(const Sprite *sp, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h, color_t tint);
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

    std::vector<Vertex> vertices;
    std::vector<Batch> batches;
    std::vector<Sprite> sprites;
    Sprite borders[5];      /* Border: gfx32/border_top.png, ..., divider.png */
    Sprite iso_map;         /* the minimap's picture, remade every frame it is drawn */
    float zoom_ = 1.0f;     /* the world's scale (world_zoom) about zoom_cx_/zoom_cy_ */
    float zoom_now_ = 1.0f; /* what quad() applies: zoom_, or 1 while text is put on the world */
    float zoom_cx_ = 0, zoom_cy_ = 0;
    float fog_world[2] = {0, 0};       /* the map position of the view's first tile, for the fog's noise */
    Sprite puddle_map;                 /* the ground's wetness per tile */
    int look_alpha_ = 0;               /* sprite_look: alpha 1..255 (0 = opaque) of the sprites being drawn */
    unsigned int look_tint_ = 0;       /* sprite_look: the colour they are multiplied by (0 = none) */
    int reflect_wet_ = 0;              /* a reflection is being drawn (copysprite): the wetness at its tile */
    float ground_c_[2] = {0, 0};       /* what the shader adds to a screen pixel (at zoom 1) to get the world pixel */
    float ground_zoom_[3] = {1, 0, 0}; /* the world zoom and its centre when the weather was drawn */
    WindDrift wind_drift_;             /* the wind as drawn: eased, and the clouds' offset */
    Uint64 wind_ticks_ = 0;            /* when it was last stepped */
    Sprite dust_map;                   /* the diamond dust's strength */
    Sprite ash_map;                    /* the rising embers' strength */
    Sprite snow_map;                   /* the snow's strength */
    Sprite snow_ground_map;            /* how deep the snow lies */
    Sprite rain_map;                   /* the rain's strength */
    Sprite cloud_map;                  /* the same for the clouds' cover */
    void weather_grid(Sprite &map, const unsigned char *density, const unsigned char *light,
                      const unsigned char *sheltered, int xoff, int yoff, unsigned int fx);
    Sprite fog_map;     /* the fog's density per tile of the view, remade every frame it is drawn */
    Sprite stones[2];   /* Stone::Red, Stone::Navy: gfx32/stone_red.png, stone_navy.png */
    bool vsync = false; /* the window is paced by the display: the game draws between ticks */
    int mode_now = 0;
    const unsigned char *lit_now = nullptr; /* the corner light of the sprite being drawn (copysprite_lit) */
    unsigned int fx_now = 0;                /* the effect of the quads being added */
    int gamma_level = 5000;
    int frames = 0, dump_at = -1, want_dump = 0;
};

/* starts app().renderer; when that is the GPU renderer and it cannot start (no Vulkan, say), says why on stderr
   and starts app().fallback_renderer (software) instead. 0 = fine, else the failure code, with its text in buf */
int start_renderer(int x, int y, char *buf, int len);

#endif
