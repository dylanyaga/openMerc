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
#include "Common/spell_visuals.h"
#include "game/layout.h"
#include "gfx/shaders/sprite_shaders.h"

static const int MAX_VERTICES = 1 << 20; /* 174,762 quads a frame */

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

SDL_GPUTexture *GpuRenderer::make_texture(int w, int h, SDL_GPUTextureUsageFlags usage)
{
    SDL_GPUTextureCreateInfo info = {};

    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GetGPUSwapchainTextureFormat(device, window); /* the canvas and the sprites alike */
    info.usage = usage;
    info.width = (Uint32)w;
    info.height = (Uint32)h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return SDL_CreateGPUTexture(device, &info);
}

/* the sprites are RGBA bytes; the swapchain is often BGRA: the texture is made in that format and the pixels
   swapped when they go up, so one pipeline serves the canvas and the sprites */
static bool swapchain_is_bgra(SDL_GPUDevice *dev, SDL_Window *win)
{
    SDL_GPUTextureFormat f = SDL_GetGPUSwapchainTextureFormat(dev, win);

    return f == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM || f == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
}

static void upload_pixels(SDL_GPUDevice *dev, SDL_GPUTexture *tex, const unsigned char *rgba, int w, int h, bool bgra)
{
    SDL_GPUTransferBufferCreateInfo ti = {};
    SDL_GPUTransferBuffer *tb;
    unsigned char *map;
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUCopyPass *pass;
    SDL_GPUTextureTransferInfo src = {};
    SDL_GPUTextureRegion dst = {};
    size_t n = (size_t)w * h;

    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size = (Uint32)(n * 4);
    tb = SDL_CreateGPUTransferBuffer(dev, &ti);
    if (!tb) {
        return;
    }
    map = (unsigned char *)SDL_MapGPUTransferBuffer(dev, tb, false);
    if (map) {
        if (bgra) {
            for (size_t i = 0; i < n; i++) {
                map[i * 4 + 0] = rgba[i * 4 + 2];
                map[i * 4 + 1] = rgba[i * 4 + 1];
                map[i * 4 + 2] = rgba[i * 4 + 0];
                map[i * 4 + 3] = rgba[i * 4 + 3];
            }
        } else {
            memcpy(map, rgba, n * 4);
        }
        SDL_UnmapGPUTransferBuffer(dev, tb);
        cmd = SDL_AcquireGPUCommandBuffer(dev);
        pass = SDL_BeginGPUCopyPass(cmd);
        src.transfer_buffer = tb;
        dst.texture = tex;
        dst.w = (Uint32)w;
        dst.h = (Uint32)h;
        dst.d = 1;
        SDL_UploadToGPUTexture(pass, &src, &dst, false);
        SDL_EndGPUCopyPass(pass);
        SDL_SubmitGPUCommandBuffer(cmd);
    }
    SDL_ReleaseGPUTransferBuffer(dev, tb);
}

void GpuRenderer::make_canvas(void)
{
    if (canvas) {
        SDL_ReleaseGPUTexture(device, canvas);
    }
    canvas = make_texture(canvas_w, canvas_h, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
}

int GpuRenderer::init(int x, int y)
{
    SDL_GPUShader *vs, *fs;
    SDL_GPUGraphicsPipelineCreateInfo pi = {};
    SDL_GPUColorTargetDescription ctd = {};
    SDL_GPUVertexBufferDescription vb = {};
    SDL_GPUVertexAttribute attr[4] = {};
    SDL_GPUSamplerCreateInfo si = {};
    SDL_GPUBufferCreateInfo bi = {};
    SDL_GPUTransferBufferCreateInfo ti = {};
    const unsigned char px[4] = {255, 255, 255, 255};

    canvas_w = x;
    canvas_h = y;
    if (getenv("OPENMERC_GPU_DUMP")) {
        dump_at = atoi(getenv("OPENMERC_GPU_DUMP"));
    }
    sprites.assign((size_t)(MAXSPRITE), Sprite());
    vertices.reserve(1 << 16);

    window = (SDL_Window *)app().platform->video_init_gpu(x, y);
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
    /* the display paces the frames (vsync, always there); the game draws extra frames between its ticks */
    vsync = SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_VSYNC);

    vs = make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, sprite_vert_spv, sizeof(sprite_vert_spv), 0, 1);
    fs = make_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, sprite_frag_spv, sizeof(sprite_frag_spv), 1, 1);
    if (!vs || !fs) {
        snprintf(error, sizeof(error), "the shaders were refused: %s", SDL_GetError());
        return -5;
    }
    vb.slot = 0;
    vb.pitch = sizeof(Vertex);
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
    ctd.format = SDL_GetGPUSwapchainTextureFormat(device, window);
    ctd.blend_state.enable_blend = true; /* straight alpha */
    ctd.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    ctd.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    ctd.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    ctd.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    ctd.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    ctd.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    pi.vertex_shader = vs;
    pi.fragment_shader = fs;
    pi.vertex_input_state.vertex_buffer_descriptions = &vb;
    pi.vertex_input_state.num_vertex_buffers = 1;
    pi.vertex_input_state.vertex_attributes = attr;
    pi.vertex_input_state.num_vertex_attributes = 4;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.target_info.color_target_descriptions = &ctd;
    pi.target_info.num_color_targets = 1;
    pipeline = SDL_CreateGPUGraphicsPipeline(device, &pi);
    /* the glow adds to or takes from what is there; the canvas keeps its alpha */
    ctd.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    ctd.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    ctd.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    ctd.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    ctd.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    pipeline_add = SDL_CreateGPUGraphicsPipeline(device, &pi);
    ctd.blend_state.color_blend_op = SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
    pipeline_sub = SDL_CreateGPUGraphicsPipeline(device, &pi);
    ctd.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    ctd.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_COLOR;
    ctd.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    pipeline_mul = SDL_CreateGPUGraphicsPipeline(device, &pi);
    SDL_ReleaseGPUShader(device, vs);
    SDL_ReleaseGPUShader(device, fs);
    if (!pipeline || !pipeline_add || !pipeline_sub || !pipeline_mul) {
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
    bi.size = (Uint32)(MAX_VERTICES * sizeof(Vertex));
    vertex_buffer = SDL_CreateGPUBuffer(device, &bi);
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size = bi.size;
    transfer = SDL_CreateGPUTransferBuffer(device, &ti);

    white = make_texture(1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (!sampler || !vertex_buffer || !transfer || !white) {
        snprintf(error, sizeof(error), "GPU resources: %s", SDL_GetError());
        return -7;
    }
    upload_pixels(device, white, px, 1, 1, false);
    make_canvas();
    if (!canvas) {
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
    return app().platform->video_resize(w, h, integer_scale);
}

void GpuRenderer::deinit(void)
{
    if (device) {
        SDL_WaitForGPUIdle(device);
        for (Sprite &s : sprites) {
            if (s.texture) {
                SDL_ReleaseGPUTexture(device, s.texture);
            }
        }
        for (Sprite &s : borders) {
            if (s.texture) {
                SDL_ReleaseGPUTexture(device, s.texture);
            }
            s = Sprite();
        }
        if (iso_map.texture) {
            SDL_ReleaseGPUTexture(device, iso_map.texture);
            iso_map.texture = nullptr;
        }
        for (Sprite &s : stones) {
            if (s.texture) {
                SDL_ReleaseGPUTexture(device, s.texture);
            }
            s = Sprite();
        }
        if (white) {
            SDL_ReleaseGPUTexture(device, white);
        }
        if (canvas) {
            SDL_ReleaseGPUTexture(device, canvas);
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
        if (pipeline) {
            SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
        }
        for (SDL_GPUGraphicsPipeline *p : {pipeline_add, pipeline_sub, pipeline_mul}) {
            if (p) {
                SDL_ReleaseGPUGraphicsPipeline(device, p);
            }
        }
        if (window) {
            SDL_ReleaseWindowFromGPUDevice(device, window);
        }
        SDL_DestroyGPUDevice(device);
        device = nullptr;
    }
    sprites.clear();
    white = canvas = nullptr;
    window = nullptr;
    app().platform->video_deinit();
}

int GpuRenderer::isvisible(void)
{
    return app().platform->window_visible();
}

/* ---- sprites ---- */

/* sprite nr as a texture, loaded from gfx32/NNNNN.png when first wanted; NULL if it has none */
const GpuRenderer::Sprite *GpuRenderer::sprite(int nr)
{
    char path[256 + 32];

    if (nr <= 0 || nr >= (int)sprites.size()) {
        return nullptr;
    }
    snprintf(path, sizeof(path), "%sgfx32/%05d.png", app().data_dir, nr);
    return load_sprite(sprites[(size_t)nr], path);
}

/* sp's texture from the PNG at path, once (a missing file is not looked for again) */
const GpuRenderer::Sprite *GpuRenderer::load_sprite(Sprite &sp, const char *path, bool grey)
{
    SDL_Surface *s, *c;

    if (sp.tried) {
        return sp.texture ? &sp : nullptr;
    }
    sp.tried = true;
    s = SDL_LoadPNG(path);
    if (!s) {
        return nullptr;
    }
    c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!c) {
        return nullptr;
    }
    sp.w = c->w;
    sp.h = c->h;
    sp.texture = make_texture(sp.w, sp.h, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (sp.texture) {
        const unsigned char *p = (const unsigned char *)c->pixels;
        long long r = 0, g = 0, b = 0, n = 0;
        unsigned char *flat = (unsigned char *)malloc((size_t)sp.w * sp.h * 4);

        if (flat) { /* the surface rows may be padded */
            for (int y = 0; y < sp.h; y++) {
                memcpy(flat + (size_t)y * sp.w * 4, p + (size_t)y * c->pitch, (size_t)sp.w * 4);
            }
            for (size_t i = 0; i < (size_t)sp.w * sp.h; i++) {
                if (flat[i * 4 + 3]) {
                    r += flat[i * 4];
                    g += flat[i * 4 + 1];
                    b += flat[i * 4 + 2];
                    n++;
                }
            }
            if (n) {
                sp.avg = rgb((int)(r / n), (int)(g / n), (int)(b / n));
            }
            if (grey) { /* only the shading: the brightest channel of each pixel, in all three */
                for (size_t i = 0; i < (size_t)sp.w * sp.h; i++) {
                    unsigned char m = max(flat[i * 4], max(flat[i * 4 + 1], flat[i * 4 + 2]));

                    flat[i * 4] = flat[i * 4 + 1] = flat[i * 4 + 2] = m;
                }
            }
            upload_pixels(device, sp.texture, flat, sp.w, sp.h, swapchain_is_bgra(device, window));
            free(flat);
        }
    }
    SDL_DestroySurface(c);
    return sp.texture ? &sp : nullptr;
}

color_t GpuRenderer::get_avgcol(int nr)
{
    if (nr == SPR_EMPTY) { /* the unseen floor has no colour (in software it is all colour key): the minimap's
                              floors are only set where nothing is yet, so a colour here would block the real floor */
        return 0;
    }
    const Sprite *sp = sprite(nr);

    return sp ? sp->avg : 0;
}

/* ---- the frame's quads ---- */

void GpuRenderer::quad(SDL_GPUTexture *tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
                       color_t col, int alpha)
{
    const unsigned char r = (unsigned char)(col >> 16), g = (unsigned char)(col >> 8), b = (unsigned char)col;
    const unsigned char a = (unsigned char)alpha;
    const unsigned int f = fx_now;

    if (zoom_now_ != 1.0f) { /* the world, zoomed about its middle */
        x = zoom_cx_ + (x - zoom_cx_) * zoom_now_;
        y = zoom_cy_ + (y - zoom_cy_) * zoom_now_;
        w *= zoom_now_;
        h *= zoom_now_;
    }
    const Vertex q[6] = {{x, y, u0, v0, r, g, b, a, f},         {x + w, y, u1, v0, r, g, b, a, f},
                         {x, y + h, u0, v1, r, g, b, a, f},     {x + w, y, u1, v0, r, g, b, a, f},
                         {x + w, y + h, u1, v1, r, g, b, a, f}, {x, y + h, u0, v1, r, g, b, a, f}};

    if (vertices.size() + 6 > (size_t)MAX_VERTICES) {
        return;
    }
    if (batches.empty() || batches.back().texture != tex || batches.back().mode != mode_now) {
        batches.push_back({tex, (int)vertices.size(), 0, mode_now});
    }
    vertices.insert(vertices.end(), q, q + 6);
    batches.back().count += 6;
}

/* a whole texture w x h round the middle mx,my, turned by the angle whose sine and cosine are given (the quad's
   "up" ends up pointing along (sin_a, -cos_a)) */
void GpuRenderer::quad_turned(SDL_GPUTexture *tex, float mx, float my, float w, float h, float sin_a, float cos_a,
                              color_t col, int alpha)
{
    const unsigned char r = (unsigned char)(col >> 16), g = (unsigned char)(col >> 8), b = (unsigned char)col;
    const unsigned char a = (unsigned char)alpha;
    const unsigned int f = fx_now;
    float zw = w, zh = h;

    if (zoom_now_ != 1.0f) {
        mx = zoom_cx_ + (mx - zoom_cx_) * zoom_now_;
        my = zoom_cy_ + (my - zoom_cy_) * zoom_now_;
        zw *= zoom_now_;
        zh *= zoom_now_;
    }
    auto corner = [&](float lx, float ly, float u, float v) {
        lx *= zw / 2;
        ly *= zh / 2;
        return Vertex{mx + lx * cos_a - ly * sin_a, my + lx * sin_a + ly * cos_a, u, v, r, g, b, a, f};
    };
    const Vertex tl = corner(-1, -1, 0, 0), tr = corner(1, -1, 1, 0), bl = corner(-1, 1, 0, 1), br = corner(1, 1, 1, 1);
    const Vertex q[6] = {tl, tr, bl, tr, br, bl};

    if (vertices.size() + 6 > (size_t)MAX_VERTICES) {
        return;
    }
    if (batches.empty() || batches.back().texture != tex || batches.back().mode != mode_now) {
        batches.push_back({tex, (int)vertices.size(), 0, mode_now});
    }
    vertices.insert(vertices.end(), q, q + 6);
    batches.back().count += 6;
}

void GpuRenderer::world_zoom(float zoom, int cx, int cy)
{
    zoom_ = zoom_now_ = zoom;
    zoom_cx_ = (float)cx;
    zoom_cy_ = (float)cy;
}

void GpuRenderer::rect(int x, int y, int w, int h, color_t col, int alpha)
{
    if (w > 0 && h > 0) {
        quad(white, (float)x, (float)y, (float)w, (float)h, 0, 0, 1, 1, col, alpha);
    }
}

/* the part sx,sy,sw,sh (pixels) of sprite nr, stretched over x,y,w,h */
void GpuRenderer::sprite_part(const Sprite *sp, int sx, int sy, int sw, int sh, float x, float y, float w, float h,
                              color_t tint)
{
    if (!sp || sw < 1 || sh < 1) {
        return;
    }
    quad(sp->texture, x, y, w, h, (float)sx / (float)sp->w, (float)sy / (float)sp->h, (float)(sx + sw) / (float)sp->w,
         (float)(sy + sh) / (float)sp->h, tint, 255);
}

/* the part repeated over the rectangle, the last repeats cut off */
void GpuRenderer::sprite_repeat(const Sprite *sp, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h,
                                color_t tint)
{
    if (sw < 1 || sh < 1) {
        return;
    }
    for (int y = 0; y < h; y += sh) {
        for (int x = 0; x < w; x += sw) {
            int pw = min(sw, w - x), ph = min(sh, h - y);

            sprite_part(sp, sx, sy, pw, ph, (float)(dx + x), (float)(dy + y), (float)pw, (float)ph, tint);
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

    mode_now = 3;
    rect(xf, yf, xs, ys, rgb(85, 85, 85), 255);
    mode_now = 1;
    rect(xf, yf, xs, ys, rgb(r / 3, g / 3, b / 3), 255);
    mode_now = 0;
}

void GpuRenderer::sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h)
{
    sprite_repeat(sprite(nr), sx, sy, sw, sh, dx, dy, w, h, 0xFFFFFF);
}

/* the stone's own pictures (Resources/Graphics, copied to gfx32/): one 90 x 102 repeat each */
void GpuRenderer::border_rect(Border border, int dx, int dy, int w, int h)
{
    static const char *const name[5] = {"top", "bottom", "left", "right", "divider"};
    char path[256 + 32];
    Sprite &sp = borders[(int)border];

    snprintf(path, sizeof(path), "%sgfx32/%s%s.png", app().data_dir, border == Border::Divider ? "" : "border_",
             name[(int)border]);
    if (load_sprite(sp, path)) {
        sprite_repeat(&sp, 0, 0, sp.w, sp.h, dx, dy, w, h, 0xFFFFFF);
    }
}

void GpuRenderer::stone_rect(Stone stone, int dx, int dy, int w, int h)
{
    char path[256 + 32];
    Sprite &sp = stones[stone == Stone::Navy ? 1 : 0];

    snprintf(path, sizeof(path), "%sgfx32/stone_%s.png", app().data_dir, stone == Stone::Navy ? "navy" : "red");
    if (load_sprite(sp, path)) {
        sprite_repeat(&sp, 0, 0, sp.w, sp.h, dx, dy, w, h, 0xFFFFFF);
    }
}

void GpuRenderer::tile_sprite(int nr, int sx, int sy, int w, int h, int shade)
{
    const int grey = shade == 1 ? 191 : shade == 2 ? 128 : 255;

    sprite_repeat(sprite(nr), sx, sy, w, h, 0, 0, canvas_w, canvas_h, rgb(grey, grey, grey));
}

void GpuRenderer::copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff)
{
    const Sprite *sp = sprite(nr);
    int rx, ry;

    if (!sp) {
        return;
    }
    const int xs = sp->w / 32, ys = sp->h / 32;

    rx = (xpos / 2) + (ypos / 2) - (xs * 16) + 32 + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - ys * 32;
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }
    rx += xoff;
    ry += yoff;
    fx_now = (unsigned int)effect;
    if (lit_now) {
        /* the four light levels go in the effect word (left bits 12.., top 20.., bottom 24.., right 28..) */
        fx_now |= (1u << 18) | ((unsigned)lit_now[0] << 12) | ((unsigned)lit_now[1] << 20) |
                  ((unsigned)lit_now[2] << 24) | ((unsigned)lit_now[3] << 28);
    }
    if (reflect_wet_) { /* upside down below the feet (the sprite's bottom edge), a little squashed */
        fx_now |= (1u << 19) | (1u << 23);
        quad(sp->texture, (float)rx, (float)(ry + sp->h), (float)sp->w, (float)sp->h * 0.85f, 0, 1, 1, 0, 0xFFFFFF,
             reflect_wet_);
    } else {
        quad(sp->texture, (float)rx, (float)ry, (float)sp->w, (float)sp->h, 0, 0, 1, 1,
             look_tint_ ? (color_t)look_tint_ : 0xFFFFFF, look_alpha_ ? look_alpha_ : 255);
    }
    fx_now = 0;
}

void GpuRenderer::sprite_look(int alpha, unsigned int tint)
{
    look_alpha_ = alpha < 0 ? 0 : alpha > 255 ? 255 : alpha;
    look_tint_ = tint & 0xFFFFFF;
}

void GpuRenderer::reflect(int nr, int effect, int xpos, int ypos, int xoff, int yoff, int wet)
{
    reflect_wet_ = wet < 1 ? 1 : wet > 255 ? 255 : wet;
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
    const Sprite *sp = sprite(nr);

    if (sp) {
        fx_now = (unsigned int)effect;
        quad(sp->texture, (float)xpos, (float)ypos, (float)(sp->w * scale), (float)(sp->h * scale), 0, 0, 1, 1,
             0xFFFFFF, 255);
        fx_now = 0;
    }
}

/* the fonts (sprites 700..703): glyph c is 6 x 9 pixels at (c * 6, 1) */
void GpuRenderer::put_char(int xpos, int ypos, char font, int c)
{
    if (c < 32 || c > 127 || font < 0 || font > 3) {
        return;
    }
    sprite_part(sprite(700 + font), (c - 32) * 6, 1, 6, 9, (float)xpos, (float)ypos, 6, 9, 0xFFFFFF);
}

/* the fonts again, in a style: a quad of the glyph, as big as asked, tinted and made see-through */
void GpuRenderer::styled_char(int xpos, int ypos, int font, int c, const TextStyle &style)
{
    const Sprite *sp;
    int scale = style.scale < 1 ? 1 : min(style.scale, 8), alpha = max(0, min(255, style.alpha));

    if (c < 32 || c > 127 || font < 0 || font > 3 || !alpha) {
        return;
    }
    if (style.color == COL_FONT) {
        sp = sprite(700 + font);
    } else {
        char path[256 + 32];

        snprintf(path, sizeof(path), "%sgfx32/%05d.png", app().data_dir, 700 + font);
        sp = load_sprite(font_grey[font], path, true);
    }
    if (!sp) {
        return;
    }
    const float u0 = (float)((c - 32) * 6) / (float)sp->w, u1 = (float)((c - 32) * 6 + 6) / (float)sp->w;

    quad(sp->texture, (float)xpos, (float)ypos, (float)(6 * scale), (float)(9 * scale), u0, 1.0f / (float)sp->h, u1,
         10.0f / (float)sp->h, style.color == COL_FONT ? 0xFFFFFF : style.color, alpha);
}

void GpuRenderer::gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff)
{
    int rx, ry, len;

    len = (int)strlen(text);
    rx = (xpos / 2) + (ypos / 2) + 32 - ((len * 5) / 2) + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - 64;
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }
    rx += xoff;
    ry += yoff;
    if (zoom_ != 1.0f) {                             /* the name stays where it belongs but is not scaled */
        const float anchor = (float)((len * 5) / 2); /* the point over the character that the text is centred on */

        rx = (int)std::lround(zoom_cx_ + ((float)rx + anchor - zoom_cx_) * zoom_ - anchor);
        ry = (int)std::lround(zoom_cy_ + ((float)ry - zoom_cy_) * zoom_);
    }
    zoom_now_ = 1.0f;
    while (*text) {
        if (rx < 0 || rx > canvas_w - 7 || ry < 0 || ry > canvas_h - 10) {
            break;
        }
        put_char(rx, ry, (char)font, *text);
        text++;
        rx += 6;
    }
    zoom_now_ = zoom_;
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

void GpuRenderer::flip(void)
{
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUTexture *target = nullptr;
    SDL_GPUColorTargetInfo ct = {};
    SDL_GPURenderPass *pass;
    SDL_GPUBufferBinding bind = {};
    SDL_GPUTextureSamplerBinding tb = {};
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
    size_t canvas_batches = batches.size();

    if (!device) {
        return;
    }
    /* seconds, for the weather's drift. It wraps after 100000 s (27 hours) and everything that moves by it jumps
       then: that is long enough not to be seen, and the flakes' period of 4 s divides it. */
    gamma[2] = (float)(SDL_GetTicks() % 100000000ull) / 1000.0f;
    /* the wind: eased to what the server told, and the clouds carried by it */
    {
        const Uint64 now = SDL_GetTicks();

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
    quad(canvas, (float)px, (float)py, (float)pw, (float)ph, 0, 0, 1, 1, 0xFFFFFF, 255);

    cmd = SDL_AcquireGPUCommandBuffer(device);
    if (!cmd) {
        vertices.clear();
        batches.clear();
        return;
    }
    if (!vertices.empty()) {
        void *map = SDL_MapGPUTransferBuffer(device, transfer, true);
        SDL_GPUCopyPass *cp;

        if (map) {
            memcpy(map, vertices.data(), vertices.size() * sizeof(Vertex));
            SDL_UnmapGPUTransferBuffer(device, transfer);
            cp = SDL_BeginGPUCopyPass(cmd);
            src.transfer_buffer = transfer;
            dst.buffer = vertex_buffer;
            dst.size = (Uint32)(vertices.size() * sizeof(Vertex));
            SDL_UploadToGPUBuffer(cp, &src, &dst, true);
            SDL_EndGPUCopyPass(cp);
        }
    }
    bind.buffer = vertex_buffer;
    tb.sampler = sampler;

    /* 1: the game's quads into the canvas */
    ct.texture = canvas;
    ct.clear_color = {0, 0, 0, 1};
    ct.load_op = SDL_GPU_LOADOP_CLEAR;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, &bind, 1);
    size[0] = (float)canvas_w;
    size[1] = (float)canvas_h;
    SDL_PushGPUVertexUniformData(cmd, 0, size, sizeof(size));
    SDL_PushGPUFragmentUniformData(cmd, 0, gamma, sizeof(gamma));
    for (size_t i = 0; i < canvas_batches; i++) {
        tb.texture = batches[i].texture;
        tb.sampler = batches[i].mode == 4 ? sampler_repeat : sampler;
        SDL_BindGPUGraphicsPipeline(pass, batches[i].mode == 1   ? pipeline_add
                                          : batches[i].mode == 2 ? pipeline_sub
                                          : batches[i].mode == 3 ? pipeline_mul
                                                                 : pipeline);
        SDL_BindGPUFragmentSamplers(pass, 0, &tb, 1);
        SDL_DrawGPUPrimitives(pass, (Uint32)batches[i].count, 1, (Uint32)batches[i].first, 0);
    }
    SDL_EndGPURenderPass(pass);

    /* 2: the canvas on the window */
    if (SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &target, nullptr, nullptr) && target) {
        ct.texture = target;
        pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, pipeline);
        SDL_BindGPUVertexBuffers(pass, 0, &bind, 1);
        size[0] = (float)ww;
        size[1] = (float)wh;
        SDL_PushGPUVertexUniformData(cmd, 0, size, sizeof(size));
        SDL_PushGPUFragmentUniformData(cmd, 0, gamma, sizeof(gamma));
        tb.texture = canvas;
        SDL_BindGPUFragmentSamplers(pass, 0, &tb, 1);
        SDL_DrawGPUPrimitives(pass, 6, 1, (Uint32)(vertices.size() - 6), 0);
        SDL_EndGPURenderPass(pass);
    }
    SDL_SubmitGPUCommandBuffer(cmd);
    vertices.clear();
    batches.clear();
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
    const bool bgra = swapchain_is_bgra(device, window);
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
    snprintf(buf, len, "GPU display init failed with code %d.\n%s\nTry without -g (the software renderer).\n", -code,
             error);
}

int GpuRenderer::width(void)
{
    return canvas_w;
}

int GpuRenderer::height(void)
{
    return canvas_h;
}

/* ---- not drawn yet ---- */

void GpuRenderer::init_sprites(void)
{}
void GpuRenderer::invalidate_cache(void)
{}
void GpuRenderer::invalidate_alpha(void)
{}
void GpuRenderer::savescreen(void)
{
    want_dump = 1;
}
/* the glow is one 64 x 64 quad above the tile: the shader makes the tent, the tint says what each channel
   gets: nr's bits 1, 2, 4 add to red, green, blue and every bit takes half of that from the other two
   (the software renderer's order, without its clamping between the two steps) */
void GpuRenderer::alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff)
{
    int rx = (xpos / 2) + (ypos / 2) - (2 * 16) + 32 + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    int ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - 2 * 32;
    const int bits = ((nr & 1) ? 1 : 0) + ((nr & 2) ? 1 : 0) + ((nr & 4) ? 1 : 0);
    const float taken[3] = {bits / 2.0f, bits / 2.0f, bits / 2.0f}; /* green's 6 bits make its steps half as big */
    const int own[3] = {nr & 1, (nr >> 1) & 1, (nr >> 2) & 1};
    unsigned char add[3], sub[3];
    bool any_add = false, any_sub = false;

    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }
    rx += xoff;
    ry += yoff;
    for (int i = 0; i < 3; i++) {
        const float d = (float)own[i] - taken[i];

        add[i] = (unsigned char)(d > 0 ? d * 127.0f : 0);
        sub[i] = (unsigned char)(d < 0 ? -d * 127.0f : 0);
        any_add |= add[i] != 0;
        any_sub |= sub[i] != 0;
    }
    fx_now = 65536u | ((unsigned int)max(1, str) << 20);
    if (any_sub) {
        mode_now = 2;
        quad(white, (float)rx, (float)ry, 64, 64, 0, 0, 1, 1, rgb(sub[0], sub[1], sub[2]), 255);
    }
    if (any_add) {
        mode_now = 1;
        quad(white, (float)rx, (float)ry, 64, 64, 0, 0, 1, 1, rgb(add[0], add[1], add[2]), 255);
    }
    mode_now = 0;
    fx_now = 0;
}

/* the circle of runes on the floor under a spell's target: two rings with runes between them and a pentagram
   inside, lying flat (an ellipse twice as wide as tall) and turned by angle. It is drawn over the floor, not
   added to it, with a darker line under each bright one so it shows on pale floors too */
void GpuRenderer::rune_circle(float cx, float cy, float angle, float alpha, color_t core, color_t edge)
{
    if (alpha <= 0.0f) {
        return;
    }
    const float rx = 18.0f, ry = 9.0f, inner = 0.64f;
    const int a = (int)(alpha * 255.0f);
    auto line = [&](float xa, float ya, float xb, float yb, float wd, color_t col, int al) {
        const float dx = xb - xa, dy = yb - ya, len = sqrtf(dx * dx + dy * dy);
        if (len > 0.01f) {
            quad_turned(white, (xa + xb) / 2, (ya + yb) / 2, wd, len + 0.5f, dx / len, -dy / len, col, al);
        }
    };
    mode_now = 1; /* a faint light inside the circle */
    fx_now = 65536u | (1u << 26) | (1u << 28);
    quad(white, cx - rx - 4.0f, cy - ry - 3.0f, 2 * rx + 8, 2 * ry + 6, 0, 0, 1, 1, core, a / 5);
    mode_now = 0;
    fx_now = 0;
    for (int pass = 0; pass < 2; pass++) { /* the dark under-lines first, then the bright ones */
        const float wd = pass ? 1.0f : 2.2f;
        const color_t col = pass ? core : edge;
        const int al = pass ? a : a * 2 / 3;
        const int sides = 40;
        for (float r : {1.0f, inner}) {
            for (int i = 0; i < sides; i++) {
                const float p = 6.2831853f * (float)i / (float)sides, q = 6.2831853f * (float)(i + 1) / (float)sides;
                line(cx + rx * r * cosf(p), cy + ry * r * sinf(p), cx + rx * r * cosf(q), cy + ry * r * sinf(q), wd,
                     col, al);
            }
        }
        for (int i = 0; i < 5; i++) { /* the pentagram: every second corner of the five on the inner ring */
            const float p = angle + 6.2831853f * (float)i / 5.0f, q = angle + 6.2831853f * (float)(i + 2) / 5.0f;
            line(cx + rx * inner * cosf(p), cy + ry * inner * sinf(p), cx + rx * inner * cosf(q),
                 cy + ry * inner * sinf(q), wd, col, al);
        }
    }
    /* eight runes, 3 x 4 pixels each (a row per three bits, the top row first), going round with the star */
    static constexpr unsigned short runes[] = {05272, 02722, 05255, 07427, 02757, 06426, 07252, 04654};
    const int count = (int)(sizeof runes / sizeof runes[0]);
    for (int i = 0; i < count; i++) {
        const float p = angle + 6.2831853f * (float)i / (float)count;
        const float r = (1.0f + inner) / 2;
        const float x = floorf(cx + rx * r * cosf(p)) - 1.0f, y = floorf(cy + ry * r * sinf(p)) - 2.0f;
        for (int row = 0; row < 4; row++) {
            for (int column = 0; column < 3; column++) {
                if (runes[i] & (1u << ((3 - row) * 3 + (2 - column)))) {
                    quad(white, x + (float)column, y + (float)row, 1, 1, 0, 0, 1, 1, core, a);
                }
            }
        }
    }
}

/* a spell's picture round the character (Common/spell_visuals.h), two seconds in all. It is drawn in two passes,
   behind the character (front == false) and in front of it.
   A circle of runes with a pentagram turns on the floor under the character, and sparks of light with tails rise
   straight up all round it in a soft glow. On who a harmful spell hits, the circle hangs above the character's head
   and the sparks fall from it. Each kind has its colours in the table below. Stun also has thin electricity round the
   body, Blast a small ball of fire bursting on the chest. */
void GpuRenderer::spell_outline(int body, int xpos, int ypos, int xoff, int yoff, float alpha, color_t inner,
                                color_t outer)
{
    const Sprite *sp = sprite(body);
    if (!sp || alpha <= 0.0f) {
        return;
    }
    /* where copysprite puts the sprite */
    const int xs = sp->w / 32, ys = sp->h / 32;
    int rx = (xpos / 2) + (ypos / 2) - (xs * 16) + 32 + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    int ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - ys * 32;
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }
    rx += xoff;
    ry += yoff;
    /* its shape in one colour, pushed a few pixels out all round: a faint wide edge, then a bright thin one */
    mode_now = 0;
    fx_now = 65536u | (1u << 26) | (1u << 29);
    for (int ring = 3; ring >= 1; ring--) {
        const int steps = ring == 1 ? 8 : 16;
        const int a = (int)(alpha * (ring == 1 ? 150.0f : ring == 2 ? 50.0f : 22.0f));
        for (int i = 0; i < steps; i++) {
            const float p = 6.2831853f * (float)i / (float)steps;
            quad(sp->texture, (float)rx + (float)ring * cosf(p), (float)ry + (float)ring * sinf(p), (float)sp->w,
                 (float)sp->h, 0, 0, 1, 1, ring == 1 ? inner : outer, a);
        }
    }
    fx_now = 0;
}

void GpuRenderer::spell_visual(int kind, int age16, bool front, int xpos, int ypos, int xoff, int yoff, int body)
{
    /* a good spell's caster: the circle and sparks in its colour, nothing else */
    const bool casting = (kind & SPELL_VISUAL_CASTER) != 0;
    kind &= ~SPELL_VISUAL_CASTER;
    if (kind <= SPELL_VISUAL_NONE || kind > SPELL_VISUAL_SKUA_SUMMON || kind == SPELL_VISUAL_BLAST_KILL) {
        return;
    }
    int rx = (xpos / 2) + (ypos / 2) - (2 * 16) + 32 + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    int ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - 2 * 32;
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }
    rx += xoff;
    ry += yoff;

    const float t = (float)age16 / (16.0f * 18.0f); /* seconds */
    auto ramp = [](float a, float b, float x) {
        return x <= a ? 0.0f : x >= b ? 1.0f : (x - a) / (b - a);
    };
    const float cx = (float)rx + 32.0f;

    /* a ghost's transfer has no circle and no sparks, only its wisps */
    if (kind == SPELL_VISUAL_TRANSFER || kind == SPELL_VISUAL_GHOST_LEAVE) {
        const color_t pale = 0x90E8D8, white_pale = 0xF4FFFC;
        if (kind == SPELL_VISUAL_TRANSFER && !front) {
            const float lit = ramp(0.7f, 1.1f, t) * (1.0f - ramp(1.5f, 2.0f, t));
            spell_outline(body, xpos, ypos, xoff, yoff, lit, white_pale, pale);
        }
        spell_extra(kind, front, (float)rx, (float)ry, t, pale, white_pale);
        return;
    }

    /* All are built alike, each kind in its own colour: a circle of runes, a soft glow round the character and
       sparks. On who a harmful spell hits they are turned over: the circle hangs above the head and the sparks fall
       from it, while the others' lie on the floor and the sparks rise. */
    const bool falls = kind == SPELL_VISUAL_CURSE || kind == SPELL_VISUAL_STUN || kind == SPELL_VISUAL_BLAST ||
                       kind == SPELL_VISUAL_DISPEL_HARM || kind == SPELL_VISUAL_WARCRY_HIT ||
                       kind == SPELL_VISUAL_UNDEAD_HIT || kind == SPELL_VISUAL_PURPLE || kind == SPELL_VISUAL_SKUA;
    /* the circle's lines and their under-lines, the glow, the sparks' tails, light and heads; shade is taken out of
       the ground under the glow first, so a harmful spell's colour holds on grass and a pale floor (0 = none) */
    struct Look {
        color_t core, edge, glow, tail, light, head, shade;
    };
    /* by kind */
    static constexpr Look looks[] = {
            {},
            {0xC0C8D0, 0x384048, 0x8890A0, 0x9098A8, 0xA8B0C0, 0xF0F4F8, 0},        /* Protect: silver */
            {0xB0E4FF, 0x085888, 0x50C0FF, 0x40B0F0, 0x60C8FF, 0xECF8FF, 0},        /* Bless: light blue */
            {0xFF6834, 0x740C00, 0xFF3C10, 0xF03408, 0xFF4414, 0xFFD8C4, 0},        /* Enhance: red orange */
            {0xFF4838, 0x500000, 0xFF2418, 0xD81808, 0xFF3018, 0xFFC0B0, 0x509090}, /* Curse: red */
            {0x60F8F0, 0x004850, 0x18D8D8, 0x10C0C8, 0x20E8E8, 0xE0FFFF, 0x905050}, /* Stun: teal */
            {0xFFA828, 0x602800, 0xFF8800, 0xF07800, 0xFF9408, 0xFFE8B0, 0x406090}, /* Blast: fiery orange */
            {0xFF4838, 0x500000, 0xFF2418, 0xD81808, 0xFF3018, 0xFFC0B0, 0x509090}, /* who casts Curse */
            {0xFFF8A8, 0x686028, 0xFFF280, 0xF0E270, 0xFFF690, 0xFFFDE8, 0},        /* Light: pale yellow */
            {0xB86034, 0x341004, 0x8C3C14, 0x803410, 0x944418, 0xE8AC88, 0},        /* Magic Shield: dark copper */
            {0xC890FF, 0x34087C, 0x8830FF, 0x9040F0, 0x9848FF, 0xF0E0FF, 0},        /* Identify: violet */
            {0xFF80E0, 0x6C0458, 0xFF20C0, 0xE818B0, 0xFF30C8, 0xFFE0F6, 0},        /* Recall: magenta */
            {0xFFC828, 0x684400, 0xF0A810, 0xE09808, 0xFFB418, 0xFFF0B8, 0},        /* Guardian Angel: gold */
            {0x80FF90, 0x046018, 0x20E048, 0x18C840, 0x30F058, 0xE4FFE8, 0},        /* Heal: green */
            {0x8C90FF, 0x10106C, 0x2830E0, 0x3038D8, 0x3840F0, 0xD8DCFF, 0},        /* Dispel Magic: indigo */
            {0x60F8F0, 0x004850, 0x18D8D8, 0x10C0C8, 0x20E8E8, 0xE0FFFF, 0x905050}, /* who casts Stun */
            {0xFFA828, 0x602800, 0xFF8800, 0xF07800, 0xFF9408, 0xFFE8B0, 0x406090}, /* who casts Blast */
            {0xB8F020, 0x304800, 0x80C808, 0x70B000, 0x90D810, 0xECFFC0, 0x704090}, /* a Dispel that harms: acid lime */
            {0xB8F020, 0x304800, 0x80C808, 0x70B000, 0x90D810, 0xECFFC0, 0x704090}, /* who casts it */
            {0xFF80E0, 0x6C0458, 0xFF20C0, 0xE818B0, 0xFF30C8, 0xFFE0F6, 0},        /* Recall's arrival: magenta */
            {0xD8FFF4, 0x385850, 0x90D8C8, 0x98D0C0, 0xB0F0E0, 0xF4FFFC, 0x403028}, /* a new ghost: pale */
            {0xF0D098, 0x584018, 0xD0A050, 0xC09048, 0xD8A858, 0xFFF0D0, 0x304060}, /* Warcry: brass */
            {}, /* Blast's kill, the transfer and the ghost's leaving: no circle */
            {},
            {},
            {0xFF6080, 0x500018, 0xE81848, 0xC81038, 0xF02050, 0xFFC8D4, 0x508080}, /* a warcry's victim: crimson */
            {}, /* where a teleport left: drawn as Recall */
            {0xB0C850, 0x283000, 0x789018, 0x6C8410, 0x86A020, 0xE0EAA8, 0x804880}, /* who uses the staff */
            {0xB0C850, 0x283000, 0x789018, 0x6C8410, 0x86A020, 0xE0EAA8, 0x804880}, /* an undead it hits */
            {}, /* the staff's kill: drawn as its hit */
            {0x9848C8, 0x180028, 0x580C90, 0x500880, 0x6814A0, 0xC8A0E8,
             0x60A060}, /* a priest's killer, turning purple: dark purple */
            {0xD8B8FF, 0x483070, 0xB080F0, 0xA878E8, 0xBC90F8, 0xF4ECFF, 0},        /* a shrine's mana: light purple */
            {0x5080FF, 0x081860, 0x2048D8, 0x1C40C8, 0x2854E8, 0xB8CCFF, 0x606030}, /* back to Skua: royal blue */
            {0x5080FF, 0x081860, 0x2048D8, 0x1C40C8, 0x2854E8, 0xB8CCFF, 0},        /* calling on Skua */
            {0x5080FF, 0x081860, 0x2048D8, 0x1C40C8, 0x2854E8, 0xB8CCFF, 0x403010}, /* a Shadow of Peace comes */
    };
    static_assert(sizeof looks / sizeof looks[0] == SPELL_VISUAL_SKUA_SUMMON + 1);
    const Look &look = looks[kind];
    const float circle = ramp(0.0f, 0.3f, t) * (1.0f - ramp(1.5f, 2.0f, t));
    if (!front && !falls) {
        rune_circle(cx, (float)ry + 56.0f, 0.9f * t, circle, look.core, look.edge);
    }

    /* the circle's glow and the sparks */
    const float shown = ramp(0.0f, 0.3f, t) * (1.0f - ramp(1.5f, 2.0f, t));
    if (shown > 0.0f) { /* the glow the sparks move in */
        const int al = (int)(shown * (front ? 0.12f : 0.4f) * 255.0f);
        fx_now = 65536u | (1u << 26) | (1u << 28);
        if (look.shade) {
            mode_now = 2;
            quad(white, cx - 22.0f, (float)ry - 8.0f, 44, 76, 0, 0, 1, 1, look.shade, al);
        }
        mode_now = 1;
        quad(white, cx - 22.0f, (float)ry - 8.0f, 44, 76, 0, 0, 1, 1, look.glow, al);
    }
    mode_now = 0;
    fx_now = 0;
    auto rnd = [](unsigned int a, unsigned int b) {
        unsigned int h = a * 73856093u ^ b * 19349663u;
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        return (float)(h & 1023u) / 1023.0f;
    };
    const int sparks = 28;
    for (int i = 0; i < sparks; i++) {
        /* each spark has its own spot on the floor, starting time, speed and length */
        const float ang = 6.2831853f * ((float)i + 0.7f * rnd((unsigned)i, 1u)) / (float)sparks * 11.0f;
        const float depth = sinf(ang);
        if ((depth > 0.0f) != front) {
            continue;
        }
        const float born = 1.25f * (float)i / (float)sparks, life = 0.55f + 0.25f * rnd((unsigned)i, 2u);
        const float u = (t - born) / life; /* 0..1 on its way */
        if (u <= 0.0f || u >= 1.0f) {
            continue;
        }
        const float r = 9.0f + 13.0f * rnd((unsigned)i, 3u);
        const float x = floorf(cx + r * cosf(ang));
        const float ground = (float)ry + 56.0f + 0.5f * r * depth, above = (float)ry + 2.0f + 0.5f * r * depth;
        const float from = falls ? above : ground;
        const float way = falls ? ground - above : 34.0f + 22.0f * rnd((unsigned)i, 4u); /* how far it goes */
        const float y = floorf(falls ? from + u * way : from - u * way);
        const float al = ramp(0.0f, 0.12f, u) * (1.0f - ramp(0.6f, 1.0f, u)) * (front ? 1.0f : 0.75f) * 255.0f;
        const float tail = std::min(fabsf(y - from), 7.0f + 6.0f * rnd((unsigned)i, 5u));
        const int parts = 4;
        for (int k = 0; k < parts; k++) { /* the tail behind the head, fainter the further from it */
            const float len = tail / (float)parts, fade = 1.0f - (float)k / (float)parts;
            const float part = falls ? y - (float)(k + 1) * len : y + 2.0f + (float)k * len;
            quad(white, x, part, 1, len, 0, 0, 1, 1, look.tail, (int)(al * fade * 0.85f));
        }
        mode_now = 1;
        fx_now = 65536u | (1u << 26) | (1u << 28);
        quad(white, x - 3.0f, y - 3.0f, 7, 8, 0, 0, 1, 1, look.light, (int)(al * 0.55f));
        mode_now = 0;
        fx_now = 0;
        quad(white, x, y, 1, 2, 0, 0, 1, 1, look.head, (int)al); /* the bright head */
    }
    if (falls && front) {
        rune_circle(cx, (float)ry + 2.0f, 0.9f * t, circle, look.core, look.edge);
    }

    /* a pseudo-random number 0..1 from three small integers (the same on every client) */
    auto noise = [](unsigned int a, unsigned int b, unsigned int c) {
        unsigned int h = a * 73856093u ^ b * 19349663u ^ c * 83492791u;
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        return (float)(h & 1023u) / 1023.0f;
    };
    if (kind == SPELL_VISUAL_STUN) { /* thin electricity crackling round the body */
        const float alive = ramp(0.0f, 0.1f, t) * (1.0f - ramp(1.6f, 2.0f, t));
        const unsigned int beat = (unsigned int)age16 >> 4; /* the arcs jump to a new shape every tick */
        const int arcs = 4, parts = 10;
        for (int a = 0; a < arcs; a++) {
            /* a broken ring round the body at its own height, starting somewhere new each tick */
            const float height = (float)ry + 16.0f + 12.0f * (float)a + 6.0f * (noise(beat, (unsigned)a, 1u) - 0.5f);
            const float from = 6.2831853f * noise(beat, (unsigned)a, 2u);
            const float span = 2.0f + 2.2f * noise(beat, (unsigned)a, 3u);
            const float tilt = 8.0f * (noise(beat, (unsigned)a, 4u) - 0.5f);
            float px = 0.0f, py = 0.0f, pd = 0.0f;
            for (int k = 0; k <= parts; k++) {
                const float ang = from + span * (float)k / (float)parts;
                const float jag = noise(beat, (unsigned)a, 10u + (unsigned)k) - 0.5f;
                const float x = cx + (14.0f + 5.0f * jag) * cosf(ang);
                const float y = height + 5.0f * sinf(ang) + tilt * cosf(ang) +
                                6.0f * (noise(beat, (unsigned)a, 30u + (unsigned)k) - 0.5f);
                const float depth = sinf(ang);
                if (k > 0 && ((depth + pd) > 0.0f) == front) {
                    const float dx = x - px, dy = y - py, len = sqrtf(dx * dx + dy * dy);
                    if (len > 0.01f) {
                        const float lit = alive * (front ? 1.0f : 0.6f);
                        quad_turned(white, (px + x) / 2, (py + y) / 2, 2.6f, len + 1.0f, dx / len, -dy / len, look.glow,
                                    (int)(lit * 40.0f));
                        quad_turned(white, (px + x) / 2, (py + y) / 2, 1.0f, len + 0.5f, dx / len, -dy / len, look.head,
                                    (int)(lit * 120.0f));
                    }
                }
                px = x;
                py = y;
                pd = depth;
            }
        }
    }
    if ((kind == SPELL_VISUAL_BLAST || kind == SPELL_VISUAL_UNDEAD_HIT) && front) {
        /* a small ball of fire bursts open on the chest; the Staff of Kill Undead's is sickly green */
        const bool sickly = kind == SPELL_VISUAL_UNDEAD_HIT;
        const float p = ramp(0.0f, 1.1f, t); /* the burst's progress */
        const float chest = (float)ry + 34.0f;
        /* the scorch: the ground under the character darkens and glows orange, then dies down */
        const float scorch = ramp(0.0f, 0.08f, t) * (1.0f - ramp(0.2f, 1.4f, t));
        if (scorch > 0.0f) {
            fx_now = 65536u | (1u << 26) | (1u << 28);
            mode_now = 2;
            quad(white, cx - 14.0f, (float)ry + 48.0f, 28, 13, 0, 0, 1, 1, 0x305060, (int)(scorch * 200.0f));
            mode_now = 1;
            quad(white, cx - 14.0f, (float)ry + 48.0f, 28, 13, 0, 0, 1, 1, sickly ? 0x689010 : 0xFF5010,
                 (int)(scorch * 90.0f));
        }
        mode_now = 0; /* the ball is drawn over the ground, not added to it, so it stays fire on a pale floor */
        if (p < 1.0f) {
            fx_now = 65536u | (1u << 26) | (1u << 30) | ((unsigned int)(p * 63.0f) << 20);
            quad(white, cx - 20.0f, chest - 20.0f, 40, 40, 0, 0, 1, 1, sickly ? 0x00FF00 : 0xFFFFFF, 255);
        }
        /* sparks thrown outward that fall back */
        fx_now = 0;
        for (int i = 0; i < 10; i++) {
            const float ang = 6.2831853f * noise((unsigned)i, 1u, 0u),
                        speed = 22.0f + 26.0f * noise((unsigned)i, 2u, 0u);
            const float life = 0.45f + 0.35f * noise((unsigned)i, 3u, 0u);
            const float u = t - 0.03f;
            if (u <= 0.0f || u >= life) {
                continue;
            }
            const float vx = cosf(ang) * speed, vy = sinf(ang) * speed * 0.7f - 16.0f;
            const float x = cx + vx * u, y = chest + vy * u + 45.0f * u * u; /* gravity */
            const float fade = 1.0f - ramp(0.5f * life, life, u);
            const float sx = vx, sy = vy + 90.0f * u, sl = sqrtf(sx * sx + sy * sy) + 0.01f;
            quad_turned(white, x, y, 1.2f, 3.5f, sx / sl, -sy / sl, sickly ? 0x98C020 : 0xFF8A1C, (int)(fade * 255.0f));
        }
    }
    mode_now = 0;
    fx_now = 0;
    if (!front && !casting &&
        (kind == SPELL_VISUAL_PROTECT || kind == SPELL_VISUAL_ENHANCE || kind == SPELL_VISUAL_MSHIELD ||
         kind == SPELL_VISUAL_GUARDIAN || kind == SPELL_VISUAL_LIGHT || kind == SPELL_VISUAL_BLESS)) {
        const float alive = ramp(0.0f, 0.2f, t) * (1.0f - ramp(1.5f, 2.0f, t));
        spell_outline(body, xpos, ypos, xoff, yoff, alive * (0.85f + 0.15f * sinf(7.0f * t)), look.core, look.glow);
    }
    if (!casting) {
        spell_extra(kind, front, (float)rx, (float)ry, t, look.glow, look.head);
    }
}

void GpuRenderer::spell_extra(int kind, bool front, float rx, float ry, float t, color_t glow, color_t head)
{
    const float cx = rx + 32.0f, feet = ry + 56.0f, chest = ry + 32.0f, tau = 6.2831853f;
    auto ramp = [](float a, float b, float x) {
        return x <= a ? 0.0f : x >= b ? 1.0f : (x - a) / (b - a);
    };
    auto noise = [](unsigned int a, unsigned int b) {
        unsigned int h = a * 73856093u ^ b * 19349663u;
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        return (float)(h & 1023u) / 1023.0f;
    };
    const float alive = ramp(0.0f, 0.15f, t) * (1.0f - ramp(1.7f, 2.0f, t));
    auto bar = [&](float xa, float ya, float xb, float yb, float wd, color_t col, float al) {
        const float dx = xb - xa, dy = yb - ya, len = sqrtf(dx * dx + dy * dy);
        if (len > 0.01f && al > 0.0f) {
            quad_turned(white, (xa + xb) / 2, (ya + yb) / 2, wd, len + 0.5f, dx / len, -dy / len, col,
                        (int)(std::min(al, 1.0f) * 255.0f));
        }
    };
    /* a thin bright line in a faint wide one */
    auto line = [&](float xa, float ya, float xb, float yb, float al) {
        bar(xa, ya, xb, yb, 2.8f, glow, al * 0.4f);
        bar(xa, ya, xb, yb, 1.1f, head, al);
    };
    auto dot = [&](float x, float y, float w, float h, color_t col, float al) {
        if (al > 0.0f) {
            quad(white, x - w / 2, y - h / 2, w, h, 0, 0, 1, 1, col, (int)(std::min(al, 1.0f) * 255.0f));
        }
    };
    auto blob = [&](float x, float y, float w, float h, color_t col, float al) {
        mode_now = 1;
        fx_now = 65536u | (1u << 26) | (1u << 28);
        dot(x, y, w, h, col, al);
        mode_now = 0;
        fx_now = 0;
    };
    /* a level ring round the middle (x, y); only the half of this pass */
    auto ring = [&](float x, float y, float radx, float rady, float al) {
        const int sides = 28;
        for (int i = 0; i < sides; i++) {
            const float p = tau * (float)i / (float)sides, q = tau * (float)(i + 1) / (float)sides;
            if ((sinf((p + q) / 2) > 0.0f) == front) {
                line(x + radx * cosf(p), y + rady * sinf(p), x + radx * cosf(q), y + rady * sinf(q), al);
            }
        }
    };

    switch (kind) {
    case SPELL_VISUAL_IDENTIFY: { /* a ring scans head to feet and back */
        const float down = ramp(0.0f, 0.55f, t) - ramp(0.55f, 1.1f, t);
        if (t < 1.15f) {
            const float y = ry + 6.0f + 50.0f * down;
            ring(cx, y, 15.0f, 5.0f, 1.0f);
            blob(cx, y, 34, 8, glow, 0.35f);
        }
        break;
    }
    case SPELL_VISUAL_RECALL: { /* streaks spiral in and up into a column */
        for (int s = 0; s < 3; s++) {
            float px = 0, py = 0, pd = 0;
            for (int k = 0; k <= 12; k++) {
                const float u = std::max(0.0f, ramp(0.0f, 1.2f, t) - 0.03f * (float)(12 - k));
                const float a = 9.0f * u + tau * (float)s / 3.0f + 3.0f * t;
                const float r = 24.0f * (1.0f - u) + 4.0f;
                const float x = cx + r * cosf(a), y = feet - 52.0f * u + 0.4f * r * sinf(a), d = sinf(a);
                if (k > 0 && (d + pd > 0.0f) == front) {
                    line(px, py, x, y, alive * (float)k / 12.0f);
                }
                px = x;
                py = y;
                pd = d;
            }
        }
        const float column = ramp(1.0f, 1.3f, t) * (1.0f - ramp(1.6f, 2.0f, t));
        if (front) {
            blob(cx, ry + 16.0f, 16, 96, glow, column);
            blob(cx, ry + 16.0f, 5, 90, head, column);
        }
        break;
    }
    case SPELL_VISUAL_RECALL_ARRIVE: { /* a column of light closes up and a ring spreads over the floor */
        const float out = ramp(0.0f, 0.8f, t);
        ring(cx, feet, 4.0f + 30.0f * out, 2.0f + 15.0f * out, 1.0f - ramp(0.4f, 0.9f, t));
        const float column = 1.0f - ramp(0.1f, 0.7f, t);
        if (front) {
            blob(cx, ry + 10.0f, 4 + 36 * column, 110, glow, column);
            blob(cx, ry + 10.0f, 2 + 10 * column, 100, head, column);
        }
        break;
    }
    case SPELL_VISUAL_HEAL: /* one pulse from the chest */
        if (front) {
            const float pulse = ramp(0.0f, 0.5f, t);
            blob(cx, chest, 8 + 44 * pulse, 8 + 44 * pulse, glow, (1.0f - pulse) * 0.9f);
        }
        break;
    case SPELL_VISUAL_DISPEL:
    case SPELL_VISUAL_DISPEL_HARM: { /* a ring bursts outward and breaks apart */
        const float out = ramp(0.1f, 1.3f, t), apart = ramp(0.3f, 1.2f, t);
        const float al = ramp(0.0f, 0.1f, t) * (1.0f - ramp(1.0f, 1.6f, t));
        const int pieces = 18;
        for (int i = 0; i < pieces; i++) {
            /* each piece drifts its own way off the ring and shortens, so gaps open between them */
            const float mid = tau * ((float)i + 0.5f) / (float)pieces;
            if ((sinf(mid) > 0.0f) != front) {
                continue;
            }
            const float half = tau / (float)pieces * 0.5f * (1.0f - 0.65f * apart);
            const float r = 6.0f + 30.0f * out + 9.0f * apart * (noise((unsigned)i, 11u) - 0.5f);
            const float lift = 12.0f * apart * (noise((unsigned)i, 12u) - 0.5f);
            const float turn = 0.7f * apart * (noise((unsigned)i, 13u) - 0.5f);
            const float mx = cx + r * cosf(mid), my = chest + lift + 0.4f * r * sinf(mid);
            float px = 0, py = 0;
            for (int k = 0; k <= 2; k++) {
                const float a = mid + half * (float)(k - 1);
                const float ox = cx + r * cosf(a) - mx, oy = chest + lift + 0.4f * r * sinf(a) - my;
                const float x = mx + ox * cosf(turn) - oy * sinf(turn), y = my + ox * sinf(turn) + oy * cosf(turn);
                if (k > 0) {
                    bar(px, py, x, y, 3.4f, glow, al * 0.55f);
                    bar(px, py, x, y, 1.4f, head, al);
                }
                px = x;
                py = y;
            }
        }
        break;
    }
    case SPELL_VISUAL_CURSE: /* dark tendrils climb from the floor and coil round the legs */
        for (int s = 0; s < 4; s++) {
            float px = 0, py = 0, pd = 0;
            const int parts = 16;
            const float grow = ramp(0.1f, 1.0f, t) * (1.0f - ramp(1.6f, 2.0f, t));
            for (int k = 0; k <= parts; k++) {
                const float u = grow * (float)k / (float)parts;
                const float a = tau * (float)s / 4.0f + 4.5f * u + 0.3f * sinf(5.0f * t + 7.0f * u);
                const float r = 20.0f - 11.0f * u;
                const float x = cx + r * cosf(a), y = feet + 3.0f - 30.0f * u + 0.4f * r * sinf(a), d = sinf(a);
                if (k > 0 && (d + pd > 0.0f) == front) {
                    const float thick = 3.6f - 2.4f * (float)k / (float)parts;
                    bar(px, py, x, y, thick + 1.2f, 0xC01008, 0.3f);
                    bar(px, py, x, y, thick, 0x180004, 0.45f);
                }
                px = x;
                py = y;
                pd = d;
            }
        }
        break;
    case SPELL_VISUAL_GHOST: /* pale wisps spiral up into the new ghost */
    case SPELL_VISUAL_SKUA_SUMMON:
        for (int i = 0; i < 9; i++) {
            const float born = 0.13f * (float)i, u = (t - born) / 0.8f;
            if (u <= 0.0f || u >= 1.0f) {
                continue;
            }
            float px = 0, py = 0, pd = 0;
            for (int k = 0; k <= 7; k++) {
                const float v = std::max(0.0f, u - 0.035f * (float)(7 - k));
                const float a = tau * (float)(i % 3) / 3.0f + 8.0f * v + 0.2f * (float)i;
                const float r = 24.0f * (1.0f - v) + 3.0f;
                const float x = cx + r * cosf(a), y = feet - 46.0f * v + 0.4f * r * sinf(a), d = sinf(a);
                if (k > 0 && (d + pd > 0.0f) == front) {
                    const float al = (1.0f - ramp(0.8f, 1.0f, u)) * (float)k / 7.0f;
                    bar(px, py, x, y, 0.6f + 0.5f * (float)k, 0x286058, al * 0.55f);
                    bar(px, py, x, y, 0.2f + 0.3f * (float)k, head, al * 0.9f);
                }
                px = x;
                py = y;
                pd = d;
            }
        }
        break;
    case SPELL_VISUAL_TRANSFER: /* wisps stream in from all round to the chest, then a pulse */
        for (int i = 0; i < 22; i++) {
            const float a = tau * noise((unsigned)i, 31u);
            const float u = (t - 0.04f * (float)i) / 0.6f;
            if (u <= 0.0f || u >= 1.0f || (sinf(a) > 0.0f) != front) {
                continue;
            }
            const float far = 34.0f + 20.0f * noise((unsigned)i, 32u);
            const float sx = cx + far * cosf(a), sy = chest - 34.0f * noise((unsigned)i, 33u) + 0.4f * far * sinf(a);
            float px = 0, py = 0;
            for (int k = 0; k <= 5; k++) {
                const float v = std::max(0.0f, u - 0.05f * (float)(5 - k));
                const float in = v * v; /* faster as it nears */
                const float x = sx + (cx - sx) * in + 9.0f * sinf(3.14159f * in) * sinf(a);
                const float y = sy + (chest - sy) * in;
                if (k > 0) {
                    const float al = ramp(0.0f, 0.25f, u) * (float)k / 5.0f;
                    bar(px, py, x, y, 0.8f + 0.6f * (float)k, 0x286058, al * 0.35f);
                    bar(px, py, x, y, 0.3f + 0.3f * (float)k, head, al * 0.75f);
                }
                px = x;
                py = y;
            }
        }
        if (front) {
            const float pulse = ramp(0.9f, 1.4f, t);
            if (pulse > 0.0f && pulse < 1.0f) {
                blob(cx, chest, 10 + 46 * pulse, 14 + 50 * pulse, glow, 1.0f - pulse);
            }
        }
        break;
    case SPELL_VISUAL_GHOST_LEAVE: /* the ghost goes up and away in wisps */
        if (front) {
            blob(cx, chest, 28, 56, glow, 0.7f * (1.0f - ramp(0.1f, 1.0f, t)));
        }
        for (int i = 0; i < 16; i++) {
            const float u = (t - 0.06f * (float)i) / 0.9f;
            const float a = tau * noise((unsigned)i, 41u) + 5.0f * u;
            if (u <= 0.0f || u >= 1.0f || (sinf(a) > 0.0f) != front) {
                continue;
            }
            const float base = feet - 30.0f * noise((unsigned)i, 42u);
            float px = 0, py = 0;
            for (int k = 0; k <= 6; k++) {
                const float v = std::max(0.0f, u - 0.04f * (float)(6 - k));
                const float x = cx + (6.0f + 12.0f * v) * cosf(a - 5.0f * (u - v));
                const float y = base - 80.0f * v;
                if (k > 0) {
                    const float al = (1.0f - ramp(0.6f, 1.0f, u)) * (float)k / 6.0f;
                    bar(px, py, x, y, 0.8f + 0.5f * (float)k, 0x286058, al * 0.35f);
                    bar(px, py, x, y, 0.3f + 0.3f * (float)k, head, al * 0.75f);
                }
                px = x;
                py = y;
            }
        }
        break;
    case SPELL_VISUAL_WARCRY:     /* rings of sound spread out at shoulder height */
    case SPELL_VISUAL_WARCRY_HIT: /* on who is frightened they close in */
        for (int i = 0; i < 3; i++) {
            const float u = (t - 0.22f * (float)i) / 0.9f;
            if (u > 0.0f && u < 1.0f) {
                const bool in = kind == SPELL_VISUAL_WARCRY_HIT;
                const float rad = in ? 8.0f + 16.0f * (1.0f - u) : 8.0f + 70.0f * u, /* a victim's stay on its tile */
                        al = in ? ramp(0.0f, 0.5f, u) : 1.0f - ramp(0.4f, 1.0f, u);
                for (int k = 0; k < 40; k++) {
                    const float p = tau * (float)k / 40.0f, q = tau * (float)(k + 1) / 40.0f;
                    if ((sinf((p + q) / 2) > 0.0f) == front) {
                        const float xa = cx + rad * cosf(p), ya = ry + 28.0f + 0.4f * rad * sinf(p);
                        const float xb = cx + rad * cosf(q), yb = ry + 28.0f + 0.4f * rad * sinf(q);
                        bar(xa, ya, xb, yb, in ? 2.4f : 3.6f, in ? 0x500018 : 0x503008, al * 0.7f);
                        bar(xa, ya, xb, yb, in ? 1.0f : 1.6f, glow, al);
                    }
                }
            }
        }
        break;
    default:
        break;
    }
    mode_now = 0;
    fx_now = 0;
}

void GpuRenderer::shadow_clear(void)
{}

/* the sprite squashed to a quarter of its height, upside down, in half-dark black (the software renderer
   darkens each pixel once through a shadow map; overlapping shadows darken twice here) */
void GpuRenderer::shadow(int nr, int xpos, int ypos, int xoff, int yoff)
{
    if (!((nr >= 2000 && nr < 16336) || nr > 17360)) {
        return;
    }
    const Sprite *sp = sprite(nr);
    if (!sp) {
        return;
    }
    const int xs = sp->w / 32, ys = sp->h / 32;
    int rx = (xpos / 2) + (ypos / 2) - (xs * 16) + 32 + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    int ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - ys * 32;

    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }
    rx += xoff;
    ry += yoff + ys * 32 - 14;
    quad(sp->texture, (float)rx, (float)ry, (float)sp->w, (float)(ys * 8), 0, 1, 1, 0, 0, 128);
}
/* the map as the software renderer draws it: every pixel of the box asks which tile lies there (ui_iso_tile),
   off the map is black; one small texture, filled on the CPU and put up as a quad */
void GpuRenderer::show_iso_map(const color_t *src, int px, int py, int sx, int sy, int w, int h, int zoom)
{
    if (w < 1 || h < 1) {
        return;
    }
    if (!iso_map.texture || iso_map.w != w || iso_map.h != h) {
        if (iso_map.texture) {
            SDL_WaitForGPUIdle(device);
            SDL_ReleaseGPUTexture(device, iso_map.texture);
        }
        iso_map.texture = make_texture(w, h, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        iso_map.w = w;
        iso_map.h = h;
    }
    if (!iso_map.texture) {
        return;
    }
    std::vector<unsigned char> pix((size_t)w * h * 4);

    zoom = max(1, zoom);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int dx, dy;
            color_t c = 0;

            ui_iso_tile(x - w / 2, y - h / 2, zoom, &dx, &dy);
            dx += px;
            dy += py;
            if (dx >= 0 && dx < 1024 && dy >= 0 && dy < 1024) {
                c = src[dy + dx * 1024];
            }
            unsigned char *o = &pix[((size_t)y * w + x) * 4];
            o[0] = (unsigned char)(c >> 16);
            o[1] = (unsigned char)(c >> 8);
            o[2] = (unsigned char)c;
            o[3] = 255;
        }
    }
    upload_pixels(device, iso_map.texture, pix.data(), w, h, swapchain_is_bgra(device, window));
    quad(iso_map.texture, (float)sx, (float)sy, (float)w, (float)h, 0, 0, 1, 1, 0xFFFFFF, 255);
}
/* the fog: one quad over the whole grid of tiles, whose corners are where the grid's corners lie on the screen
   (the isometric map is a straight stretch of the tile grid, so the texture position is the position in tiles
   and the shader reads the density between the tile centres, see sprite.frag). Drawn over what was drawn so far. */
void GpuRenderer::fog(const unsigned char *density, const unsigned char *light, const unsigned char *sheltered,
                      int xoff, int yoff)
{
    weather_grid(fog_map, density, light, sheltered, xoff, yoff, 1u << 17);
}

void GpuRenderer::wind(int direction, int strength)
{
    wind_drift_.tell(direction, strength);
}

void GpuRenderer::clouds(const unsigned char *cover, const unsigned char *light, const unsigned char *sheltered,
                         int xoff, int yoff)
{
    weather_grid(cloud_map, cover, light, sheltered, xoff, yoff, 1u << 19);
}

void GpuRenderer::puddles(const unsigned char *wetness, const unsigned char *light, const unsigned char *sheltered,
                          int xoff, int yoff)
{
    weather_grid(puddle_map, wetness, light, sheltered, xoff, yoff, (1u << 19) | (1u << 20));
}

void GpuRenderer::rain(const unsigned char *strength, const unsigned char *light, const unsigned char *sheltered,
                       int xoff, int yoff, bool ground)
{
    weather_grid(rain_map, strength, light, sheltered, xoff, yoff, (1u << 19) | (1u << (ground ? 22 : 21)));
}

void GpuRenderer::snow(const unsigned char *strength, const unsigned char *light, const unsigned char *sheltered,
                       int xoff, int yoff)
{
    weather_grid(snow_map, strength, light, sheltered, xoff, yoff, (1u << 19) | (1u << 24));
}

void GpuRenderer::embers(const unsigned char *strength, const unsigned char *light, const unsigned char *sheltered,
                         int xoff, int yoff)
{
    weather_grid(ash_map, strength, light, sheltered, xoff, yoff, (1u << 19) | (1u << 26));
}

void GpuRenderer::glints(const unsigned char *strength, const unsigned char *light, const unsigned char *sheltered,
                         int xoff, int yoff)
{
    weather_grid(dust_map, strength, light, sheltered, xoff, yoff, (1u << 19) | (1u << 27));
}

void GpuRenderer::snow_ground(const unsigned char *depth, const unsigned char *light, const unsigned char *sheltered,
                              int xoff, int yoff)
{
    weather_grid(snow_ground_map, depth, light, sheltered, xoff, yoff, (1u << 19) | (1u << 25));
}

void GpuRenderer::weather_grid(Sprite &map, const unsigned char *density, const unsigned char *light,
                               const unsigned char *sheltered, int xoff, int yoff, unsigned int fx)
{
    if (!map.texture) {
        map.texture = make_texture(TILEX, TILEY, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        map.w = TILEX;
        map.h = TILEY;
    }
    if (!map.texture) {
        return;
    }
    unsigned char pix[TILEX * TILEY * 4];

    for (int n = 0; n < TILEX * TILEY;
         n++) { /* density in green, light level in alpha, shelter in red and blue (they may swap) */
        pix[n * 4] = pix[n * 4 + 2] = sheltered[n];
        pix[n * 4 + 1] = density[n];
        pix[n * 4 + 3] = (unsigned char)(light[n] * 17); /* 0..15 to 0..255 */
    }
    upload_pixels(device, map.texture, pix, TILEX, TILEY, swapchain_is_bgra(device, window));
    /* the map position of the window's first tile: the noise is laid over the world, not over the window, so the
       mist stays where it is as the window scrolls */
    fog_world[0] = (float)client().world.map[0].x;
    fog_world[1] = (float)client().world.map[0].y;

    /* tile (x, y) has its centre at 16 (x + y) + 32 + vx, 8 (x - y) + vy - 8 (the floor sprite's diamond) */
    const float vx = (float)(client().layout.view_x + xoff - ((TILEX - 34) / 2 * 32));
    const float vy = (float)(client().layout.view_y + yoff);
    /* the shader finds the world pixel of a screen pixel (the reflections need it): undo the zoom, then add this */
    ground_c_[0] = 16.0f * (fog_world[0] + fog_world[1]) - 16.0f - vx;
    ground_c_[1] = 8.0f * (fog_world[0] - fog_world[1]) + 8.0f - vy;
    ground_zoom_[0] = zoom_now_;
    ground_zoom_[1] = zoom_cx_;
    ground_zoom_[2] = zoom_cy_;
    auto screen = [&](float tx, float ty, float *sx, float *sy) {
        *sx = 16.0f * (tx + ty - 1.0f) + 32.0f + vx;
        *sy = 8.0f * (tx - ty) + vy - 8.0f;
    };
    Vertex c[4]; /* the grid's corners: 0,0  TILEX,0  0,TILEY  TILEX,TILEY */
    for (int k = 0; k < 4; k++) {
        const float tx = (k & 1) ? (float)TILEX : 0.0f, ty = (k & 2) ? (float)TILEY : 0.0f;
        float sx, sy;

        screen(tx, ty, &sx, &sy);
        sx = zoom_cx_ + (sx - zoom_cx_) * zoom_now_;
        sy = zoom_cy_ + (sy - zoom_cy_) * zoom_now_;
        c[k] = {sx, sy, tx / (float)TILEX, ty / (float)TILEY, 255, 255, 255, 255, fx};
    }
    if (vertices.size() + 6 > (size_t)MAX_VERTICES) {
        return;
    }
    if (batches.empty() || batches.back().texture != map.texture || batches.back().mode != 0) {
        batches.push_back({map.texture, (int)vertices.size(), 0, 0});
    }
    const Vertex q[6] = {c[0], c[1], c[2], c[1], c[3], c[2]};
    vertices.insert(vertices.end(), q, q + 6);
    batches.back().count += 6;
}

void GpuRenderer::view_mask(int xoff, int yoff, int rx, int ry, int rw, int rh)
{
    /* the window's diamond: the tiles VIEW_MARGIN..TILEX-VIEW_MARGIN, placed as weather_grid places the grid, zoomed
       like the world */
    const float vx = (float)(client().layout.view_x + xoff - ((TILEX - 34) / 2 * 32));
    const float vy = (float)(client().layout.view_y + yoff);
    const float lo = (float)VIEW_MARGIN, hi = (float)(TILEX - VIEW_MARGIN);
    const float cornertile[4][2] = {{lo, lo}, {hi, lo}, {hi, hi}, {lo, hi}};
    struct P {
        float x, y;
    };
    P d[4];
    P mid = {0, 0};
    char path[256 + 32];
    Sprite &stone = stones[1];

    snprintf(path, sizeof(path), "%sgfx32/stone_navy.png", app().data_dir);
    const bool stone_ok = load_sprite(stone, path);
    SDL_GPUTexture *const stone_tex = stone_ok ? stone.texture : white;
    const int stone_mode = stone_ok ? 4 : 0;

    for (int k = 0; k < 4; k++) {
        const float sx = 16.0f * (cornertile[k][0] + cornertile[k][1] - 1.0f) + 32.0f + vx;
        const float sy = 8.0f * (cornertile[k][0] - cornertile[k][1]) + vy - 8.0f;

        d[k] = {zoom_cx_ + (sx - zoom_cx_) * zoom_now_, zoom_cy_ + (sy - zoom_cy_) * zoom_now_};
        mid.x += d[k].x / 4.0f;
        mid.y += d[k].y / 4.0f;
    }
    /* the world's area minus the diamond: for each edge the part of the area on the far side of it (they overlap
       at the corners, which is no harm: it is all black) */
    for (int k = 0; k < 4; k++) {
        const P a = d[k], b = d[(k + 1) % 4];
        const float ex = b.x - a.x, ey = b.y - a.y;
        const float inside = ex * (mid.y - a.y) - ey * (mid.x - a.x); /* the side the middle is on */
        auto out = [&](const P &p) {                                  /* > 0: beyond the edge */
                                     const float v = ex * (p.y - a.y) - ey * (p.x - a.x);
                                     return inside > 0 ? -v : v;
        };
        P poly[8], clipped[8];
        int n = 0, m = 0;

        poly[n++] = {(float)rx, (float)ry};
        poly[n++] = {(float)(rx + rw), (float)ry};
        poly[n++] = {(float)(rx + rw), (float)(ry + rh)};
        poly[n++] = {(float)rx, (float)(ry + rh)};
        for (int i = 0; i < n; i++) { /* Sutherland-Hodgman against the edge's outer half-plane */
            const P p = poly[i], q = poly[(i + 1) % n];
            const float vp = out(p), vq = out(q);

            if (vp >= 0) {
                clipped[m++] = p;
            }
            if ((vp >= 0) != (vq >= 0)) {
                const float t = vp / (vp - vq);

                clipped[m++] = {p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t};
            }
        }
        if (m < 3 || vertices.size() + (size_t)(m - 2) * 3 > (size_t)MAX_VERTICES) {
            continue;
        }
        if (batches.empty() || batches.back().texture != stone_tex || batches.back().mode != stone_mode) {
            batches.push_back({stone_tex, (int)vertices.size(), 0, stone_mode});
        }
        for (int i = 1; i + 1 < m; i++) {
            const P tri[3] = {clipped[0], clipped[i], clipped[i + 1]};
            const unsigned char shade = stone_ok ? 255 : 0;

            for (const P &t : tri) {
                /* the stone repeats over the canvas as behind the side panels; black where it is missing */
                vertices.push_back({t.x, t.y, stone_ok ? t.x / (float)stone.w : 0.5f,
                                    stone_ok ? t.y / (float)stone.h : 0.5f, shade, shade, shade, 255, 0});
            }
            batches.back().count += 3;
        }
    }
}

void GpuRenderer::cycle_gamma(void)
{
    gamma_level += 250;
    if (gamma_level > 6000) {
        gamma_level = 5000;
    }
}
void GpuRenderer::log_stats(void)
{}

int start_renderer(int x, int y, char *buf, int len)
{
    int code = app().renderer->init(x, y);

    if (code != 0 && app().fallback_renderer) {
        app().renderer->init_failure_text(code, buf, len);
        fprintf(stderr, "%s", buf);
        app().renderer->deinit();
        app().renderer = app().fallback_renderer;
        app().fallback_renderer = nullptr;
        code = app().renderer->init(x, y);
    }
    if (code != 0) {
        app().renderer->init_failure_text(code, buf, len);
    }
    return code;
}
