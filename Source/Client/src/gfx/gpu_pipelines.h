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
 * How the GPU renderer draws: the shaders, and for each a pipeline that says how what it draws is mixed with what is
 * there. A driver may need half a second for one it has never seen, so the start makes those the game draws with, and
 * no others. One that is asked for all the same is made then.
 */
#ifndef OPENMERC_GPU_PIPELINES_H
#define OPENMERC_GPU_PIPELINES_H

#include <SDL3/SDL.h>

#include "gfx/quad_batch.h"

class GpuPipelines {
  public:
    /* of the pictures beside the canvas that are drawn into: where things stand and the light on the ground (half
       floats), and what the shadows leave of it. Every card can draw into them, blend them and read them */
    static constexpr SDL_GPUTextureFormat STANDS = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    static constexpr SDL_GPUTextureFormat SHADE = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    /* the pictures a fragment shader can read: its own, stands, noise, and four of the light */
    static constexpr int SAMPLERS = 7;

    /* the two steps of the start; false: refused (SDL_GetError) */
    bool load_shaders(SDL_GPUDevice *device);
    bool make_usual(void);
    void close(void);

    /* with_stands: draws into `stands` too, beside the canvas. nullptr: it was refused */
    SDL_GPUGraphicsPipeline *get(Program program, Blend blend, bool with_stands);
    /* what works out the light on the ground */
    SDL_GPUGraphicsPipeline *light(void) const
    {
        return light_;
    }
    /* how many were not made at the start: each stopped the game for a moment */
    int late(void) const
    {
        return late_;
    }

  private:
    SDL_GPUGraphicsPipeline *make(Program program, Blend blend, bool with_stands) const;
    bool make_light(void);

    SDL_GPUDevice *device_ = nullptr;
    SDL_GPUShader *quads_ = nullptr, *cells_ = nullptr, *shadows_ = nullptr; /* where things are drawn */
    SDL_GPUShader *shaders_[PROGRAMS] = {};                                  /* and how they look */
    SDL_GPUGraphicsPipeline *made_[2][PROGRAMS][BLENDS] = {};                /* [1]: with_stands */
    SDL_GPUGraphicsPipeline *light_ = nullptr;
    int late_ = 0;
};

#endif
