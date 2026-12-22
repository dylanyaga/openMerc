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
 * The GPU renderer's textures: pictures read from the game folder's gfx32/
 * when they are first drawn, and ones made in memory (the minimap, the weather's
 * grids). All have the window's own colour format, so that one pipeline draws
 * them and the canvas.
 */
#ifndef OPENMERC_GPU_TEXTURES_H
#define OPENMERC_GPU_TEXTURES_H

#include <map>
#include <string>
#include <vector>
#include <SDL3/SDL.h>

#include "gfx/render.h" /* color_t */

struct Texture {
    SDL_GPUTexture *gpu = nullptr; /* nullptr: there is none */
    int w = 0, h = 0;              /* pixels */
    color_t average = 0;           /* of the pixels that are there */
};

class GpuTextures {
  public:
    void open(SDL_GPUDevice *device, SDL_Window *window);
    void close(void);

    /* sprite nr (gfx32/NNNNN.png), or a picture by its name (gfx32/NAME.png); a missing one is looked for once */
    const Texture &sprite(int nr);
    const Texture &named(const std::string &name);
    /* the font's shading only, in grey: for text in a chosen colour */
    const Texture &grey_font(int font);
    /* a picture made in memory: w x h RGBA pixels, new each time */
    const Texture &made(const std::string &name, int w, int h, const unsigned char *rgba);

    SDL_GPUTexture *make(int w, int h, SDL_GPUTextureUsageFlags usage);
    /* the window's format has blue first */
    bool is_bgra(void) const;

  private:
    SDL_GPUDevice *device_ = nullptr;
    SDL_Window *window_ = nullptr;
    struct Slot {
        Texture texture;
        bool tried = false;
    };
    std::vector<Slot> sprites_;
    std::map<std::string, Slot> others_;

    void load(Slot &slot, const std::string &file, bool grey);
    void upload(SDL_GPUTexture *texture, const unsigned char *rgba, int w, int h);
};

#endif
