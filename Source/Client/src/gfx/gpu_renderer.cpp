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

#include <cmath>
#include "app/app.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/platform.h"
#include "core/common.h"
#include "core/client.h"
#include "app/client_root.h"
#include "gfx/gpu_renderer.h"
#include "game/iso.h"
#include "game/layout.h"
#include "gfx/fx_bits.h"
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

/* half floats: every card can draw into them, blend them and read them */
static constexpr SDL_GPUTextureFormat STANDS_FORMAT = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;

void GpuRenderer::make_canvas(void)
{
    if (canvas) {
        SDL_ReleaseGPUTexture(device, canvas);
    }
    if (stands) {
        SDL_ReleaseGPUTexture(device, stands);
    }
    canvas = textures.make(canvas_w, canvas_h, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);

    SDL_GPUTextureCreateInfo info = {};

    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = STANDS_FORMAT;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = (Uint32)canvas_w;
    info.height = (Uint32)canvas_h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    stands = SDL_CreateGPUTexture(device, &info);
}

SDL_GPUGraphicsPipeline *GpuRenderer::Pipelines::of(Blend blend) const
{
    switch (blend) {
    case Blend::Add:
        return add;
    case Blend::Subtract:
        return subtract;
    case Blend::Multiply:
        return multiply;
    default:
        return normal;
    }
}

bool GpuRenderer::make_pipelines(SDL_GPUGraphicsPipelineCreateInfo pi)
{
    SDL_GPUColorTargetDescription target[2] = {};
    SDL_GPUColorTargetBlendState &b = target[0].blend_state, &s = target[1].blend_state;

    pi.target_info.color_target_descriptions = target;
    target[0].format = SDL_GetGPUSwapchainTextureFormat(device, window);
    target[1].format = STANDS_FORMAT;
    b.enable_blend = s.enable_blend = true;
    /* the last thing drawn that is not see-through there: the shader's alpha is 0 or 1 */
    s.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    s.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    s.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    s.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    s.color_blend_op = s.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    for (Pipelines &p : pipelines) {
        pi.target_info.num_color_targets = &p == &pipelines[1] ? 2 : 1;
        s.enable_color_write_mask = false;
        b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA; /* straight alpha */
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        b.color_blend_op = b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        p.normal = SDL_CreateGPUGraphicsPipeline(device, &pi);
        /* the glow adds to or takes from what is there; the canvas keeps its alpha, and light stands nowhere */
        s.enable_color_write_mask = true;
        s.color_write_mask = 0;
        b.src_color_blendfactor = b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        p.add = SDL_CreateGPUGraphicsPipeline(device, &pi);
        b.color_blend_op = SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
        p.subtract = SDL_CreateGPUGraphicsPipeline(device, &pi);
        b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_COLOR;
        b.color_blend_op = SDL_GPU_BLENDOP_ADD;
        p.multiply = SDL_CreateGPUGraphicsPipeline(device, &pi);
        if (!p.normal || !p.add || !p.subtract || !p.multiply) {
            return false;
        }
    }
    return true;
}

int GpuRenderer::init(int x, int y)
{
    SDL_GPUShader *vs, *fs;
    SDL_GPUGraphicsPipelineCreateInfo pi = {};
    SDL_GPUVertexBufferDescription vb = {};
    SDL_GPUVertexAttribute attr[5] = {};
    SDL_GPUSamplerCreateInfo si = {};
    SDL_GPUBufferCreateInfo bi = {};
    SDL_GPUTransferBufferCreateInfo ti = {};
    static const unsigned char one_white_pixel[4] = {255, 255, 255, 255};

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
    /* SPIR-V only: Vulkan, on Linux, Windows and under Wine */
    device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, NULL);
    if (!device) {
        snprintf(error, sizeof(error), "no GPU device: %s", SDL_GetError());
        return -3;
    }
    if (!SDL_ClaimWindowForGPUDevice(device, window)) {
        snprintf(error, sizeof(error), "the window cannot be drawn on by the GPU: %s", SDL_GetError());
        return -4;
    }
    textures.open(device, window);
    /* the display paces the frames (vsync, always there); the game draws extra frames between its ticks */
    vsync = SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_VSYNC);

    vs = make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, sprite_vert_spv, sizeof(sprite_vert_spv), 0, 1);
    fs = make_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, sprite_frag_spv, sizeof(sprite_frag_spv), 2, 1);
    if (!vs || !fs) {
        snprintf(error, sizeof(error), "the shaders were refused: %s", SDL_GetError());
        return -5;
    }
    vb.slot = 0;
    vb.pitch = sizeof(QuadBatch::Vertex);
    vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    attr[0].location = 0;
    attr[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attr[0].offset = 0;
    attr[1].location = 1;
    attr[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attr[1].offset = 8;
    attr[2].location = 2;
    attr[2].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
    attr[2].offset = 16;
    attr[3].location = 3;
    attr[3].format = SDL_GPU_VERTEXELEMENTFORMAT_UINT;
    attr[3].offset = 20;
    attr[4].location = 4;
    attr[4].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    attr[4].offset = 24;
    pi.vertex_shader = vs;
    pi.fragment_shader = fs;
    pi.vertex_input_state.vertex_buffer_descriptions = &vb;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = attr;
    pi.vertex_input_state.num_vertex_attributes = 5;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    const bool made = make_pipelines(pi);
    SDL_ReleaseGPUShader(device, vs);
    SDL_ReleaseGPUShader(device, fs);
    if (!made) {
        snprintf(error, sizeof(error), "the pipeline was refused: %s", SDL_GetError());
        return -6;
    }

    si.min_filter = si.mag_filter = SDL_GPU_FILTER_NEAREST;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler = SDL_CreateGPUSampler(device, &si);
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sampler_repeat = SDL_CreateGPUSampler(device, &si);

    bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    bi.size = (Uint32)(QuadBatch::MOST * sizeof(QuadBatch::Vertex));
    vertex_buffer = SDL_CreateGPUBuffer(device, &bi);
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size = bi.size;
    transfer = SDL_CreateGPUTransferBuffer(device, &ti);

    white = textures.made("white", 1, 1, one_white_pixel).gpu;
    spells.use(white);
    if (!sampler || !vertex_buffer || !transfer || !white) {
        snprintf(error, sizeof(error), "GPU resources: %s", SDL_GetError());
        return -7;
    }
    make_canvas();
    if (!canvas || !stands) {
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
        if (canvas) {
            SDL_ReleaseGPUTexture(device, canvas);
        }
        if (stands) {
            SDL_ReleaseGPUTexture(device, stands);
        }
        if (transfer) {
            SDL_ReleaseGPUTransferBuffer(device, transfer);
        }
        if (vertex_buffer) {
            SDL_ReleaseGPUBuffer(device, vertex_buffer);
        }
        if (sampler_repeat) {
            SDL_ReleaseGPUSampler(device, sampler_repeat);
        }
        if (sampler) {
            SDL_ReleaseGPUSampler(device, sampler);
        }
        for (const Pipelines &by : pipelines) {
            for (SDL_GPUGraphicsPipeline *p : {by.normal, by.add, by.subtract, by.multiply}) {
                if (p) {
                    SDL_ReleaseGPUGraphicsPipeline(device, p);
                }
            }
        }
        if (window) {
            SDL_ReleaseWindowFromGPUDevice(device, window);
        }
        SDL_DestroyGPUDevice(device);
        device = nullptr;
    }
    white = canvas = stands = nullptr;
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

void GpuRenderer::world_zoom(float zoom, int cx, int cy)
{
    quads.zoom = zoom;
    quads.zoom_x = (float)cx;
    quads.zoom_y = (float)cy;
}

void GpuRenderer::rect(int x, int y, int w, int h, color_t col, int alpha)
{
    if (w > 0 && h > 0) {
        quads.quad(white, (float)x, (float)y, (float)w, (float)h, 0, 0, 1, 1, col, alpha);
    }
}

/* the part sx, sy, sw, sh (pixels) of a picture at x, y */
void GpuRenderer::picture_part(const Texture &t, int sx, int sy, int sw, int sh, int x, int y)
{
    const float w = (float)t.w, h = (float)t.h;

    if (t.gpu && sw > 0 && sh > 0) {
        quads.quad(t.gpu, (float)x, (float)y, (float)sw, (float)sh, (float)sx / w, (float)sy / h, (float)(sx + sw) / w,
                   (float)(sy + sh) / h, 0xFFFFFF, 255);
    }
}

/* the part repeated over the box, the last repeats cut off */
void GpuRenderer::picture_repeat(const Texture &t, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h)
{
    if (sw < 1 || sh < 1) {
        return;
    }
    for (int y = 0; y < h; y += sh) {
        for (int x = 0; x < w; x += sw) {
            picture_part(t, sx, sy, min(sw, w - x), min(sh, h - y), dx + x, dy + y);
        }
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
    const Texture &t = textures.named(name[(int)border]);

    picture_repeat(t, 0, 0, t.w, t.h, dx, dy, w, h);
}

static const char *stone_name(Stone stone)
{
    return stone == Stone::Navy ? "stone_navy" : "stone_red";
}

void GpuRenderer::stone_rect(Stone stone, int dx, int dy, int w, int h)
{
    const Texture &t = textures.named(stone_name(stone));

    picture_repeat(t, 0, 0, t.w, t.h, dx, dy, w, h);
}

void GpuRenderer::tile_sprite(int nr, int w, int h)
{
    picture_repeat(textures.sprite(nr), 0, 0, w, h, 0, 0, canvas_w, canvas_h);
}

/* where the draw list's tile (its place * 32) has its foot */
static ui_point foot_of(int xpos, int ypos, int xoff, int yoff)
{
    return iso_foot(client().layout, xpos / 32, ypos / 32, xoff, yoff);
}

void GpuRenderer::copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff)
{
    const Texture &t = textures.sprite(nr);

    if (!t.gpu) {
        return;
    }
    const ui_point foot = foot_of(xpos, ypos, xoff, yoff);
    const float x = (float)(foot.x - t.w / 32 * 16), y = (float)(foot.y - t.h / 32 * 32), w = (float)t.w,
                h = (float)t.h;

    quads.fx = (unsigned int)effect;
    if (lit_now) { /* the four light levels: left bits 12.., top 20.., bottom 24.., right 28.. */
        quads.fx |= FX_CORNER_LIGHT | ((unsigned)lit_now[0] << 12) | ((unsigned)lit_now[1] << 20) |
                    ((unsigned)lit_now[2] << 24) | ((unsigned)lit_now[3] << 28);
    }
    if (reflect_wet_) { /* upside down below the feet (the sprite's bottom edge), a little squashed */
        quads.fx |= FX_REFLECTION;
        quads.quad(t.gpu, x, y + h, w, h * 0.85f, 0, 1, 1, 0, 0xFFFFFF, reflect_wet_);
    } else {
        if (!lit_now) { /* (a floor lies, it does not stand) */
            quads.stand_x = (float)foot.x;
            quads.stand_y = (float)foot.y;
        }
        quads.quad(t.gpu, x, y, w, h, 0, 0, 1, 1, look_tint_ ? (color_t)look_tint_ : 0xFFFFFF,
                   look_alpha_ ? look_alpha_ : 255);
        quads.stand_x = quads.stand_y = QuadBatch::NOWHERE;
    }
    quads.fx = 0;
}

void GpuRenderer::sprite_look(int alpha, unsigned int tint)
{
    look_alpha_ = max(0, min(255, alpha));
    look_tint_ = tint & 0xFFFFFF;
}

void GpuRenderer::reflect(int nr, int effect, int xpos, int ypos, int xoff, int yoff, int wet)
{
    reflect_wet_ = max(1, min(255, wet));
    copysprite(nr, effect, xpos, ypos, xoff, yoff);
    reflect_wet_ = 0;
}

void GpuRenderer::copysprite_lit(int nr, int effect, int xpos, int ypos, int xoff, int yoff,
                                 const unsigned char corner[4])
{
    lit_now = corner;
    copysprite(nr, effect, xpos, ypos, xoff, yoff);
    lit_now = nullptr;
}

void GpuRenderer::copyspritex(int nr, int xpos, int ypos, int effect)
{
    copyspritex_scaled(nr, xpos, ypos, effect, 1);
}

void GpuRenderer::copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale)
{
    const Texture &t = textures.sprite(nr);

    if (t.gpu) {
        quads.fx = (unsigned int)effect;
        quads.quad(t.gpu, (float)xpos, (float)ypos, (float)(t.w * scale), (float)(t.h * scale), 0, 0, 1, 1, 0xFFFFFF,
                   255);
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

        quads.quad(t.gpu, (float)xpos, (float)ypos, (float)(6 * scale), (float)(9 * scale), left / w, 1.0f / h,
                   (float)((c - 32) * 6 + 6) / w, 10.0f / h, own ? 0xFFFFFF : style.color, alpha);
    }
}

/* a name over a character: it stays where it belongs when the world is zoomed, but is not scaled */
void GpuRenderer::gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff)
{
    const float zoom = quads.zoom;
    const ui_point foot = foot_of(xpos, ypos, xoff, yoff);
    const int half = (int)strlen(text) * 5 / 2;
    float x = (float)foot.x, y = (float)(foot.y - 64);

    if (zoom != 1.0f) {
        quads.zoomed(&x, &y);
    }
    int px = (int)std::lround(x - (float)half);
    const int py = (int)std::lround(y);

    quads.zoom = 1.0f;
    for (; *text && px >= 0 && px <= canvas_w - 7 && py >= 0 && py <= canvas_h - 10; text++, px += 6) {
        put_char(px, py, (char)font, *text);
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

void GpuRenderer::draw_batches(SDL_GPURenderPass *pass, size_t from, size_t to, const Pipelines &by,
                               SDL_GPUTexture *what_stands)
{
    const std::vector<QuadBatch::Batch> &batches = quads.batches();
    const SDL_GPUBufferBinding bind = {vertex_buffer, 0};

    SDL_BindGPUVertexBuffers(pass, 0, &bind, 1);
    for (size_t i = from; i < to; i++) {
        const SDL_GPUTextureSamplerBinding tb[2] = {
                {batches[i].texture, batches[i].blend == Blend::Repeat ? sampler_repeat : sampler},
                {what_stands, sampler}};

        SDL_BindGPUGraphicsPipeline(pass, by.of(batches[i].blend));
        SDL_BindGPUFragmentSamplers(pass, 0, tb, 2);
        SDL_DrawGPUPrimitives(pass, (Uint32)batches[i].count, 1, (Uint32)batches[i].first, 0);
    }
}

void GpuRenderer::flip(void)
{
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUTexture *target = nullptr;
    SDL_GPUColorTargetInfo ct = {};
    SDL_GPURenderPass *pass;
    SDL_GPUBufferBinding bind = {};
    SDL_GPUTransferBufferLocation src = {};
    SDL_GPUBufferRegion dst = {};
    float size[2], gamma[16] = {(float)gamma_level,
                                (float)(gamma_level - 4880),
                                0,
                                fog_world[0],
                                fog_world[1],
                                ground_zoom_[0],
                                ground_zoom_[1],
                                ground_zoom_[2],
                                ground_c_[0],
                                ground_c_[1],
                                0,
                                0,
                                0,
                                0,
                                0,
                                0};
    int ww, wh, px, py, pw, ph;
    const size_t canvas_batches = quads.batches().size();

    if (!device) {
        return;
    }
    /* seconds, for the weather's drift. It wraps after 100000 s (27 hours) and everything that moves by it jumps
       then: that is long enough not to be seen, and the flakes' period of 4 s divides it. */
    gamma[2] = (float)(app().platform->ticks_ms() % 100000000u) / 1000.0f;
    /* the wind: eased to what the server told, and the clouds carried by it */
    {
        const unsigned int now = app().platform->ticks_ms();

        wind_drift_.step(wind_ticks_ ? (float)(now - wind_ticks_) / 1000.0f : 0.0f);
        wind_ticks_ = now;
        gamma[10] = wind_drift_.cloud[0];
        gamma[11] = wind_drift_.cloud[1];
        gamma[12] = wind_drift_.slant();
        /* what sways the plants: the wind's lean on the screen (-1..1) and its strength (0..1) */
        gamma[13] = wind_drift_.lean();
        gamma[14] = wind_drift_.strength / 100.0f;
    }
    /* the canvas on the window */
    app().platform->window_pixels(&ww, &wh);
    app().platform->present_rect(&px, &py, &pw, &ph);
    quads.quad(canvas, (float)px, (float)py, (float)pw, (float)ph, 0, 0, 1, 1, 0xFFFFFF, 255);
    const std::vector<QuadBatch::Vertex> &vertices = quads.vertices();

    cmd = SDL_AcquireGPUCommandBuffer(device);
    if (!cmd) {
        quads.clear();
        over_world = NONE;
        return;
    }
    if (!vertices.empty()) {
        void *map = SDL_MapGPUTransferBuffer(device, transfer, true);
        SDL_GPUCopyPass *cp;

        if (map) {
            memcpy(map, vertices.data(), vertices.size() * sizeof(QuadBatch::Vertex));
            SDL_UnmapGPUTransferBuffer(device, transfer);
            cp = SDL_BeginGPUCopyPass(cmd);
            src.transfer_buffer = transfer;
            dst.buffer = vertex_buffer;
            dst.size = (Uint32)(vertices.size() * sizeof(QuadBatch::Vertex));
            SDL_UploadToGPUBuffer(cp, &src, &dst, true);
            SDL_EndGPUCopyPass(cp);
        }
    }
    bind.buffer = vertex_buffer;

    /* 1: the game's quads into the canvas. With weather over the world that is two passes: the world, which also leaves
       in `stands` where each thing stands, then the weather, which reads it, and what comes after */
    const size_t split = min(over_world, canvas_batches);
    const bool weather_over = split < canvas_batches;
    SDL_GPUColorTargetInfo targets[2] = {};

    targets[0].texture = canvas;
    targets[0].clear_color = {0, 0, 0, 1};
    targets[1].texture = stands;
    targets[1].cycle = true;
    for (SDL_GPUColorTargetInfo &t : targets) {
        t.load_op = SDL_GPU_LOADOP_CLEAR;
        t.store_op = SDL_GPU_STOREOP_STORE;
    }
    size[0] = (float)canvas_w;
    size[1] = (float)canvas_h;
    SDL_PushGPUVertexUniformData(cmd, 0, size, sizeof(size));
    SDL_PushGPUFragmentUniformData(cmd, 0, gamma, sizeof(gamma));
    pass = SDL_BeginGPURenderPass(cmd, targets, weather_over ? 2 : 1, nullptr);
    draw_batches(pass, 0, split, pipelines[weather_over], white);
    SDL_EndGPURenderPass(pass);
    if (weather_over) {
        targets[0].load_op = SDL_GPU_LOADOP_LOAD;
        pass = SDL_BeginGPURenderPass(cmd, targets, 1, nullptr);
        draw_batches(pass, split, canvas_batches, pipelines[0], stands);
        SDL_EndGPURenderPass(pass);
    }

    /* 2: the canvas on the window */
    if (presented && SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &target, nullptr, nullptr) && target) {
        ct.texture = target;
        ct.clear_color = {0, 0, 0, 1};
        ct.load_op = SDL_GPU_LOADOP_CLEAR;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, pipelines[0].normal);
        SDL_BindGPUVertexBuffers(pass, 0, &bind, 1);
        size[0] = (float)ww;
        size[1] = (float)wh;
        SDL_PushGPUVertexUniformData(cmd, 0, size, sizeof(size));
        gamma[0] = 5000.0f; /* the canvas is as bright as it is to be */
        SDL_PushGPUFragmentUniformData(cmd, 0, gamma, sizeof(gamma));
        const SDL_GPUTextureSamplerBinding both[2] = {{canvas, sampler}, {white, sampler}};
        SDL_BindGPUFragmentSamplers(pass, 0, both, 2);
        SDL_DrawGPUPrimitives(pass, 6, 1, (Uint32)(vertices.size() - 6), 0);
        SDL_EndGPURenderPass(pass);
    }
    SDL_SubmitGPUCommandBuffer(cmd);
    cost_ = {canvas_batches, vertices.size()};
    quads.clear();
    over_world = NONE;
    if (frames++ == dump_at || want_dump) {
        dump_canvas();
    }
}

/* the canvas as a PNG (screenshot.png: the screenshot key, and OPENMERC_GPU_DUMP=<frame> to look at a frame
   of a run); waits for the GPU, so only for these */
bool GpuRenderer::read_canvas(std::vector<unsigned char> &rgb)
{
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUTransferBufferCreateInfo ti = {};
    SDL_GPUTransferBuffer *tb;
    SDL_GPUCopyPass *cp;
    SDL_GPUTextureRegion reg = {};
    SDL_GPUTextureTransferInfo dst = {};
    SDL_GPUFence *fence;
    const bool bgra = textures.is_bgra();
    bool ok = false;

    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    ti.size = (Uint32)(canvas_w * canvas_h * 4);
    tb = SDL_CreateGPUTransferBuffer(device, &ti);
    if (!tb || !cmd) {
        return false;
    }
    cp = SDL_BeginGPUCopyPass(cmd);
    reg.texture = canvas;
    reg.w = (Uint32)canvas_w;
    reg.h = (Uint32)canvas_h;
    reg.d = 1;
    dst.transfer_buffer = tb;
    SDL_DownloadFromGPUTexture(cp, &reg, &dst);
    SDL_EndGPUCopyPass(cp);
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    const unsigned char *map = (const unsigned char *)SDL_MapGPUTransferBuffer(device, tb, false);

    if (map) {
        const size_t n = (size_t)canvas_w * canvas_h;

        rgb.resize(n * 3);
        for (size_t i = 0; i < n; i++) {
            rgb[i * 3 + 0] = map[i * 4 + (bgra ? 2 : 0)];
            rgb[i * 3 + 1] = map[i * 4 + 1];
            rgb[i * 3 + 2] = map[i * 4 + (bgra ? 0 : 2)];
        }
        SDL_UnmapGPUTransferBuffer(device, tb);
        ok = true;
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
void GpuRenderer::spell_visual(int kind, int age16, bool front, int xpos, int ypos, int xoff, int yoff, int body)
{
    const Texture &t = textures.sprite(body);

    spells.draw(kind, age16, front, foot_of(xpos, ypos, xoff, yoff), {t.gpu, t.w, t.h});
}

/* the character's sprite squashed to a quarter of its height, upside down, half black */
void GpuRenderer::shadow(int nr, int xpos, int ypos, int xoff, int yoff)
{
    if (nr < 2000 || (nr >= 16336 && nr <= 17360)) { /* no characters */
        return;
    }
    const Texture &t = textures.sprite(nr);
    const ui_point foot = foot_of(xpos, ypos, xoff, yoff);

    if (t.gpu) {
        quads.quad(t.gpu, (float)(foot.x - t.w / 32 * 16), (float)(foot.y - 14), (float)t.w, (float)(t.h / 32 * 8), 0,
                   1, 1, 0, 0, 128);
    }
}

/* every pixel of the box asks which tile lies there (ui_iso_tile), off the map is black; one small texture, filled on
   the CPU and put up as a quad */
void GpuRenderer::show_iso_map(const color_t *src, int px, int py, int sx, int sy, int w, int h, int zoom)
{
    if (w < 1 || h < 1) {
        return;
    }
    std::vector<unsigned char> pix((size_t)w * h * 4);

    zoom = max(1, zoom);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            unsigned char *o = &pix[((size_t)y * w + x) * 4];
            int dx, dy;
            color_t c = 0;

            ui_iso_tile(x - w / 2, y - h / 2, zoom, &dx, &dy);
            dx += px;
            dy += py;
            if (dx >= 0 && dx < 1024 && dy >= 0 && dy < 1024) {
                c = src[dy + dx * 1024];
            }
            o[0] = (unsigned char)(c >> 16);
            o[1] = (unsigned char)(c >> 8);
            o[2] = (unsigned char)c;
            o[3] = 255;
        }
    }
    const Texture &t = textures.made("minimap", w, h, pix.data());

    if (t.gpu) {
        quads.quad(t.gpu, (float)sx, (float)sy, (float)w, (float)h, 0, 0, 1, 1, 0xFFFFFF, 255);
    }
}

void GpuRenderer::wind(int direction, int strength)
{
    wind_drift_.tell(direction, strength);
}

/* the corner between the tiles x - 1, y - 1 and x, y of the window, on the canvas and zoomed like the world */
static QuadBatch::Vertex grid_corner(const QuadBatch &quads, float x, float y, int xoff, int yoff)
{
    const ui_point foot = iso_foot(client().layout, 0, 0, xoff, yoff);
    QuadBatch::Vertex v = {
            16.0f * (x + y - 1.0f) + (float)foot.x, 8.0f * (x - y) + (float)foot.y - 8.0f, 0, 0, 255, 255, 255, 255, 0};

    quads.zoomed(&v.x, &v.y);
    return v;
}

/* one quad over the whole grid of tiles: the isometric map is a straight stretch of it, so the texture position is the
   position in tiles, and the shader reads the grid smoothly between the tiles' middles (sprite.frag) */
void GpuRenderer::weather(Weather what, const WeatherGrid &grid, int xoff, int yoff)
{
    static constexpr struct {
        const char *name;
        unsigned int fx;
    } kinds[] = {
            {"fog", FX_FOG},         {"clouds", FX_CLOUDS}, {"puddles", FX_PUDDLES},         {"rain", FX_RAIN},
            {"rain", FX_RAIN_RINGS}, {"snow", FX_SNOW},     {"snow ground", FX_SNOW_GROUND}, {"embers", FX_EMBERS},
            {"glints", FX_GLINTS},
    };
    unsigned char pix[TILEX * TILEY * 4];

    for (int n = 0; n < TILEX * TILEY;
         n++) { /* shelter in red and blue (they may swap), amount in green, light in alpha */
        pix[n * 4] = pix[n * 4 + 2] = grid.sheltered[n];
        pix[n * 4 + 1] = grid.amount[n];
        pix[n * 4 + 3] = (unsigned char)(grid.light[n] * 17); /* 0..15 to 0..255 */
    }
    const Texture &t = textures.made(kinds[(int)what].name, TILEX, TILEY, pix);

    if (!t.gpu) {
        return;
    }
    if (over_world == NONE && what != Weather::Puddles && what != Weather::SnowGround && what != Weather::RainRings) {
        over_world = quads.cut(); /* from here on `stands` is read, so nothing is written into it any more */
    }
    /* the noise lies on the world, not on the window: the mist stays where it is as the window scrolls */
    const cmap &first = client().world.map[0];
    const ui_point foot = iso_foot(client().layout, 0, 0, xoff, yoff);

    fog_world[0] = (float)first.x;
    fog_world[1] = (float)first.y;
    /* the shader finds the world pixel of a screen pixel (the reflections need it): undo the zoom, then add this */
    ground_c_[0] = 16.0f * (fog_world[0] + fog_world[1]) + 16.0f - (float)foot.x;
    ground_c_[1] = 8.0f * (fog_world[0] - fog_world[1]) + 8.0f - (float)foot.y;
    ground_zoom_[0] = quads.zoom;
    ground_zoom_[1] = quads.zoom_x;
    ground_zoom_[2] = quads.zoom_y;

    QuadBatch::Vertex c[4]; /* 0,0  TILEX,0  0,TILEY  TILEX,TILEY */

    for (int k = 0; k < 4; k++) {
        c[k] = grid_corner(quads, k & 1 ? (float)TILEX : 0.0f, k & 2 ? (float)TILEY : 0.0f, xoff, yoff);
        c[k].u = k & 1 ? 1.0f : 0.0f;
        c[k].v = k & 2 ? 1.0f : 0.0f;
        c[k].fx = kinds[(int)what].fx;
    }
    const QuadBatch::Vertex corners[6] = {c[0], c[1], c[2], c[1], c[3], c[2]};

    quads.triangles(t.gpu, corners);
}

/* the stone over everything outside the window's diamond: for each of its edges the part of the world's box beyond it
   (they overlap at the corners, which does no harm) */
void GpuRenderer::view_mask(int xoff, int yoff, int rx, int ry, int rw, int rh)
{
    struct P {
        float x, y;
    };
    const float lo = (float)VIEW_MARGIN, hi = (float)(TILEX - VIEW_MARGIN);
    const float tiles[4][2] = {{lo, lo}, {hi, lo}, {hi, hi}, {lo, hi}};
    const Texture &stone = textures.named(stone_name(Stone::Navy));
    const P box[4] = {{(float)rx, (float)ry},
                      {(float)(rx + rw), (float)ry},
                      {(float)(rx + rw), (float)(ry + rh)},
                      {(float)rx, (float)(ry + rh)}};
    P d[4], mid = {0, 0};

    for (int k = 0; k < 4; k++) {
        const QuadBatch::Vertex v = grid_corner(quads, tiles[k][0], tiles[k][1], xoff, yoff);

        d[k] = {v.x, v.y};
        mid.x += v.x / 4.0f;
        mid.y += v.y / 4.0f;
    }
    quads.blend = stone.gpu ? Blend::Repeat : Blend::Normal;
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
            QuadBatch::Vertex corners[3];
            const P three[3] = {cut[0], cut[i], cut[i + 1]};

            for (int n = 0; n < 3;
                 n++) { /* it repeats over the canvas as behind the windows; black where it is missing */
                corners[n] = stone.gpu ? QuadBatch::Vertex{three[n].x,
                                                           three[n].y,
                                                           three[n].x / (float)stone.w,
                                                           three[n].y / (float)stone.h,
                                                           255,
                                                           255,
                                                           255,
                                                           255,
                                                           0}
                                       : QuadBatch::Vertex{three[n].x, three[n].y, 0.5f, 0.5f, 0, 0, 0, 255, 0};
            }
            quads.triangles(stone.gpu ? stone.gpu : white, corners);
        }
    }
    quads.blend = Blend::Normal;
}

float GpuRenderer::cycle_gamma(void)
{
    gamma_level += 250;
    if (gamma_level > 6000) {
        gamma_level = 5000;
    }
    return (float)gamma_level / 5000.0f;
}
