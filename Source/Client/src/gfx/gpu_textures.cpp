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
#include "app/app.h"
#include "Common/pictures.h"
#include "gfx/gpu_textures.h"

void GpuTextures::open(SDL_GPUDevice *device)
{
    device_ = device;
    sprites_.assign((size_t)app().sprites.end(), Slot());
}

void GpuTextures::close(void)
{
    for (SDL_GPUTexture *t : textures_) {
        SDL_ReleaseGPUTexture(device_, t);
    }
    textures_.clear();
    sheets_.clear();
    waiting_.clear();
    bytes_.clear();
    sprites_.clear();
    others_.clear();
    fonts_ = {};
}

SDL_GPUTexture *GpuTextures::make_target(int w, int h, SDL_GPUTextureFormat format)
{
    SDL_GPUTextureCreateInfo info = {};

    info.type = format == FORMAT ? SDL_GPU_TEXTURETYPE_2D_ARRAY : SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = (Uint32)w;
    info.height = (Uint32)h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return SDL_CreateGPUTexture(device_, &info);
}

SDL_GPUTexture *GpuTextures::make_layers(int w, int h, int layers)
{
    SDL_GPUTextureCreateInfo info = {};

    info.type = SDL_GPU_TEXTURETYPE_2D_ARRAY;
    info.format = FORMAT;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = (Uint32)w;
    info.height = (Uint32)h;
    info.layer_count_or_depth = (Uint32)layers;
    info.num_levels = 1;
    return kept(info);
}

/* made, and released with the others */
SDL_GPUTexture *GpuTextures::kept(const SDL_GPUTextureCreateInfo &info)
{
    if (SDL_GPUTexture *t = SDL_CreateGPUTexture(device_, &info)) {
        textures_.push_back(t);
        return t;
    }
    return nullptr;
}

SDL_GPUTexture *GpuTextures::grey(int w, int h, const unsigned char *pixels)
{
    SDL_GPUTextureCreateInfo info = {};

    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = (Uint32)w;
    info.height = (Uint32)h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    SDL_GPUTexture *const t = kept(info);

    send(t, 0, w, h, pixels, 1);
    return t;
}

/* a layer for a picture of this size: many where there are many such sprites, a few for the odd large ones */
void GpuTextures::place(Texture &t)
{
    const int layers = t.w <= 64 && t.h <= 64 ? 256 : 8; /* (every card has 256: Vulkan asks for that many) */
    Sheet &sheet = sheets_[{t.w, t.h}];

    if (!sheet.texture || sheet.used == layers) {
        sheet = {make_layers(t.w, t.h, layers), 0};
    }
    t.gpu = sheet.texture;
    t.layer = sheet.used++;
}

void GpuTextures::send(SDL_GPUTexture *texture, int layer, int w, int h, const unsigned char *pixels, int channels)
{
    if (texture) {
        bytes_.resize((bytes_.size() + 3) / 4 * 4); /* (a picture begins at a whole pixel) */
        waiting_.push_back({texture, layer, w, h, bytes_.size()});
        bytes_.insert(bytes_.end(), pixels, pixels + (size_t)w * (size_t)h * (size_t)channels);
    }
}

void GpuTextures::upload(SDL_GPUCommandBuffer *cmd)
{
    SDL_GPUTransferBufferCreateInfo ti = {};

    if (waiting_.empty()) {
        return;
    }
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size = (Uint32)bytes_.size();
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(device_, &ti);
    void *map = tb ? SDL_MapGPUTransferBuffer(device_, tb, false) : nullptr;

    if (!map) { /* no room now: with the next frame */
        SDL_ReleaseGPUTransferBuffer(device_, tb);
        return;
    }
    memcpy(map, bytes_.data(), bytes_.size());
    SDL_UnmapGPUTransferBuffer(device_, tb);
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(cmd);

    for (const Waiting &w : waiting_) {
        SDL_GPUTextureTransferInfo src = {};
        SDL_GPUTextureRegion dst = {};

        src.transfer_buffer = tb;
        src.offset = (Uint32)w.from;
        dst.texture = w.texture;
        dst.layer = (Uint32)w.layer;
        dst.w = (Uint32)w.w;
        dst.h = (Uint32)w.h;
        dst.d = 1;
        SDL_UploadToGPUTexture(pass, &src, &dst, false);
    }
    SDL_EndGPUCopyPass(pass);
    SDL_ReleaseGPUTransferBuffer(device_, tb);
    waiting_.clear();
    bytes_.clear();
}

/* a pixel that can be seen: what is fainter is the soft edge of a picture */
static bool is_there(const std::vector<unsigned char> &pixels, int w, int x, int y)
{
    return pixels[((size_t)y * (size_t)w + (size_t)x) * 4 + 3] > 127;
}

void GpuTextures::load(Slot &slot, const std::string &file, bool grey)
{
    if (slot.tried) {
        return;
    }
    slot.tried = true;
    SDL_Surface *read = SDL_LoadPNG((app().sprites.folder() + "/" + file + ".png").c_str());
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
    SDL_DestroySurface(s);
    t.shape = {t.w, t.h, -1, -1, t.h};
    slot.rows.assign((size_t)t.h, {(short)t.w, -1});
    for (int y = 0; y < t.h; y++) {
        Row &row_of = slot.rows[(size_t)y];

        for (int x = 0; x < t.w; x++) {
            if (is_there(pixels, t.w, x, y)) {
                row_of = {min(row_of.first, (short)x), (short)x};
            }
        }
        if (row_of.first <= row_of.last) {
            t.shape.left = min(t.shape.left, (int)row_of.first), t.shape.right = max(t.shape.right, (int)row_of.last);
            t.shape.top = min(t.shape.top, y), t.shape.bottom = y;
        }
    }
    place(t);
    send(t.gpu, t.layer, t.w, t.h, pixels.data(), 4);
}

GpuTextures::Slot &GpuTextures::slot_of(int nr)
{
    if (nr >= (int)sprites_.size()) { /* the server shows what this client has no picture of (ToldSprites) */
        return unknown();
    }
    Slot &slot = sprites_[(size_t)nr];

    if (!slot.tried) {
        load(slot, app().sprites.file(nr), false);
    }
    return slot;
}

const Texture &GpuTextures::sprite(int nr)
{
    static const Texture none;

    return nr <= 0 ? none : slot_of(nr).texture;
}

bool GpuTextures::covers(int nr, int x, int y, int beside)
{
    if (nr <= 0) {
        return false;
    }
    const std::vector<Row> &rows = slot_of(nr).rows;

    for (int at = max(0, y - beside); at <= min((int)rows.size() - 1, y + beside); at++) {
        const Row &row = rows[(size_t)at];

        if (row.first <= row.last && x >= row.first - beside && x <= row.last + beside) {
            return true;
        }
    }
    return false;
}

/* a frame with a question mark; it is no thing, so it throws no shadow */
GpuTextures::Slot &GpuTextures::unknown()
{
    Slot &slot = others_["unknown"];

    if (!slot.tried) {
        load(slot, window_picture("interface/unknown"), false);
        slot.texture.shape = {};
    }
    return slot;
}

const Texture &GpuTextures::named(const std::string &name)
{
    Slot &slot = others_[name];

    load(slot, name, false);
    return slot.texture;
}

const Texture &GpuTextures::font(int font, bool grey)
{
    Slot &slot = fonts_[grey][(size_t)font];

    if (!slot.tried) {
        load(slot, window_picture("interface/font") + ("." + std::to_string(font + 1)), grey);
    }
    return slot.texture;
}

const Texture &GpuTextures::made(const std::string &name, int w, int h, const unsigned char *rgba)
{
    Slot &slot = others_[name];
    Texture &t = slot.texture;

    if (t.gpu && (t.w != w || t.h != h)) {
        SDL_GPUTexture *const old = t.gpu;

        std::erase_if(waiting_, [&](const Waiting &one) { return one.texture == old; });
        std::erase(textures_, old);
        SDL_ReleaseGPUTexture(device_, old); /* (SDL keeps it until the GPU is done with it) */
        t.gpu = nullptr;
    }
    if (!t.gpu) {
        t = {make_layers(w, h, 1), 0, w, h, 0}; /* (one of its own: it comes and goes) */
    }
    slot.tried = true;
    send(t.gpu, t.layer, t.w, t.h, rgba, 4);
    return t;
}
