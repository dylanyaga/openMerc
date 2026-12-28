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
 * The GPU renderer's textures: pictures read from the folder of app().sprites
 * when they are first drawn, and ones made in memory (the minimap, the weather's
 * grids). Pictures of one size lie in the layers of common textures: nearly all
 * sprites have one of three sizes, so that whole rows of tiles are one drawing.
 * What is new goes to the GPU with the next frame, all of it at once.
 */
#ifndef OPENMERC_GPU_TEXTURES_H
#define OPENMERC_GPU_TEXTURES_H

#include <array>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include <SDL3/SDL.h>

#include "gfx/texture.h"

class GpuTextures {
  public:
    /* of every picture, and of the canvas they are drawn into */
    static constexpr SDL_GPUTextureFormat FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    void open(SDL_GPUDevice *device);
    void close(void);

    /* the picture of a number (app().sprites), or one by its name ("interface/divider"); a missing one is looked for once */
    const Texture &sprite(int nr);
    /* whether its pixel x, y, or one at most `beside` from there, is between the first and the last that its row has */
    bool covers(int nr, int x, int y, int beside);
    const Texture &named(const std::string &name);
    /* one of the four fonts, 0..3; grey: its shading only, for text in a chosen colour */
    const Texture &font(int font, bool grey);
    /* a picture made in memory: w x h RGBA pixels, new each time */
    const Texture &made(const std::string &name, int w, int h, const unsigned char *rgba);

    /* a picture of one channel, no layer among others */
    SDL_GPUTexture *grey(int w, int h, const unsigned char *pixels);
    /* one to draw into and to read from as a picture of one layer */
    SDL_GPUTexture *make_target(int w, int h, SDL_GPUTextureFormat format = FORMAT);

    /* what was read or made since the last time goes to the GPU, before the frame that shows it is drawn */
    void upload(SDL_GPUCommandBuffer *cmd);

  private:
    SDL_GPUDevice *device_ = nullptr;
    struct Row {
        short first, last; /* the columns with a pixel; first > last: there is none */
    };
    struct Slot {
        Texture texture;
        bool tried = false;
        std::vector<Row> rows;
    };
    std::vector<Slot> sprites_;
    std::map<std::string, Slot> others_;
    std::array<std::array<Slot, 4>, 2> fonts_; /* their own colours, their shading */

    /* the layers of one size: a texture is full, the next one is begun */
    struct Sheet {
        SDL_GPUTexture *texture = nullptr;
        int used = 0;
    };
    std::map<std::pair<int, int>, Sheet> sheets_; /* by width and height, the one being filled */
    std::vector<SDL_GPUTexture *> textures_;      /* all of them */

    /* pixels on their way to the GPU */
    struct Waiting {
        SDL_GPUTexture *texture;
        int layer, w, h;
        size_t from; /* in bytes_ */
    };
    std::vector<Waiting> waiting_;
    std::vector<unsigned char> bytes_;

    Slot &slot_of(int nr);
    Slot &unknown();
    void load(Slot &slot, const std::string &file, bool grey);
    SDL_GPUTexture *make_layers(int w, int h, int layers);
    SDL_GPUTexture *kept(const SDL_GPUTextureCreateInfo &info);
    void place(Texture &t);
    void send(SDL_GPUTexture *texture, int layer, int w, int h, const unsigned char *pixels, int channels);
};

#endif
