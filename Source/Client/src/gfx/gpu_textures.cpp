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
#include <stdio.h>
#include <string.h>
#include "core/client.h" /* MAXSPRITE */
#include "app/app.h"
#include "gfx/gpu_textures.h"

void GpuTextures::open(SDL_GPUDevice *device, SDL_Window *window)
{
    device_ = device;
    window_ = window;
    sprites_.assign((size_t)MAXSPRITE, Slot());
}

void GpuTextures::close(void)
{
    for (Slot &s : sprites_) {
        SDL_ReleaseGPUTexture(device_, s.texture.gpu);
    }
    for (auto &named_slot : others_) {
        SDL_ReleaseGPUTexture(device_, named_slot.second.texture.gpu);
    }
    sprites_.clear();
    others_.clear();
}

bool GpuTextures::is_bgra(void) const
{
    const SDL_GPUTextureFormat f = SDL_GetGPUSwapchainTextureFormat(device_, window_);

    return f == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM || f == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
}

SDL_GPUTexture *GpuTextures::make(int w, int h, SDL_GPUTextureUsageFlags usage)
{
    SDL_GPUTextureCreateInfo info = {};

    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GetGPUSwapchainTextureFormat(device_, window_);
    info.usage = usage;
    info.width = (Uint32)w;
    info.height = (Uint32)h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return SDL_CreateGPUTexture(device_, &info);
}

/* RGBA pixels into a texture, red and blue swapped where the window's format wants it */
void GpuTextures::upload(SDL_GPUTexture *texture, const unsigned char *rgba, int w, int h)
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
    tb = SDL_CreateGPUTransferBuffer(device_, &ti);
    if (!tb) {
        return;
    }
    map = (unsigned char *)SDL_MapGPUTransferBuffer(device_, tb, false);
    if (map) {
        if (is_bgra()) {
            for (size_t i = 0; i < n; i++) {
                map[i * 4 + 0] = rgba[i * 4 + 2];
                map[i * 4 + 1] = rgba[i * 4 + 1];
                map[i * 4 + 2] = rgba[i * 4 + 0];
                map[i * 4 + 3] = rgba[i * 4 + 3];
            }
        } else {
            memcpy(map, rgba, n * 4);
        }
        SDL_UnmapGPUTransferBuffer(device_, tb);
        cmd = SDL_AcquireGPUCommandBuffer(device_);
        if (!cmd) {
            SDL_ReleaseGPUTransferBuffer(device_, tb);
            return;
        }
        pass = SDL_BeginGPUCopyPass(cmd);
        src.transfer_buffer = tb;
        dst.texture = texture;
        dst.w = (Uint32)w;
        dst.h = (Uint32)h;
        dst.d = 1;
        SDL_UploadToGPUTexture(pass, &src, &dst, false);
        SDL_EndGPUCopyPass(pass);
        SDL_SubmitGPUCommandBuffer(cmd);
    }
    SDL_ReleaseGPUTransferBuffer(device_, tb);
}

void GpuTextures::load(Slot &slot, const std::string &file, bool grey)
{
    if (slot.tried) {
        return;
    }
    slot.tried = true;
    SDL_Surface *read = SDL_LoadPNG((std::string(app().data_dir) + "gfx32/" + file).c_str());
    SDL_Surface *s = read ? SDL_ConvertSurface(read, SDL_PIXELFORMAT_RGBA32) : nullptr;

    SDL_DestroySurface(read);
    if (!s) {
        return;
    }
    const size_t row = (size_t)s->w * 4;
    std::vector<unsigned char> pixels(row * (size_t)s->h); /* (the surface's rows may be padded) */
    long long r = 0, g = 0, b = 0, n = 0;

    for (int y = 0; y < s->h; y++) {
        memcpy(&pixels[(size_t)y * row], (const unsigned char *)s->pixels + (size_t)y * (size_t)s->pitch, row);
    }
    for (size_t i = 0; i < pixels.size(); i += 4) {
        if (pixels[i + 3]) {
            r += pixels[i];
            g += pixels[i + 1];
            b += pixels[i + 2];
            n++;
        }
        if (grey) { /* the brightest channel of each pixel, in all three */
            pixels[i] = pixels[i + 1] = pixels[i + 2] = max(pixels[i], max(pixels[i + 1], pixels[i + 2]));
        }
    }
    Texture &t = slot.texture;

    t.w = s->w;
    t.h = s->h;
    t.average = n ? rgb((int)(r / n), (int)(g / n), (int)(b / n)) : 0;
    t.gpu = make(t.w, t.h, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    SDL_DestroySurface(s);
    if (t.gpu) {
        upload(t.gpu, pixels.data(), t.w, t.h);
    }
}

const Texture &GpuTextures::sprite(int nr)
{
    static const Texture none;
    char file[16];

    if (nr <= 0 || nr >= (int)sprites_.size()) {
        return none;
    }
    snprintf(file, sizeof(file), "%05d.png", nr);
    load(sprites_[(size_t)nr], file, false);
    return sprites_[(size_t)nr].texture;
}

const Texture &GpuTextures::named(const std::string &name)
{
    Slot &slot = others_[name];

    load(slot, name + ".png", false);
    return slot.texture;
}

const Texture &GpuTextures::grey_font(int font)
{
    Slot &slot = others_["grey font " + std::to_string(font)];

    load(slot, "0070" + std::to_string(font) + ".png", true);
    return slot.texture;
}

const Texture &GpuTextures::made(const std::string &name, int w, int h, const unsigned char *rgba)
{
    Slot &slot = others_[name];
    Texture &t = slot.texture;

    if (t.gpu && (t.w != w || t.h != h)) {
        SDL_WaitForGPUIdle(device_);
        SDL_ReleaseGPUTexture(device_, t.gpu);
        t.gpu = nullptr;
    }
    if (!t.gpu) {
        t.gpu = make(w, h, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        t.w = w;
        t.h = h;
    }
    slot.tried = true;
    if (t.gpu) {
        upload(t.gpu, rgba, w, h);
    }
    return t;
}
