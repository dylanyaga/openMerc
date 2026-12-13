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
#include "app/app.h"
#include <stdio.h>
#include "platform/platform.h"
#include "gfx/gpu_renderer.h"

int GpuRenderer::init(int x, int y)
{
    canvas_w = x;
    canvas_h = y;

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
    /* the game paces its own frames */
    if (SDL_WindowSupportsGPUPresentMode(device, window, SDL_GPU_PRESENTMODE_IMMEDIATE)) {
        SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_IMMEDIATE);
    }
    return 0;
}

int GpuRenderer::resize(int w, int h, int integer_scale)
{
    canvas_w = w;
    canvas_h = h;
    return app().platform->video_resize(w, h, integer_scale);
}

void GpuRenderer::deinit(void)
{
    if (device) {
        if (window) {
            SDL_ReleaseWindowFromGPUDevice(device, window);
        }
        SDL_DestroyGPUDevice(device);
        device = nullptr;
    }
    window = nullptr;
    app().platform->video_deinit();
}

int GpuRenderer::isvisible(void)
{
    return app().platform->window_visible();
}

/* the frame: so far only a cleared window (dark blue where the game will be) */
void GpuRenderer::flip(void)
{
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUTexture *target = nullptr;
    SDL_GPUColorTargetInfo ct = {};
    SDL_GPURenderPass *pass;

    if (!device) {
        return;
    }
    cmd = SDL_AcquireGPUCommandBuffer(device);
    if (!cmd) {
        return;
    }
    if (SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window, &target, nullptr, nullptr) && target) {
        ct.texture = target;
        ct.clear_color = {0.05f, 0.07f, 0.16f, 1.0f};
        ct.load_op = SDL_GPU_LOADOP_CLEAR;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
        SDL_EndGPURenderPass(pass);
    }
    SDL_SubmitGPUCommandBuffer(cmd);
}

int GpuRenderer::width(void)
{
    return canvas_w;
}

int GpuRenderer::height(void)
{
    return canvas_h;
}

void GpuRenderer::init_failure_text(int code, char *buf, int len)
{
    snprintf(buf, len, "GPU display init failed with code %d.\n%s\nTry without -g (the software renderer).\n", -code,
             error);
}

/* ---- not drawn yet ---- */

void GpuRenderer::init_sprites(void)
{}
void GpuRenderer::invalidate_cache(void)
{}
void GpuRenderer::invalidate_alpha(void)
{}
void GpuRenderer::savescreen(void)
{}
void GpuRenderer::fillrect(int, int, int, int, color_t)
{}
void GpuRenderer::dimrect(int, int, int, int, color_t)
{}
void GpuRenderer::showbox(int, int, int, int, color_t)
{}
void GpuRenderer::showbar(int, int, int, int, color_t)
{}
void GpuRenderer::sprite_rect(int, int, int, int, int, int, int, int, int)
{}
void GpuRenderer::sprite_rect_navy(int, int, int, int, int, int, int, int, int)
{}
void GpuRenderer::tile_sprite(int, int, int, int, int, int)
{}
void GpuRenderer::copysprite(int, int, int, int, int, int)
{}
void GpuRenderer::copyspritex(int, int, int, int)
{}
void GpuRenderer::copyspritex_scaled(int, int, int, int, int)
{}
void GpuRenderer::alphaeffect_magic(int, int, int, int, int, int)
{}
void GpuRenderer::shadow_clear(void)
{}
void GpuRenderer::shadow(int, int, int, int, int)
{}
void GpuRenderer::show_iso_map(const color_t *, int, int, int, int, int, int, int)
{}
color_t GpuRenderer::get_avgcol(int)
{
    return 0;
}
void GpuRenderer::put_char(int, int, char, int)
{}
void GpuRenderer::gputtext(int, int, int, const char *, int, int)
{}
void GpuRenderer::puttext(int, int, int, const char *)
{}
void GpuRenderer::cycle_gamma(void)
{}
void GpuRenderer::log_stats(void)
{}
