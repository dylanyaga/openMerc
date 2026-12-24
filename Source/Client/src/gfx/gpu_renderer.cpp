/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include "app/app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/platform.h"
#include "core/common.h" /* SPR_EMPTY */
#include "gfx/gpu_renderer.h"
#include "game/layout.h" /* ui_iso_tile */
#include "gfx/fx_bits.h"
#include "gfx/noise.h"
#include "gfx/shaders/sprite_shaders.h"

static SDL_GPUShader *make_shader(SDL_GPUDevice *dev, SDL_GPUShaderStage stage, const unsigned char *code, size_t size,
                                  int samplers, int uniforms)
{
    SDL_GPUShaderCreateInfo info = {};

    info.code = code;
    info.code_size = size;
    info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage = stage;
    info.num_samplers = (Uint32)samplers;
    info.num_uniform_buffers = (Uint32)uniforms;
    return SDL_CreateGPUShader(dev, &info);
}

/* what everything is drawn into and read from; half floats for where things stand: every card can draw into both,
   blend them and read them */
static constexpr SDL_GPUTextureFormat STANDS_FORMAT = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;

/* the pictures a fragment shader can read: its own, stands, noise, and four of the light */
static constexpr int SAMPLERS = 7;
static constexpr SDL_GPUTextureFormat SHADE_FORMAT = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;

void GpuRenderer::Scene::make(SDL_GPUDevice *dev, GpuTextures &from, int new_w, int new_h)
{
    release(dev);
    w = new_w;
    h = new_h;
    colour = from.make_target(w, h);
    stands = from.make_target(w, h, STANDS_FORMAT);
    shade = from.make_target(w, h, SHADE_FORMAT);
}

void GpuRenderer::Scene::release(SDL_GPUDevice *dev)
{
    SDL_ReleaseGPUTexture(dev, colour);
    SDL_ReleaseGPUTexture(dev, stands);
    SDL_ReleaseGPUTexture(dev, shade);
    *this = Scene();
}

void GpuRenderer::make_canvas(void)
{
    canvas.make(device, textures, canvas_w, canvas_h);
    quads.canvas_w = cast.canvas_w = (float)canvas_w;
    quads.canvas_h = cast.canvas_h = (float)canvas_h;
}

/* how each way of blending mixes what is drawn (src) with what is there (dst); only Normal changes the canvas's alpha */
static SDL_GPUColorTargetBlendState blending(Blend how)
{
    SDL_GPUColorTargetBlendState b = {};

    b.enable_blend = true;
    b.color_blend_op = b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    b.src_color_blendfactor = b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    switch (how) {
    case Blend::Normal: /* straight alpha */
        b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        break;
    case Blend::Add:
        break;
    case Blend::Subtract:
        b.color_blend_op = SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
        break;
    case Blend::Multiply:
        b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_COLOR;
        break;
    case Blend::Darker:
        b.color_blend_op = SDL_GPU_BLENDOP_MIN;
        break;
    case Blend::Over:
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        break;
    }
    return b;
}

/* one for each shader and way of blending, drawing into the canvas alone and into `stands` too */
bool GpuRenderer::make_pipelines(SDL_GPUGraphicsPipelineCreateInfo pi, SDL_GPUShader *const shaders[PROGRAMS],
                                 SDL_GPUShader *falling, SDL_GPUShader *shadow)
{
    const SDL_GPUVertexInputState quads_corners = pi.vertex_input_state;
    SDL_GPUShader *const quads_shader = pi.vertex_shader;
    SDL_GPUColorTargetDescription target[2] = {};

    pi.target_info.color_target_descriptions = target;
    target[0].format = GpuTextures::FORMAT;
    target[1].format = STANDS_FORMAT;
    for (int with_stands = 0; with_stands < 2; with_stands++) {
        pi.target_info.num_color_targets = with_stands ? 2 : 1;
        for (int program = 0; program < PROGRAMS; program++) {
            const bool own_corners = (Program)program == Program::Falling;

            pi.fragment_shader = shaders[program];
            pi.vertex_shader = own_corners ? falling
                               : (Program)program == Program::Shadows || (Program)program == Program::WallShadows
                                       ? shadow
                                       : quads_shader;
            pi.vertex_input_state = own_corners ? SDL_GPUVertexInputState{} : quads_corners;
            target[0].format = (Program)program == Program::Shadows ? SHADE_FORMAT : GpuTextures::FORMAT;
            for (int blend = 0; blend < BLENDS; blend++) {
                target[0].blend_state = blending((Blend)blend);
                /* the last thing drawn that is not see-through there (the shader's alpha is 0 or 1); light stands
                   nowhere */
                target[1].blend_state = blending(Blend::Normal);
                target[1].blend_state.enable_color_write_mask = (Blend)blend != Blend::Normal;
                pipelines[with_stands][program][blend] = SDL_CreateGPUGraphicsPipeline(device, &pi);
                if (!pipelines[with_stands][program][blend]) {
                    return false;
                }
            }
        }
    }
    return true;
}

int GpuRenderer::init(int x, int y)
{
    SDL_GPUGraphicsPipelineCreateInfo pi = {};
    SDL_GPUVertexBufferDescription vb = {};
    SDL_GPUVertexAttribute attr[6] = {};
    SDL_GPUSamplerCreateInfo si = {};

    canvas_w = x;
    canvas_h = y;
    if (getenv("OPENMERC_GPU_DUMP")) {
        dump_at = atoi(getenv("OPENMERC_GPU_DUMP"));
    }

    window = (SDL_Window *)app().platform->video_init(x, y);
    if (!window) {
        snprintf(error, sizeof(error), "could not create the game window");
        return -2;
    }
    /* SPIR-V only: Vulkan, on Linux, Windows and under Wine. The picture tests have SDL (and Vulkan's validation, where
       it is installed) check every call */
    device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, getenv("OPENMERC_GPU_DEBUG") != NULL, NULL);
    if (!device) {
        snprintf(error, sizeof(error), "no GPU device: %s", SDL_GetError());
        return -3;
    }
    if (!SDL_ClaimWindowForGPUDevice(device, window)) {
        snprintf(error, sizeof(error), "the window cannot be drawn on by the GPU: %s", SDL_GetError());
        return -4;
    }
    textures.open(device);
    /* the display paces the frames (vsync, always there); the game draws extra frames between its ticks */
    vsync = SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_VSYNC);

    SDL_GPUShader *const vs =
            make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, sprite_vert_spv, sizeof(sprite_vert_spv), 0, 1);
    auto fragment = [&](const unsigned char *code, size_t size) {
        return make_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, code, size, SAMPLERS, 2);
    };
    SDL_GPUShader *const programs[PROGRAMS] = {
            /* in the order of enum class Program */
            fragment(sprite_frag_spv, sizeof(sprite_frag_spv)), fragment(weather_frag_spv, sizeof(weather_frag_spv)),
            fragment(spells_frag_spv, sizeof(spells_frag_spv)), fragment(shadow_frag_spv, sizeof(shadow_frag_spv)),
            fragment(shadow_frag_spv, sizeof(shadow_frag_spv)), fragment(falling_frag_spv, sizeof(falling_frag_spv))};
    SDL_GPUShader *const falling =
            make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, falling_vert_spv, sizeof(falling_vert_spv), 1, 3);

    SDL_GPUShader *const shadow =
            make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, shadow_vert_spv, sizeof(shadow_vert_spv), 0, 1);

    if (!vs || !falling || !shadow || std::count(std::begin(programs), std::end(programs), nullptr)) {
        snprintf(error, sizeof(error), "the shaders were refused: %s", SDL_GetError());
        return -5;
    }
    vb.slot = 0;
    vb.pitch = sizeof(QuadBatch::Vertex);
    vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    static constexpr struct {
        SDL_GPUVertexElementFormat format;
        size_t offset;
    } members[] = {/* by location in sprite.vert */
                   {SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(QuadBatch::Vertex, x)},
                   {SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(QuadBatch::Vertex, u)},
                   {SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(QuadBatch::Vertex, r)},
                   {SDL_GPU_VERTEXELEMENTFORMAT_UINT, offsetof(QuadBatch::Vertex, fx)},
                   {SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(QuadBatch::Vertex, stand_x)},
                   {SDL_GPU_VERTEXELEMENTFORMAT_INT, offsetof(QuadBatch::Vertex, layer)}};
    for (Uint32 n = 0; n < 6; n++) {
        attr[n].location = n;
        attr[n].format = members[n].format;
        attr[n].offset = (Uint32)members[n].offset;
    }
    pi.vertex_shader = vs;
    pi.vertex_input_state.vertex_buffer_descriptions = &vb;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = attr;
    pi.vertex_input_state.num_vertex_attributes = 6;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    const bool made = make_pipelines(pi, programs, falling, shadow) && make_light();
    SDL_ReleaseGPUShader(device, vs);
    SDL_ReleaseGPUShader(device, falling);
    SDL_ReleaseGPUShader(device, shadow);
    for (SDL_GPUShader *shader : programs) {
        SDL_ReleaseGPUShader(device, shader);
    }
    if (!made) {
        snprintf(error, sizeof(error), "the pipeline was refused: %s", SDL_GetError());
        return -6;
    }

    /* sharp pixels, and a picture repeats past its edges */
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_NEAREST;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sampler = SDL_CreateGPUSampler(device, &si);
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR; /* (the noise) */
    smooth_sampler = SDL_CreateGPUSampler(device, &si);
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    clamp_sampler = SDL_CreateGPUSampler(device, &si);
    noise = textures.grey(NOISE_UNITS * NOISE_STEPS, NOISE_UNITS * NOISE_STEPS, noise_picture().data());

    const unsigned char empty_pixel[4] = {};
    nothing = &textures.made("nothing", 1, 1, empty_pixel);
    nowhere = textures.make_target(1, 1, STANDS_FORMAT);
    if (!sampler || !smooth_sampler || !noise || !nothing->gpu || !nowhere || !room_for(1 << 14)) {
        snprintf(error, sizeof(error), "GPU resources: %s", SDL_GetError());
        return -7;
    }
    make_canvas();
    if (!canvas.colour || !canvas.stands) {
        snprintf(error, sizeof(error), "the canvas texture: %s", SDL_GetError());
        return -8;
    }
    return 0;
}

int GpuRenderer::resize(int w, int h, int integer_scale)
{
    if (w != canvas_w || h != canvas_h) {
        canvas_w = w;
        canvas_h = h;
        make_canvas();
    }
    app().platform->frame_size(w, h, integer_scale);
    return 0;
}

void GpuRenderer::deinit(void)
{
    if (device) {
        SDL_WaitForGPUIdle(device);
        textures.close();
        canvas.release(device);
        far_.release(device);
        for (LightMap *map : {&still_map_, &all_map_}) {
            SDL_ReleaseGPUTexture(device, map->light);
            SDL_ReleaseGPUTexture(device, map->from);
            *map = LightMap();
        }
        SDL_ReleaseGPUGraphicsPipeline(device, light_pipeline_);
        light_pipeline_ = nullptr;
        tiles_ = nullptr;
        light_version_ = 0;
        SDL_ReleaseGPUTexture(device, nowhere);
        SDL_ReleaseGPUTransferBuffer(device, transfer);
        SDL_ReleaseGPUBuffer(device, vertex_buffer);
        SDL_ReleaseGPUBuffer(device, index_buffer);
        SDL_ReleaseGPUSampler(device, sampler);
        SDL_ReleaseGPUSampler(device, smooth_sampler);
        SDL_ReleaseGPUSampler(device, clamp_sampler);
        for (auto &programs : pipelines) {
            for (auto &blends : programs) {
                for (SDL_GPUGraphicsPipeline *&p : blends) {
                    SDL_ReleaseGPUGraphicsPipeline(device, p);
                    p = nullptr;
                }
            }
        }
        if (window) {
            SDL_ReleaseWindowFromGPUDevice(device, window);
        }
        SDL_DestroyGPUDevice(device);
        device = nullptr;
    }
    nowhere = nullptr;
    nothing = nullptr;
    transfer = nullptr;
    vertex_buffer = index_buffer = nullptr;
    sampler = smooth_sampler = clamp_sampler = nullptr;
    noise = nullptr;
    room = 0;
    window = nullptr;
    app().platform->video_deinit();
}

int GpuRenderer::isvisible(void)
{
    return app().platform->window_visible();
}

/* ---- sprites ---- */

color_t GpuRenderer::get_avgcol(int nr)
{
    if (nr == SPR_EMPTY) { /* the unseen floor has no colour: the minimap's floors are only set where nothing is yet,
                              so a colour here would block the real floor */
        return 0;
    }
    return textures.sprite(nr).average;
}

/* the world on the canvas, larger or as it is. When it is smaller it is drawn as it is into a picture of its own, which
   then goes onto the canvas with every four pixels as one: leaving out pixels makes ragged pictures, and making every
   sprite smaller by itself leaves seams between the floors */
void GpuRenderer::begin_world(const WorldView &view)
{
    view_ = view;
    if (view.zoom < 1.0f) {
        if (!far_.colour) {
            far_.make(device, textures, FAR_W, FAR_H);
        }
        if (far_.colour && far_.stands) {
            far_view = view;
            far_from = quads.cut();
            far_moved = {FAR_W / 2 - view.zoom_x, FAR_H / 2 - view.zoom_y};
            view_ = {1.0f, 0, 0, view.map_x, view.map_y, view.first};
            quads.canvas_w = cast.canvas_w = (float)FAR_W;
            quads.canvas_h = cast.canvas_h = (float)FAR_H;
        }
    }
    for (QuadBatch *b : {&quads, &cast}) {
        b->zoom = view_.zoom;
        b->zoom_x = (float)view_.zoom_x;
        b->zoom_y = (float)view_.zoom_y;
    }
    ground_ = placed(view.first);
}

/* the small world is complete: its picture onto the canvas, where the rest of the world's items go */
void GpuRenderer::finish_far(void)
{
    if (far_from == NONE || far_to != NONE) {
        return;
    }
    const float zoom = far_view.zoom, w = (float)FAR_W * zoom, h = (float)FAR_H * zoom;

    far_to = quads.cut();
    far_moved = {0, 0};
    quads.canvas_w = cast.canvas_w = (float)canvas_w;
    quads.canvas_h = cast.canvas_h = (float)canvas_h;
    quads.blend = Blend::Over;
    quads.quad({far_.colour, 0, FAR_W, FAR_H}, (float)far_view.zoom_x - w / 2, (float)far_view.zoom_y - h / 2, w, h, 0,
               0, 1, 1, 0xFFFFFF, 255);
    quads.blend = Blend::Normal;
    quads.zoom = zoom;
    quads.zoom_x = (float)far_view.zoom_x;
    quads.zoom_y = (float)far_view.zoom_y;
}

/* where something stands in the picture it is drawn into */
Foot GpuRenderer::placed(Foot foot) const
{
    return {foot.x + far_moved.x, foot.y + far_moved.y};
}

void GpuRenderer::end_world(void)
{
    finish_far();
    quads.zoom = 1.0f;
}

void GpuRenderer::rect(int x, int y, int w, int h, color_t col, int alpha)
{
    if (w > 0 && h > 0) {
        quads.quad(PLAIN_COLOUR, (float)x, (float)y, (float)w, (float)h, 0, 0, 1, 1, col, alpha);
    }
}

/* the part sx, sy, sw, sh (pixels) of a picture at x, y */
void GpuRenderer::picture_part(const Texture &t, int sx, int sy, int sw, int sh, int x, int y)
{
    const float w = (float)t.w, h = (float)t.h;

    if (t.gpu && sw > 0 && sh > 0) {
        quads.quad(t, (float)x, (float)y, (float)sw, (float)sh, (float)sx / w, (float)sy / h, (float)(sx + sw) / w,
                   (float)(sy + sh) / h, 0xFFFFFF, 255);
    }
}

/* the picture repeated over the box from its upper left corner, the last repeats cut off */
void GpuRenderer::picture_repeat(const Texture &t, int x, int y, int w, int h)
{
    if (t.gpu && w > 0 && h > 0) {
        quads.quad(t, (float)x, (float)y, (float)w, (float)h, 0, 0, (float)w / (float)t.w, (float)h / (float)t.h,
                   0xFFFFFF, 255);
    }
}

void GpuRenderer::fillrect(int xf, int yf, int xs, int ys, color_t col)
{
    rect(xf, yf, xs, ys, col, 255);
}

void GpuRenderer::dimrect(int xf, int yf, int xs, int ys, color_t col)
{
    rect(xf, yf, xs, ys, col, 128); /* halfway to the colour (what is already that colour stays) */
}

void GpuRenderer::showbox(int xf, int yf, int xs, int ys, color_t col)
{
    rect(xf, yf, xs + 1, 1, col, 255);
    rect(xf, yf + ys, xs + 1, 1, col, 255);
    rect(xf, yf, 1, ys + 1, col, 255);
    rect(xf + xs, yf, 1, ys + 1, col, 255);
}

void GpuRenderer::showbar(int xf, int yf, int xs, int ys, color_t col)
{
    /* a third of what is there plus a third of the colour: multiply by 1/3, then add the colour / 3 */
    const int r = (col >> 16) & 255, g = (col >> 8) & 255, b = col & 255;

    quads.blend = Blend::Multiply;
    rect(xf, yf, xs, ys, rgb(85, 85, 85), 255);
    quads.blend = Blend::Add;
    rect(xf, yf, xs, ys, rgb(r / 3, g / 3, b / 3), 255);
    quads.blend = Blend::Normal;
}

/* the interface's lines and stone are pictures of their own: one repeat each */
void GpuRenderer::border_rect(Border border, int dx, int dy, int w, int h)
{
    static const char *const name[] = {"border_top", "border_bottom", "border_left", "border_right", "divider"};
    picture_repeat(textures.named(name[(int)border]), dx, dy, w, h);
}

static const char *stone_name(Stone stone)
{
    return stone == Stone::Navy ? "stone_navy" : "stone_red";
}

void GpuRenderer::stone_rect(Stone stone, int dx, int dy, int w, int h)
{
    picture_repeat(textures.named(stone_name(stone)), dx, dy, w, h);
}

void GpuRenderer::tile_sprite(int nr)
{
    picture_repeat(textures.sprite(nr), 0, 0, canvas_w, canvas_h);
}

/* where a picture standing there has its upper left corner: its middle column of whole tiles over the foot */
static Foot corner_of(const Texture &t, Foot foot)
{
    return {foot.x - t.w / 32 * 16, foot.y - t.h / 32 * 32};
}

void GpuRenderer::sprite(const WorldSprite &what, Foot where)
{
    const Foot foot = placed(where);
    const Texture &t = textures.sprite(what.nr);

    if (!t.gpu) {
        return;
    }
    const Foot at = corner_of(t, foot);

    quads.fx = what.effect;
    if ((what.effect & FX_LIGHTED) && what.block) {
        quads.fx |= FX_BLOCK | (unsigned)min(63, what.block) << FX_BLOCK_HEIGHT_AT;
    }
    quads.stand_x = (float)foot.x;
    quads.stand_y = (float)foot.y;
    quads.quad(t, (float)(at.x + what.shift_x), (float)(at.y + what.shift_y), (float)t.w, (float)t.h, 0, 0, 1, 1,
               what.tint ? what.tint : 0xFFFFFF, what.alpha ? what.alpha : 255);
    quads.stand_x = quads.stand_y = QuadBatch::NOWHERE;
    quads.fx = 0;
}

/* (it lies, it does not stand: it leaves no foot for the weather) */
void GpuRenderer::floor(int nr, unsigned int effect, Foot where)
{
    const Foot foot = placed(where);
    const Texture &t = textures.sprite(nr);

    if (!t.gpu) {
        return;
    }
    const Foot at = corner_of(t, foot);

    quads.fx = effect | FX_FLOOR;
    quads.quad(t, (float)at.x, (float)at.y, (float)t.w, (float)t.h, 0, 0, 1, 1, 0xFFFFFF, 255);
    quads.fx = 0;
}

/* the sprite upside down below its own lower edge, a little squashed */
void GpuRenderer::reflection(const WorldSprite &what, Foot where, int wet)
{
    const Foot foot = placed(where);
    const Texture &t = textures.sprite(what.nr);

    if (!t.gpu) {
        return;
    }
    const Foot at = corner_of(t, foot);

    quads.fx = what.effect | FX_REFLECTION;
    quads.stand_x = (float)foot.x, quads.stand_y = (float)foot.y; /* (its light is that of the place) */
    quads.quad(t, (float)at.x, (float)(at.y + t.h), (float)t.w, (float)t.h * 0.85f, 0, 1, 1, 0, 0xFFFFFF,
               max(1, min(255, wet)));
    quads.stand_x = quads.stand_y = QuadBatch::NOWHERE;
    quads.fx = 0;
}

void GpuRenderer::mirror(const WorldSprite &what, Foot image, const Glass &glass, Foot foot, Foot own)
{
    const Texture &t = textures.sprite(what.nr), &frame = textures.sprite(glass.sprite);

    if (!t.gpu || !frame.gpu) {
        return;
    }
    const Foot in = corner_of(t, placed(image)), at = corner_of(frame, placed(foot)), stands = placed(own);

    quads.fx = what.effect | FX_MIRRORED;
    quads.stand_x = (float)stands.x, quads.stand_y = (float)stands.y;
    for (int k = 0; k < glass.count; k++) {
        const GlassColumn &c = glass.columns[k];
        const float x = (float)(at.x + what.shift_x + glass.left + k), y = (float)(at.y + what.shift_y + c.top);
        const float h = (float)(c.bottom + 1 - c.top);
        const float u = 1.0f - (x - (float)in.x) / (float)t.w, v = (y - (float)in.y) / (float)t.h;

        quads.quad(t, x, y, 1, h, u, v, u - 1.0f / (float)t.w, v + h / (float)t.h, what.tint ? what.tint : 0xFFFFFF,
                   215);
    }
    quads.stand_x = quads.stand_y = QuadBatch::NOWHERE;
    quads.fx = 0;
}

void GpuRenderer::icon(int nr, int x, int y, unsigned int effect, int scale)
{
    const Texture &t = textures.sprite(nr);

    if (t.gpu) {
        quads.fx = effect;
        quads.quad(t, (float)x, (float)y, (float)(t.w * scale), (float)(t.h * scale), 0, 0, 1, 1, 0xFFFFFF, 255);
        quads.fx = 0;
    }
}

/* the fonts (sprites 700..703): glyph c is 6 x 9 pixels at (c * 6, 1) */
void GpuRenderer::put_char(int xpos, int ypos, char font, int c)
{
    if (c < 32 || c > 127 || font < 0 || font > 3) {
        return;
    }
    picture_part(textures.sprite(700 + font), (c - 32) * 6, 1, 6, 9, xpos, ypos);
}

/* the fonts again, in a style: a quad of the glyph, as big as asked, tinted and made see-through */
void GpuRenderer::styled_char(int xpos, int ypos, int font, int c, const TextStyle &style)
{
    const int scale = max(1, min(style.scale, 8)), alpha = max(0, min(255, style.alpha));

    if (c < 32 || c > 127 || font < 0 || font > 3 || !alpha) {
        return;
    }
    const bool own = style.color == COL_FONT;
    const Texture &t = own ? textures.sprite(700 + font) : textures.grey_font(font);

    if (t.gpu) {
        const float left = (float)((c - 32) * 6), w = (float)t.w, h = (float)t.h;

        quads.quad(t, (float)xpos, (float)ypos, (float)(6 * scale), (float)(9 * scale), left / w, 1.0f / h,
                   (float)((c - 32) * 6 + 6) / w, 10.0f / h, own ? 0xFFFFFF : style.color, alpha);
    }
}

/* a name over a character: it stays where it belongs when the world is zoomed, but is not scaled */
void GpuRenderer::name(const char *text, Foot foot)
{
    finish_far();

    const float zoom = quads.zoom;
    float x = (float)foot.x, y = (float)(foot.y - 64);

    quads.zoomed(&x, &y);
    quads.zoom = 1.0f;
    puttext((int)std::lround(x) - (int)strlen(text) * 6 / 2, (int)std::lround(y), 1, text);
    quads.zoom = zoom;
}

/* over the name; the picture is grey with a dark edge and takes the colour */
void GpuRenderer::mark(char what, color_t colour, Foot foot)
{
    finish_far();

    const float zoom = quads.zoom;
    const Texture &t = textures.named(what == '?' ? "mark_answer" : "mark_offer");
    float x = (float)foot.x, y = (float)(foot.y - 64);

    quads.zoomed(&x, &y);
    quads.zoom = 1.0f;
    if (t.gpu) {
        quads.quad(t, (float)(std::lround(x) - t.w / 2), (float)(std::lround(y) - t.h), (float)t.w, (float)t.h, 0, 0, 1,
                   1, colour, 255);
    }
    quads.zoom = zoom;
}

void GpuRenderer::puttext(int x, int y, int font, const char *text)
{
    while (*text) {
        put_char(x, y, (char)font, *text);
        text++;
        x += 6;
    }
}

/* ---- the frame ---- */

/* the buffers hold so many quads at least: they grow as frames do, never past QuadBatch::MOST */
bool GpuRenderer::room_for(size_t wanted)
{
    SDL_GPUBufferCreateInfo bi = {};
    SDL_GPUTransferBufferCreateInfo ti = {};

    if (wanted <= room) {
        return true;
    }
    for (room = max(room, (size_t)1 << 14); room < wanted;) {
        room *= 2;
    }
    SDL_ReleaseGPUBuffer(device, vertex_buffer);
    SDL_ReleaseGPUBuffer(device, index_buffer);
    SDL_ReleaseGPUTransferBuffer(device, transfer);
    bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    bi.size = ti.size = (Uint32)(room * 4 * sizeof(QuadBatch::Vertex));
    vertex_buffer = SDL_CreateGPUBuffer(device, &bi);
    transfer = SDL_CreateGPUTransferBuffer(device, &ti);
    bi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    bi.size = (Uint32)(room * 6 * sizeof(Uint32));
    index_buffer = SDL_CreateGPUBuffer(device, &bi);
    if (!vertex_buffer || !index_buffer || !transfer || !fill_indices()) {
        room = 0;
    }
    return room > 0;
}

/* which corners make the triangles of each quad there is room for: the same in every frame */
bool GpuRenderer::fill_indices(void)
{
    std::vector<Uint32> indices;

    indices.reserve(room * 6);
    for (size_t quad = 0; quad < room; quad++) {
        for (const int corner : QuadBatch::TRIANGLES) {
            indices.push_back((Uint32)(quad * 4) + (Uint32)corner);
        }
    }
    SDL_GPUCommandBuffer *const cmd = SDL_AcquireGPUCommandBuffer(device);

    if (!cmd) {
        return false;
    }
    const bool done = to_buffer(cmd, index_buffer, indices.data(), indices.size() * sizeof(Uint32));

    return SDL_SubmitGPUCommandBuffer(cmd) && done;
}

/* bytes into a buffer, through `transfer`, which has room for them */
bool GpuRenderer::to_buffer(SDL_GPUCommandBuffer *cmd, SDL_GPUBuffer *buffer, const void *from, size_t bytes)
{
    SDL_GPUTransferBufferLocation src = {};
    SDL_GPUBufferRegion dst = {};
    void *const map = SDL_MapGPUTransferBuffer(device, transfer, true);

    if (!map) {
        return false;
    }
    memcpy(map, from, bytes);
    SDL_UnmapGPUTransferBuffer(device, transfer);
    src.transfer_buffer = transfer;
    dst.buffer = buffer;
    dst.size = (Uint32)bytes;
    SDL_GPUCopyPass *const pass = SDL_BeginGPUCopyPass(cmd);
    SDL_UploadToGPUBuffer(pass, &src, &dst, true);
    SDL_EndGPUCopyPass(pass);
    return true;
}

/* the frame's corners to the GPU; false: it takes none */
bool GpuRenderer::upload_vertices(SDL_GPUCommandBuffer *cmd)
{
    static_assert(sizeof(QuadBatch::Vertex) % 4 == 0);
    std::vector<QuadBatch::Vertex> &vertices = quads.add(cast); /* the shadows after the picture */

    return vertices.empty() ||
           (room_for(vertices.size() / 4) &&
            to_buffer(cmd, vertex_buffer, vertices.data(), vertices.size() * sizeof(QuadBatch::Vertex)));
}

void GpuRenderer::draw_batches(SDL_GPUCommandBuffer *cmd, SDL_GPURenderPass *pass, const QuadBatch &of, size_t from,
                               size_t to, bool with_stands, SDL_GPUTexture *what_stands, SDL_GPUTexture *shade)
{
    const SDL_GPUBufferBinding bind = {vertex_buffer, 0}, by = {index_buffer, 0};
    const SDL_GPUGraphicsPipeline *bound = nullptr;
    const LightMap &map = still_ < sources_ ? all_map_ : still_map_;

    SDL_BindGPUVertexBuffers(pass, 0, &bind, 1);
    SDL_BindGPUIndexBuffer(pass, &by, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    for (size_t i = from; i < to; i++) {
        const QuadBatch::Batch &b = of.batches()[i];
        const SDL_GPUTextureSamplerBinding tb[SAMPLERS] = {
                {b.texture ? b.texture : nothing->gpu, b.texture == far_.colour ? smooth_sampler : sampler},
                {what_stands, sampler},
                {noise, smooth_sampler},
                {map.light, clamp_sampler},
                {map.from, clamp_sampler},
                {shade, sampler},
                {tiles_ ? tiles_->gpu : nothing->gpu, sampler}};
        SDL_GPUGraphicsPipeline *const wanted = pipelines[with_stands][(int)b.program][(int)b.blend];

        if (wanted != bound) {
            SDL_BindGPUGraphicsPipeline(pass, wanted);
            bound = wanted;
        }
        SDL_BindGPUFragmentSamplers(pass, 0, tb, SAMPLERS);
        if (b.program == Program::Falling) {
            SDL_BindGPUVertexSamplers(pass, 0, tb, 1);
            SDL_PushGPUVertexUniformData(cmd, 2, &b.cells, sizeof(b.cells));
            SDL_DrawGPUPrimitives(pass, (Uint32)b.count, 1, 0, 0);
        } else {
            SDL_DrawGPUIndexedPrimitives(pass, (Uint32)b.count * 6, 1, (Uint32)b.first * 6, 0, 0);
        }
    }
}

void GpuRenderer::ground_offset(float *x, float *y) const
{
    *x = (float)(16 * (view_.map_x + view_.map_y) + 16 - ground_.x);
    *y = (float)(8 * (view_.map_x - view_.map_y) + 8 - ground_.y);
}

/* what the shaders are told about the frame */
GpuRenderer::ShaderFrame GpuRenderer::shader_frame(void)
{
    const unsigned int now = app().platform->ticks_ms();
    ShaderFrame f = {};

    /* the wind: eased to what the server told, and the clouds carried by it */
    wind_drift_.step(wind_ticks_ ? (float)(now - wind_ticks_) / 1000.0f : 0.0f);
    wind_ticks_ = now;
    f.gamma = (float)gamma_level;
    f.falloff = (float)(gamma_level - 4880);
    /* seconds, for the weather's drift. It wraps after 100000 s (27 hours) and everything that moves by it jumps
       then: that is long enough not to be seen, and the flakes' period of 4 s divides it. */
    f.time = (float)(now % 100000000u) / 1000.0f;
    /* the noise lies on the world, not on the window: the mist stays where it is as the window scrolls */
    f.world[0] = (float)view_.map_x, f.world[1] = (float)view_.map_y;
    f.zoom = view_.zoom, f.zoom_at[0] = (float)view_.zoom_x, f.zoom_at[1] = (float)view_.zoom_y;
    ground_offset(&f.ground[0], &f.ground[1]);
    f.cloud[0] = wind_drift_.cloud[0], f.cloud[1] = wind_drift_.cloud[1];
    f.slant = wind_drift_.slant();
    f.lean = wind_drift_.lean();
    f.force = wind_drift_.strength / 100.0f;
    return f;
}

/* the batches from..to into a picture; begin = nothing is there yet, it starts as empty. With weather over the world
   that is two passes: the world, which also leaves in `stands` where each thing stands, then the weather, which reads
   it, and what comes after */
void GpuRenderer::draw_scene(SDL_GPUCommandBuffer *cmd, const Scene &scene, size_t from, size_t to, bool begin,
                             SDL_FColor empty)
{
    const float size[2] = {(float)scene.w, (float)scene.h};
    const bool weather_over = over_world >= from && over_world < to;
    const size_t split = weather_over ? over_world : to;
    SDL_GPUColorTargetInfo targets[2] = {};

    targets[0].texture = scene.colour;
    targets[0].clear_color = empty;
    targets[0].load_op = begin ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    targets[1].texture = scene.stands;
    targets[1].load_op = SDL_GPU_LOADOP_CLEAR;
    targets[1].cycle = true;
    targets[0].store_op = targets[1].store_op = SDL_GPU_STOREOP_STORE;
    SDL_PushGPUVertexUniformData(cmd, 0, size, sizeof(size));
    if (SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, targets, weather_over ? 2 : 1, nullptr)) {
        draw_batches(cmd, pass, quads, from, split, weather_over, nowhere, scene.shade);
        SDL_EndGPURenderPass(pass);
    }
    if (!weather_over) {
        return;
    }
    targets[0].load_op = SDL_GPU_LOADOP_LOAD;
    if (SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, targets, 1, nullptr)) {
        draw_batches(cmd, pass, quads, split, to, false, scene.stands, scene.shade);
        SDL_EndGPURenderPass(pass);
    }
}

/* the frame's quads into the canvas, the small world first into its own picture */
void GpuRenderer::draw_canvas(SDL_GPUCommandBuffer *cmd)
{
    const ShaderFrame frame = shader_frame();
    const size_t all = upload_vertices(cmd) ? quads.batches().size() : 0;
    const SDL_FColor black = {0, 0, 0, 1};

    textures.upload(cmd);
    SDL_PushGPUVertexUniformData(cmd, 1, &frame, sizeof(frame));
    SDL_PushGPUFragmentUniformData(cmd, 0, &frame, sizeof(frame));
    SDL_PushGPUFragmentUniformData(cmd, 1, &lights_, sizeof(lights_));
    draw_light(cmd);
    if (all) {
        draw_shade(cmd, far_from == NONE ? canvas : far_);
    }
    SDL_PushGPUVertexUniformData(cmd, 1, &frame, sizeof(frame));
    if (far_from == NONE || !all) {
        draw_scene(cmd, canvas, 0, all, true, black);
        return;
    }
    draw_scene(cmd, canvas, 0, far_from, true, black);
    draw_scene(cmd, far_, far_from, far_to, true, {0, 0, 0, 0});
    draw_scene(cmd, canvas, far_to, all, false, black);
}

/* the canvas on the window, black round it (there is no window's picture while it is minimized) */
void GpuRenderer::present(SDL_GPUCommandBuffer *cmd)
{
    SDL_GPUTexture *target = nullptr;
    SDL_GPUBlitInfo blit = {};
    int x, y, w, h;

    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &target, nullptr, nullptr) || !target) {
        return;
    }
    app().platform->present_rect(&x, &y, &w, &h);
    blit.source.texture = canvas.colour;
    blit.source.w = (Uint32)canvas_w;
    blit.source.h = (Uint32)canvas_h;
    blit.destination.texture = target;
    blit.destination.x = (Uint32)x;
    blit.destination.y = (Uint32)y;
    blit.destination.w = (Uint32)w;
    blit.destination.h = (Uint32)h;
    blit.load_op = SDL_GPU_LOADOP_CLEAR;
    blit.clear_color = {0, 0, 0, 1};
    blit.filter = SDL_GPU_FILTER_NEAREST;
    SDL_BlitGPUTexture(cmd, &blit);
}

void GpuRenderer::flip(void)
{
    SDL_GPUCommandBuffer *cmd = device ? SDL_AcquireGPUCommandBuffer(device) : nullptr;

    if (cmd) {
        draw_canvas(cmd);
        if (presented) {
            present(cmd);
        }
        SDL_SubmitGPUCommandBuffer(cmd);
    }
    cost_ = {quads.batches().size(), quads.vertices().size()};
    quads.clear();
    cast.clear();
    sources_ = 0;
    over_world = far_from = far_to = NONE;
    if (cmd && (frames++ == dump_at || want_dump)) {
        dump_canvas();
    }
}

/* the canvas as a PNG (screenshot.png: the screenshot key, and OPENMERC_GPU_DUMP=<frame> to look at a frame
   of a run); waits for the GPU, so only for these */
bool GpuRenderer::read_canvas(std::vector<unsigned char> &rgb)
{
    SDL_GPUTransferBufferCreateInfo ti = {};
    SDL_GPUTextureRegion reg = {};
    SDL_GPUTextureTransferInfo dst = {};
    bool ok = false;

    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    ti.size = (Uint32)(canvas_w * canvas_h * 4);
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(device, &ti);
    SDL_GPUCommandBuffer *cmd = tb ? SDL_AcquireGPUCommandBuffer(device) : nullptr;

    if (cmd) {
        SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cmd);

        reg.texture = canvas.colour;
        reg.w = (Uint32)canvas_w;
        reg.h = (Uint32)canvas_h;
        reg.d = 1;
        dst.transfer_buffer = tb;
        SDL_DownloadFromGPUTexture(cp, &reg, &dst);
        SDL_EndGPUCopyPass(cp);
        if (SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd)) {
            SDL_WaitForGPUFences(device, true, &fence, 1);
            SDL_ReleaseGPUFence(device, fence);
            ok = true;
        }
    }
    if (const unsigned char *map = ok ? (const unsigned char *)SDL_MapGPUTransferBuffer(device, tb, false) : nullptr) {
        const size_t n = (size_t)canvas_w * canvas_h;

        rgb.resize(n * 3);
        for (size_t i = 0; i < n; i++) {
            memcpy(&rgb[i * 3], &map[i * 4], 3);
        }
        SDL_UnmapGPUTransferBuffer(device, tb);
    } else {
        ok = false;
    }
    SDL_ReleaseGPUTransferBuffer(device, tb);
    return ok;
}

void GpuRenderer::dump_canvas(void)
{
    std::vector<unsigned char> rgb;

    want_dump = 0;
    if (read_canvas(rgb)) {
        SDL_Surface *s = SDL_CreateSurfaceFrom(canvas_w, canvas_h, SDL_PIXELFORMAT_RGB24, rgb.data(), canvas_w * 3);

        if (s) {
            SDL_SavePNG(s, "screenshot.png");
            SDL_DestroySurface(s);
        }
    }
}

void GpuRenderer::init_failure_text(int code, char *buf, int len)
{
    snprintf(buf, (size_t)len,
             "The game draws with Vulkan, and that could not be started (%d):\n%s\n\n"
             "Installing the newest driver of your graphics card usually helps.",
             -code, error);
}

int GpuRenderer::width(void)
{
    return canvas_w;
}

int GpuRenderer::height(void)
{
    return canvas_h;
}

void GpuRenderer::savescreen(void)
{
    want_dump = 1;
}

void GpuRenderer::spell(int kind, int age16, bool front, Foot foot, int body)
{
    const Texture &t = textures.sprite(body);

    spells.draw(kind, age16, front, placed(foot), t);
}

/* ---- the light ---- */

SpriteShape GpuRenderer::shape(int nr)
{
    return textures.sprite(nr).shape;
}

bool GpuRenderer::make_light(void)
{
    SDL_GPUGraphicsPipelineCreateInfo pi = {};
    SDL_GPUColorTargetDescription target[2] = {};

    for (LightMap *map : {&still_map_, &all_map_}) {
        map->light = textures.make_target(TILEX * LIGHT_PIXELS, TILEY * LIGHT_PIXELS, STANDS_FORMAT);
        map->from = textures.make_target(TILEX * LIGHT_PIXELS, TILEY * LIGHT_PIXELS, STANDS_FORMAT);
    }
    pi.vertex_shader = make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, light_vert_spv, sizeof(light_vert_spv), 0, 1);
    pi.fragment_shader =
            make_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, light_frag_spv, sizeof(light_frag_spv), SAMPLERS, 2);
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    for (SDL_GPUColorTargetDescription &t : target) {
        t.format = STANDS_FORMAT;
        t.blend_state = blending(Blend::Add);
        t.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    }
    pi.target_info.color_target_descriptions = target;
    pi.target_info.num_color_targets = 2;
    if (pi.vertex_shader && pi.fragment_shader) {
        light_pipeline_ = SDL_CreateGPUGraphicsPipeline(device, &pi);
    }
    SDL_ReleaseGPUShader(device, pi.vertex_shader);
    SDL_ReleaseGPUShader(device, pi.fragment_shader);
    return light_pipeline_ && all_map_.light && all_map_.from && still_map_.light && still_map_.from;
}

/* a colour that is as bright as the strength says */
static void set_colour(float (&to)[4], color_t colour, float strength)
{
    const float r = (float)(colour >> 16 & 255), g = (float)(colour >> 8 & 255), b = (float)(colour & 255);
    const float k = strength / max(1.0f, 0.3f * r + 0.59f * g + 0.11f * b);

    to[0] = r * k, to[1] = g * k, to[2] = b * k, to[3] = strength;
}

void GpuRenderer::light(const WorldLight &l)
{
    if (!tiles_ || !l.version || l.version != tiles_version_) {
        tiles_ = &textures.made("light tiles", TILEX, TILEY, l.tiles);
        tiles_version_ = l.version;
        light_version_ = 0;
    }
    lights_.at[0][0] = l.sun_x, lights_.at[0][1] = l.sun_y, lights_.at[0][2] = l.sun_slope;
    lights_.at[0][3] = (float)min(l.still, LIGHTS_MOST - 1); /* (for FX_OWN_LIGHT) */
    set_colour(lights_.colour[0], l.sun_colour, l.sun_strength);
    sources_ = min(l.count, LIGHTS_MOST - 1) + 1;
    still_ = min(l.still, LIGHTS_MOST - 1) + 1;
    for (int n = 1; n < sources_; n++) {
        const LightSource &s = l.sources[n - 1];
        float (&at)[4] = lights_.at[n];

        at[0] = s.x, at[1] = s.y, at[2] = s.height;
        at[3] = min(10.5f, std::sqrt(s.strength / 0.6f)); /* what is further away gets nothing to speak of */
        set_colour(lights_.colour[n], s.colour, s.strength);
    }
}

/* the light of the sources from..to added to a map */
void GpuRenderer::draw_sources(SDL_GPUCommandBuffer *cmd, const LightMap &into, int from, int to, bool begin)
{
    SDL_GPUColorTargetInfo targets[2] = {};
    const SDL_GPUTextureSamplerBinding tb[SAMPLERS] = {
            {nothing->gpu, sampler}, {nowhere, sampler}, {noise, smooth_sampler}, {nowhere, sampler},
            {nowhere, sampler},      {nowhere, sampler}, {tiles_->gpu, sampler}};

    targets[0].texture = into.light;
    targets[1].texture = into.from;
    for (SDL_GPUColorTargetInfo &t : targets) {
        t.load_op = begin ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        t.store_op = SDL_GPU_STOREOP_STORE;
        t.cycle = begin;
    }
    if (SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, targets, 2, nullptr)) {
        SDL_BindGPUGraphicsPipeline(pass, light_pipeline_);
        SDL_BindGPUFragmentSamplers(pass, 0, tb, SAMPLERS);
        SDL_PushGPUVertexUniformData(cmd, 0, &lights_, sizeof(lights_));
        SDL_DrawGPUPrimitives(pass, 6, (Uint32)(to - from), 0, (Uint32)from);
        SDL_EndGPURenderPass(pass);
    }
}

/* the maps of the light: that of the sources which stay is made only when one of them or the tiles have changed */
void GpuRenderer::draw_light(SDL_GPUCommandBuffer *cmd)
{
    if (!sources_) {
        return;
    }
    if (light_version_ != tiles_version_ || !tiles_version_) {
        draw_sources(cmd, still_map_, 0, still_, true);
        light_version_ = tiles_version_;
    }
    if (still_ < sources_) {
        SDL_GPUCopyPass *const pass = SDL_BeginGPUCopyPass(cmd);

        for (const auto &[a, b] : {std::pair(still_map_.light, all_map_.light), {still_map_.from, all_map_.from}}) {
            const SDL_GPUTextureLocation src = {a, 0, 0, 0, 0, 0}, dst = {b, 0, 0, 0, 0, 0};

            SDL_CopyGPUTextureToTexture(pass, &src, &dst, TILEX * LIGHT_PIXELS, TILEY * LIGHT_PIXELS, 1, true);
        }
        SDL_EndGPUCopyPass(pass);
        draw_sources(cmd, all_map_, still_, sources_, false);
    }
}

/* the shadows of the things, before what they fall on */
void GpuRenderer::draw_shade(SDL_GPUCommandBuffer *cmd, const Scene &scene)
{
    const float size[2] = {(float)scene.w, (float)scene.h};
    SDL_GPUColorTargetInfo target = {};

    target.texture = scene.shade;
    target.clear_color = {1, 1, 1, 1};
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;
    target.cycle = true;
    SDL_PushGPUVertexUniformData(cmd, 0, size, sizeof(size));
    if (SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr)) {
        draw_batches(cmd, pass, cast, 0, cast.batches().size(), false, nowhere, nowhere);
        SDL_EndGPURenderPass(pass);
    }
}

/* one side of the wall's block. Which points of it are dark is asked in shadow.frag too */
void GpuRenderer::shadow_on_wall(const Caster &thing, Foot where, int source, int wall_x, int wall_y, bool to_x,
                                 int high)
{
    const Foot foot = placed(where);
    const Texture &t = textures.sprite(thing.nr);
    const int n = source + 1;

    if (!t.gpu || n >= sources_ || high <= 0) {
        return;
    }
    const float ax = (float)(foot.x + thing.stand_x - ground_.x), ay = (float)(foot.y + thing.stand_y - ground_.y);
    /* the middle of the wall's lower edge */
    const float x = (float)(16 * (wall_x + wall_y) + ground_.x), y = (float)(8 * (wall_x - wall_y) + ground_.y);
    QuadBatch::Vertex c[4];

    for (int k = 0; k < 4; k++) {
        const float side = (k & 1 ? 16.0f : 0.0f) - (to_x ? 0.0f : 16.0f);

        c[k] = {x + side,
                y - std::abs(side) / 2 + (k < 2 ? -(float)high - 1 : 1.0f), /* (its edges are stairs of pixels) */
                (float)(t.w / 2 + thing.stand_x),
                (float)(t.h - 8 + thing.stand_y),
                (unsigned char)thing.fence,
                (unsigned char)wall_x,
                (unsigned char)wall_y,
                (unsigned char)(to_x ? 2 : 1),
                (unsigned)n,
                0,
                ax / 32.0f + ay / 16.0f + 0.5f,
                ax / 32.0f - ay / 16.0f + 0.5f};
        quads.zoomed(&c[k].x, &c[k].y);
    }
    const Blend blend = quads.blend;

    quads.program = Program::WallShadows;
    quads.blend = Blend::Multiply;
    quads.corners(t, c);
    quads.program = Program::Sprites;
    quads.blend = blend;
}

/* the part of the ground a sprite's shadow can lie on, one quad for a thing and for each of the lines a fence is made of.
   Which points of it are dark is asked in shadow.frag */
void GpuRenderer::shadow(const Caster &thing, Foot where, int source)
{
    const Foot foot = placed(where);
    const Texture &t = textures.sprite(thing.nr);
    const int n = source + 1;

    if (!t.gpu || n >= sources_) {
        return;
    }
    const float ax = (float)(foot.x + thing.stand_x - ground_.x), ay = (float)(foot.y + thing.stand_y - ground_.y);
    /* where it stands, in the window's tiles */
    const SDL_FPoint at = {ax / 32.0f + ay / 16.0f + 0.5f, ax / 32.0f - ay / 16.0f + 0.5f};

    if (!thing.fence) {
        shadow_of_thing(t, thing, at, n);
        return;
    }
    for (const int line : {FENCE_NORTH | FENCE_SOUTH, FENCE_WEST | FENCE_EAST}) {
        if (thing.fence & line) {
            shadow_of_fence(t, thing, at, n, thing.fence & line);
        }
    }
}

/* from its foot away from the light, as long as the thing is high against the light, and wider the nearer the light is */
void GpuRenderer::shadow_of_thing(const Texture &t, const Caster &thing, SDL_FPoint foot, int n)
{
    const SpriteShape &s = t.shape;
    const float (&at)[4] = lights_.at[n];
    const float tx = n ? at[0] - foot.x : at[0], ty = n ? at[1] - foot.y : at[1];
    const float far = max(0.05f, std::hypot(tx, ty));
    const float dx = -tx / far, dy = -ty / far, high = (float)(t.h - 8 + thing.stand_y - s.top) / 19.6f;
    const int middle = t.w / 2 + thing.stand_x;
    const float wide = (float)max(s.right + 1 - middle, middle - s.left) / 22.6f + 0.1f;
    float reach = n ? (at[2] > high + 0.1f ? far * high / (at[2] - high) : SHADOW_REACH) : high / at[2];

    reach = min(reach * 1.15f + 0.2f, (float)SHADOW_REACH);
    const float wide_end = n ? min(wide * (reach + far) / far, wide + reach) : wide + reach * 0.06f;
    SDL_FPoint c[4];

    for (int k = 0; k < 4; k++) {
        const float along = k < 2 ? 0.0f : reach, side = (k & 1 ? 1.0f : -1.0f) * (k < 2 ? wide : wide_end);

        c[k] = {foot.x + dx * along - dy * side, foot.y + dy * along + dx * side};
    }
    draw_shadow(t, thing, foot, n, 0, c);
}

/* from the line it stands on away from the light */
void GpuRenderer::shadow_of_fence(const Texture &t, const Caster &thing, SDL_FPoint foot, int n, int sides)
{
    const float (&at)[4] = lights_.at[n];
    const float high = (float)(t.h - 8 + thing.stand_y - t.shape.top) / 19.6f;
    /* a corner goes to its tile's sides; a straight one as far as its picture does (a sign is wider than its posts) */
    const float half = (sides & (sides - 1)) ? 0.8f : 0.5f, before = 0.1f; /* (a soft edge goes over the line's ends) */
    const float from = sides & (FENCE_NORTH | FENCE_WEST) ? -half - before : -before;
    const float to = sides & (FENCE_SOUTH | FENCE_EAST) ? half + before : before;
    const bool along_x = sides & (FENCE_NORTH | FENCE_SOUTH);
    SDL_FPoint c[4];

    for (int k = 0; k < 4; k++) {
        const float a = k & 1 ? to : from;
        const SDL_FPoint p = {foot.x + (along_x ? a : 0), foot.y + (along_x ? 0 : a)};
        const float dx = n ? p.x - at[0] : -at[0], dy = n ? p.y - at[1] : -at[1], far = max(0.05f, std::hypot(dx, dy));
        const float reach = n ? (at[2] > high + 0.1f ? far * high / (at[2] - high) : SHADOW_REACH) : high / at[2];
        const float out = k < 2 ? 0.0f : min(reach * 1.1f + 0.1f, (float)SHADOW_REACH) / far;

        c[k] = {p.x + dx * out, p.y + dy * out};
    }
    draw_shadow(t, thing, foot, n, sides, c);
}

/* corner: on the ground, in the window's tiles */
void GpuRenderer::draw_shadow(const Texture &t, const Caster &thing, SDL_FPoint foot, int n, int fence,
                              const SDL_FPoint (&corner)[4])
{
    const float base_x = (float)(t.w / 2 + thing.stand_x), base_y = (float)(t.h - 8 + thing.stand_y);
    QuadBatch::Vertex c[4];

    for (int k = 0; k < 4; k++) {
        const float x = corner[k].x, y = corner[k].y;

        c[k] = {16.0f * (x + y - 1.0f) + (float)ground_.x,
                8.0f * (x - y) + (float)ground_.y - 8.0f,
                base_x,
                base_y,
                (unsigned char)fence,
                0,
                0,
                0,
                (unsigned)n,
                0,
                foot.x,
                foot.y};
        cast.zoomed(&c[k].x, &c[k].y);
    }
    cast.program = Program::Shadows;
    cast.blend = Blend::Darker;
    cast.corners(t, c);
}

/* every pixel of the box asks which tile lies there (ui_iso_tile), off the map is black; one small texture, filled on
   the CPU when something about it has changed, and put up as a quad */
void GpuRenderer::minimap(const Minimap &map, int left, int top, int w, int h)
{
    if (w < 1 || h < 1) {
        return;
    }
    const Minimap &old = map_.of;

    if (!map_.picture || !map.version || map.version != old.version || map.x != old.x || map.y != old.y ||
        map.zoom != old.zoom || map_.picture->w != w || map_.picture->h != h) {
        std::vector<unsigned char> pix((size_t)w * h * 4);
        const int zoom = max(1, map.zoom);

        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                unsigned char *o = &pix[((size_t)y * w + x) * 4];
                int dx, dy;
                color_t c = 0;

                ui_iso_tile(x - w / 2, y - h / 2, zoom, &dx, &dy);
                dx += map.x;
                dy += map.y;
                if (dx >= 0 && dx < 1024 && dy >= 0 && dy < 1024) {
                    c = map.colours[dy + dx * 1024];
                }
                o[0] = (unsigned char)(c >> 16);
                o[1] = (unsigned char)(c >> 8);
                o[2] = (unsigned char)c;
                o[3] = 255;
            }
        }
        map_ = {&textures.made("minimap", w, h, pix.data()), map};
    }
    if (map_.picture->gpu) {
        quads.quad(*map_.picture, (float)left, (float)top, (float)w, (float)h, 0, 0, 1, 1, 0xFFFFFF, 255);
    }
}

void GpuRenderer::wind(int direction, int strength)
{
    wind_drift_.tell(direction, strength);
}

/* the corner between the tiles x - 1, y - 1 and x, y of the window, on the canvas and zoomed like the world; first = the
   foot of the tile 0, 0 */
static QuadBatch::Vertex grid_corner(const QuadBatch &quads, float x, float y, Foot first)
{
    QuadBatch::Vertex v = {16.0f * (x + y - 1.0f) + (float)first.x,
                           8.0f * (x - y) + (float)first.y - 8.0f,
                           0,
                           0,
                           255,
                           255,
                           255,
                           255,
                           0};

    quads.zoomed(&v.x, &v.y);
    return v;
}

/* the light level at a tile blurred over the 3 x 3 round it, the middle weighing most, as 0..255; past the edge as at it */
static unsigned char blurred_light(const unsigned char *light, int n)
{
    int sum = 0;

    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            const int x = max(0, min(TILEX - 1, n % TILEX + dx)), y = max(0, min(TILEY - 1, n / TILEX + dy));

            sum += light[x + y * TILEX] * (dx ? 1 : 2) * (dy ? 1 : 2);
        }
    }
    return (unsigned char)((sum * 17 + 8) / 16);
}

static constexpr int FOG_GRID = 0;

/* a weather's grid as a texture, a pixel per tile: made again only when the layer has changed, not for every frame */
const Texture &GpuRenderer::grid_picture(int which, const WeatherGrid &grid)
{
    auto &kept = grids_[which];

    if (!kept.picture || !grid.version || kept.version != grid.version || kept.amount != grid.amount) {
        unsigned char pix[TILEX * TILEY * 4];

        for (int n = 0; n < TILEX * TILEY; n++) {
            pix[n * 4] = grid.sheltered[n];
            pix[n * 4 + 1] = grid.amount[n];
            pix[n * 4 + 2] = which == FOG_GRID ? blurred_light(grid.light, n) : 0;
            pix[n * 4 + 3] = (unsigned char)(grid.light[n] * 17); /* 0..15 to 0..255 */
        }
        kept = {&textures.made("weather " + std::to_string(which), TILEX, TILEY, pix), grid.amount, grid.version};
    }
    return *kept.picture;
}

/* one quad over the whole grid of tiles: the isometric map is a straight stretch of it, so the texture position is the
   position in tiles, and the shader reads the grid smoothly between the tiles' middles (weather.frag) */
void GpuRenderer::weather(Weather what, const WeatherGrid &grid, Foot where)
{
    const Foot first = placed(where);

    /* by kind; the drops and their rings are two pictures of one layer */
    static constexpr struct {
        int grid;
        unsigned int fx;
    } kinds[] = {
            {FOG_GRID, WEATHER_FOG},  {1, WEATHER_CLOUDS},     {2, WEATHER_PUDDLES},
            {3, WEATHER_RAIN},        {3, WEATHER_RAIN_RINGS}, {4, WEATHER_SNOW},
            {5, WEATHER_SNOW_GROUND}, {6, WEATHER_EMBERS},     {7, WEATHER_GLINTS},
    };
    const Texture &t = grid_picture(kinds[(int)what].grid, grid);

    if (!t.gpu) {
        return;
    }
    quads.stand_x = quads.stand_y = QuadBatch::NOWHERE;
    if (over_world == NONE && what != Weather::Puddles && what != Weather::SnowGround && what != Weather::RainRings) {
        over_world = quads.cut(); /* from here on `stands` is read, so nothing is written into it any more */
    }
    const unsigned int kind = kinds[(int)what].fx;

    if (kind != WEATHER_FOG && kind != WEATHER_CLOUDS && kind != WEATHER_PUDDLES && kind != WEATHER_SNOW_GROUND) {
        float x, y;

        ground_offset(&x, &y);
        quads.falling(t, falling_cells(kind, view_, x, y, (int)quads.canvas_w, (int)quads.canvas_h));
        return;
    }

    QuadBatch::Vertex c[4]; /* 0,0  TILEX,0  0,TILEY  TILEX,TILEY */

    for (int k = 0; k < 4; k++) {
        c[k] = grid_corner(quads, k & 1 ? (float)TILEX : 0.0f, k & 2 ? (float)TILEY : 0.0f, first);
        c[k].u = k & 1 ? 1.0f : 0.0f;
        c[k].v = k & 2 ? 1.0f : 0.0f;
        c[k].fx = kind | (sources_ ? WEATHER_LIGHTED : 0u);
    }

    quads.program = Program::Weather;
    quads.corners(t, c);
    quads.program = Program::Sprites;
}

/* the stone over everything outside the window's diamond: for each of its edges the part of the world's box beyond it
   (they overlap at the corners, which does no harm) */
void GpuRenderer::view_mask(Foot first, int rx, int ry, int rw, int rh)
{
    finish_far();

    struct P {
        float x, y;
    };
    const float lo = (float)VIEW_MARGIN, hi = (float)(TILEX - VIEW_MARGIN);
    const float tiles[4][2] = {{lo, lo}, {hi, lo}, {hi, hi}, {lo, hi}};
    const Texture &there = textures.named(stone_name(Stone::Navy));
    const Texture &stone = there.gpu ? there : PLAIN_COLOUR; /* black where it is missing */
    const unsigned char tint = there.gpu ? 255 : 0;
    const P box[4] = {{(float)rx, (float)ry},
                      {(float)(rx + rw), (float)ry},
                      {(float)(rx + rw), (float)(ry + rh)},
                      {(float)rx, (float)(ry + rh)}};
    P d[4], mid = {0, 0};

    for (int k = 0; k < 4; k++) {
        const QuadBatch::Vertex v = grid_corner(quads, tiles[k][0], tiles[k][1], first);

        d[k] = {v.x, v.y};
        mid.x += v.x / 4.0f;
        mid.y += v.y / 4.0f;
    }
    for (int k = 0; k < 4; k++) {
        const P a = d[k], b = d[(k + 1) % 4];
        const float ex = b.x - a.x, ey = b.y - a.y;
        const float inside = ex * (mid.y - a.y) - ey * (mid.x - a.x); /* the side the middle is on */
        auto beyond = [&](const P &p) {                               /* > 0: beyond the edge */
                                        const float v = ex * (p.y - a.y) - ey * (p.x - a.x);
                                        return inside > 0 ? -v : v;
        };
        P cut[8];
        int m = 0;

        for (int i = 0; i < 4; i++) { /* the box cut by the edge (Sutherland and Hodgman) */
            const P p = box[i], q = box[(i + 1) % 4];
            const float vp = beyond(p), vq = beyond(q);

            if (vp >= 0) {
                cut[m++] = p;
            }
            if ((vp >= 0) != (vq >= 0)) {
                const float t = vp / (vp - vq);

                cut[m++] = {p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t};
            }
        }
        for (int i = 1; i + 1 < m; i++) {
            QuadBatch::Vertex corners[4];
            const P three[4] = {cut[0], cut[i], cut[i + 1], cut[i + 1]};

            for (int n = 0; n < 4; n++) { /* it repeats over the canvas as behind the windows */
                corners[n] = {three[n].x,
                              three[n].y,
                              three[n].x / (float)stone.w,
                              three[n].y / (float)stone.h,
                              tint,
                              tint,
                              tint,
                              255,
                              0};
            }
            quads.corners(stone, corners);
        }
    }
}

float GpuRenderer::cycle_gamma(void)
{
    gamma_level += 250;
    if (gamma_level > 6000) {
        gamma_level = 5000;
    }
    return (float)gamma_level / 5000.0f;
}
