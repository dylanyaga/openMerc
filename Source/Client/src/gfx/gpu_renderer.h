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
#include "Common/sizes.h"
#include "gfx/render.h"
#include "gfx/fx_bits.h"
#include "gfx/gpu_textures.h"
#include "gfx/quad_batch.h"
#include "gfx/spell_pictures.h"
#include "gfx/wind_drift.h"

class GpuRenderer final : public Renderer {
  public:
    int init(int x, int y) override;
    int resize(int w, int h, int integer_scale) override;
    void deinit(void) override;
    int isvisible(void) override;
    void flip(void) override;
    void savescreen(void) override;
    void fillrect(int xf, int yf, int xs, int ys, color_t col) override;
    void dimrect(int xf, int yf, int xs, int ys, color_t bg) override;
    void showbox(int xf, int yf, int xs, int ys, color_t col) override;
    void showbar(int xf, int yf, int xs, int ys, color_t col) override;
    void border_rect(Border border, int dx, int dy, int w, int h) override;
    void stone_rect(Stone stone, int dx, int dy, int w, int h) override;
    void tile_sprite(int nr) override;
    void icon(int nr, int x, int y, unsigned int effect, int scale) override;
    void minimap(const Minimap &map, int x, int y, int w, int h) override;
    color_t get_avgcol(int nr) override;
    void put_char(int xpos, int ypos, char font, int c) override;
    void puttext(int x, int y, int font, const char *text) override;
    void styled_char(int x, int y, int font, int c, const TextStyle &style) override;
    void begin_world(const WorldView &view) override;
    void end_world(void) override;
    void sprite(const WorldSprite &what, Foot foot) override;
    void floor(int nr, unsigned int effect, Foot foot) override;
    void name(const char *text, Foot foot) override;
    void mark(char what, color_t colour, Foot foot) override;
    void shadow(const Caster &thing, Foot foot, int source) override;
    void shadow_on_wall(const Caster &thing, Foot foot, int source, int wall_x, int wall_y, bool to_x,
                        int high) override;
    void light(const WorldLight &light) override;
    SpriteShape shape(int nr) override;
    void spell(int kind, int age16, bool front, Foot foot, int body) override;
    void reflection(const WorldSprite &what, Foot foot, int wet) override;
    void mirror(const WorldSprite &what, Foot image, const Glass &glass, Foot foot, Foot own) override;
    void wind(int direction, int strength) override;
    void weather(Weather what, const WeatherGrid &grid, Foot first) override;
    void view_mask(Foot first, int x, int y, int w, int h) override;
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
    void rect(int x, int y, int w, int h, color_t col, int alpha);
    void picture_part(const Texture &t, int sx, int sy, int sw, int sh, int x, int y);
    void picture_repeat(const Texture &t, int x, int y, int w, int h);
    void dump_canvas(void);
    void make_canvas(void);
    bool make_pipelines(SDL_GPUGraphicsPipelineCreateInfo pi, SDL_GPUShader *const shaders[PROGRAMS],
                        SDL_GPUShader *falling, SDL_GPUShader *shadow);
    /* the shaders' uniform block (Frame in shaders/common.glsl, where each is explained) */
    struct ShaderFrame {
        float world[2], ground[2], cloud[2], zoom_at[2];
        float zoom, time, gamma, falloff;
        float slant, lean, force, unused;
    };
    static_assert(sizeof(ShaderFrame) == 16 * sizeof(float));

    ShaderFrame shader_frame(void);
    /* what is added to a canvas pixel (at zoom 1) to get the world's pixel */
    void ground_offset(float *x, float *y) const;
    bool room_for(size_t wanted);
    bool fill_indices(void);
    bool to_buffer(SDL_GPUCommandBuffer *cmd, SDL_GPUBuffer *buffer, const void *from, size_t bytes);
    bool upload_vertices(SDL_GPUCommandBuffer *cmd);
    /* what is drawn into: a picture, and as big where the thing seen at each pixel stands (red, green: the point of its
       foot there; alpha: there is one), written with the world and read by the weather over it, which then lies behind
       what hides it */
    struct Scene {
        SDL_GPUTexture *colour = nullptr, *stands = nullptr;
        SDL_GPUTexture *shade = nullptr; /* what the things' shadows leave of the light on the ground */
        int w = 0, h = 0;
        void make(SDL_GPUDevice *device, GpuTextures &textures, int width, int height);
        void release(SDL_GPUDevice *device);
    };

    /* the light on the ground, and where it comes from (shaders/light.frag) */
    struct LightMap {
        SDL_GPUTexture *light = nullptr, *from = nullptr;
    };
    bool make_light(void);
    void draw_light(SDL_GPUCommandBuffer *cmd);
    void shadow_of_thing(const Texture &t, const Caster &thing, SDL_FPoint foot, int n);
    void shadow_of_fence(const Texture &t, const Caster &thing, SDL_FPoint foot, int n, int sides);
    void draw_shadow(const Texture &t, const Caster &thing, SDL_FPoint foot, int n, int fence,
                     const SDL_FPoint (&corner)[4]);
    void draw_sources(SDL_GPUCommandBuffer *cmd, const LightMap &into, int from, int to, bool begin);
    void draw_shade(SDL_GPUCommandBuffer *cmd, const Scene &scene);

    void draw_canvas(SDL_GPUCommandBuffer *cmd);
    void draw_scene(SDL_GPUCommandBuffer *cmd, const Scene &scene, size_t from, size_t to, bool begin,
                    SDL_FColor empty);
    void finish_far(void);
    Foot placed(Foot foot) const;
    void present(SDL_GPUCommandBuffer *cmd);
    void draw_batches(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass, const QuadBatch &of, size_t from, size_t to,
                      bool with_stands, SDL_GPUTexture *what_stands, SDL_GPUTexture *shade);

    SDL_Window *window = nullptr;
    SDL_GPUDevice *device = nullptr;
    SDL_GPUGraphicsPipeline *pipelines[2][PROGRAMS][BLENDS] = {}; /* [1]: those that also write `stands` */
    SDL_GPUSampler *sampler = nullptr, *smooth_sampler = nullptr, *clamp_sampler = nullptr;
    SDL_GPUTexture *noise = nullptr; /* (gfx/noise.h) */
    Scene canvas;
    /* the world when it is shown smaller than it is, drawn as it is: the window's diamond of tiles and a little round it */
    static constexpr int FAR_W = 32 * (TILEX - 2 * VIEW_MARGIN) + 64, FAR_H = 16 * (TILEY - 2 * VIEW_MARGIN) + 64;
    Scene far_;
    /* what is given where a shader could read a texture and there is none: for quads without a picture, and for `stands`
       while the world is drawn */
    const Texture *nothing = nullptr;
    SDL_GPUTexture *nowhere = nullptr;
    SDL_GPUBuffer *vertex_buffer = nullptr;
    SDL_GPUBuffer *index_buffer = nullptr; /* the triangles of every quad there is room for */
    SDL_GPUTransferBuffer *transfer = nullptr;
    size_t room = 0; /* the quads they hold */
    int canvas_w = 0, canvas_h = 0;
    char error[256] = "";

    GpuTextures textures;
    QuadBatch quads; /* the frame so far */
    QuadBatch cast;  /* its shadows: drawn first, into Scene::shade */

    /* the sources as the shaders have them (light.glsl), the sun first */
    struct ShaderLights {
        float at[LIGHTS_MOST][4], colour[LIGHTS_MOST][4];
    };
    ShaderLights lights_ = {};
    int sources_ = 0, still_ = 0; /* how many there are (0 = no light is known), and of them those that stay */
    const Texture *tiles_ = nullptr;
    unsigned int tiles_version_ = 0, light_version_ = 0; /* of the picture of the tiles, of still_map_ */
    LightMap still_map_, all_map_;                       /* without and with the sources that move */
    SDL_GPUGraphicsPipeline *light_pipeline_ = nullptr;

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
    size_t over_world = NONE;              /* the first batch of the weather that lies over the things of the world */
    size_t far_from = NONE, far_to = NONE; /* the batches of the small world */
    WorldView far_view;                    /* how it is shown */
    Foot far_moved = {0, 0};               /* where its own picture has what the canvas has at 0, 0 */
    SpellPictures spells{quads};

    /* what the shader is told with every frame */
    WorldView view_;              /* the world as it was last drawn */
    Foot ground_ = {0, 0};        /* the foot of the window's tile 0, 0 when a weather was drawn */
    WindDrift wind_drift_;        /* the wind as drawn: eased, and the clouds' offset */
    unsigned int wind_ticks_ = 0; /* when it was last stepped */
    int gamma_level = 5000;

    bool vsync = false; /* the window is paced by the display: the game draws between ticks */
    int frames = 0, dump_at = -1, want_dump = 0;
    bool presented = true;
    Cost cost_;
};

#endif
