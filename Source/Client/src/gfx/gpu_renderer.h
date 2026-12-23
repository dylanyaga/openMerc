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
 * GpuRenderer: the Renderer, on SDL3's SDL_GPU with SPIR-V shaders, so Vulkan
 * on every OS. It owns the device and presents its own frames; the window
 * comes from the platform. The frame is collected as coloured, textured quads
 * (QuadBatch), drawn by flip() into a texture as big as the canvas, which is
 * then put on the window (the whole-number scale or the largest fit, nearest
 * filter). Its parts: the textures (GpuTextures), the spells' pictures
 * (SpellPictures), the wind as it is drawn (WindDrift).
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
    void sprite_look(int alpha, unsigned int tint) override;
    int isvisible(void) override;
    void flip(void) override;
    void savescreen(void) override;
    void fillrect(int xf, int yf, int xs, int ys, color_t col) override;
    void dimrect(int xf, int yf, int xs, int ys, color_t bg) override;
    void showbox(int xf, int yf, int xs, int ys, color_t col) override;
    void showbar(int xf, int yf, int xs, int ys, color_t col) override;
    void border_rect(Border border, int dx, int dy, int w, int h) override;
    void stone_rect(Stone stone, int dx, int dy, int w, int h) override;
    void tile_sprite(int nr, int w, int h) override;
    void copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff) override;
    void copysprite_lit(int nr, int effect, int xpos, int ypos, int xoff, int yoff,
                        const unsigned char corner[4]) override;
    void copyspritex(int nr, int xpos, int ypos, int effect) override;
    void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale) override;
    void spell_visual(int kind, int age16, bool front, int xpos, int ypos, int xoff, int yoff, int body) override;
    void shadow(int nr, int xpos, int ypos, int xoff, int yoff) override;
    void minimap(const Minimap &map, int x, int y, int w, int h) override;
    color_t get_avgcol(int nr) override;
    void put_char(int xpos, int ypos, char font, int c) override;
    void gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff) override;
    void puttext(int x, int y, int font, const char *text) override;
    void styled_char(int x, int y, int font, int c, const TextStyle &style) override;
    void world_zoom(float zoom, int cx, int cy) override;
    void wind(int direction, int strength) override;
    void reflect(int nr, int effect, int xpos, int ypos, int xoff, int yoff, int wet) override;
    void weather(Weather what, const WeatherGrid &grid, int xoff, int yoff) override;
    void view_mask(int xoff, int yoff, int rx, int ry, int rw, int rh) override;
    int width(void) override;
    int height(void) override;
    float cycle_gamma(void) override;
    void init_failure_text(int code, char *buf, int len) override;
    bool smooth(void) override
    {
        return vsync;
    }
    /* the canvas as width() x height() RGB bytes (waits for the GPU: the screen comparison and the screenshot) */
    bool read_canvas(std::vector<unsigned char> &rgb);

    /* for the measurements (tests/bench/): what the last frame was made of, a wait until the GPU has finished it,
       frames that stay in the canvas (so that no display is waited for), the wind and its clouds as at the start */
    struct Cost {
        size_t draws = 0, vertices = 0;
    };
    const Cost &cost(void) const
    {
        return cost_;
    }
    void wait(void)
    {
        SDL_WaitForGPUIdle(device);
    }
    void present_frames(bool on)
    {
        presented = on;
    }
    void fresh_weather(void)
    {
        wind_drift_ = WindDrift();
        wind_ticks_ = 0;
    }

  private:
    /* one for each way of blending */
    struct Pipelines {
        SDL_GPUGraphicsPipeline *normal = nullptr, *add = nullptr, *subtract = nullptr, *multiply = nullptr;
        SDL_GPUGraphicsPipeline *of(Blend blend) const;
    };

    void rect(int x, int y, int w, int h, color_t col, int alpha);
    void picture_part(const Texture &t, int sx, int sy, int sw, int sh, int x, int y);
    void picture_repeat(const Texture &t, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h);
    void dump_canvas(void);
    void make_canvas(void);
    bool make_pipelines(SDL_GPUGraphicsPipelineCreateInfo pi);
    /* the shaders' uniform block (sprite.frag's Gamma) */
    struct ShaderFrame {
        float gamma, falloff; /* the brightness, and how fast it gets dark with the light levels */
        float time;           /* seconds */
        float world[2], zoom[3], ground[2], cloud[2];
        float slant, lean, force; /* the wind: how rain leans, which way plants are pushed (-1..1), how strong (0..1) */
        float unused;
    };
    static_assert(sizeof(ShaderFrame) == 16 * sizeof(float));

    ShaderFrame shader_frame(void);
    bool upload_vertices(SDL_GPUCommandBuffer *cmd);
    void draw_canvas(SDL_GPUCommandBuffer *cmd);
    void present(SDL_GPUCommandBuffer *cmd);
    void draw_batches(SDL_GPURenderPass *pass, size_t from, size_t to, const Pipelines &by,
                      SDL_GPUTexture *what_stands);

    SDL_Window *window = nullptr;
    SDL_GPUDevice *device = nullptr;
    Pipelines pipelines[2]; /* [1]: those that also write where things stand (stands) */
    SDL_GPUSampler *sampler = nullptr;
    SDL_GPUSampler *sampler_repeat = nullptr; /* the same, the texture repeating */
    SDL_GPUTexture *canvas = nullptr, *white = nullptr;
    /* as big as the canvas: where the thing seen at each pixel stands (red, green: the canvas point of its foot; alpha:
       there is one), written with the world and read by the weather over it, which then lies behind what hides it */
    SDL_GPUTexture *stands = nullptr;
    SDL_GPUBuffer *vertex_buffer = nullptr;
    SDL_GPUTransferBuffer *transfer = nullptr;
    int canvas_w = 0, canvas_h = 0;
    char error[256] = "";

    GpuTextures textures;
    QuadBatch quads; /* the frame so far */

    /* the pictures made in memory last a while: the minimap that was drawn, and each weather's grid */
    struct {
        const Texture *picture = nullptr;
        Minimap of = {};
    } map_;
    static constexpr int GRIDS = 8;
    struct {
        const Texture *picture = nullptr;
        const unsigned char *amount = nullptr; /* the layer it was made of, and its version then */
        unsigned int version = 0;
    } grids_[GRIDS];
    const Texture &grid_picture(int which, const WeatherGrid &grid);

    static constexpr size_t NONE = (size_t)-1;
    size_t over_world = NONE; /* the first batch of the weather that lies over the things of the world */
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
    bool presented = true;
    Cost cost_;
};

#endif
