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
 * The frame as a list: textured, tinted quads in drawing order, put together
 * into batches of one texture and one way of blending. The GPU renderer uploads
 * and draws it; nothing here needs a GPU (a texture is only a name).
 */
#ifndef OPENMERC_QUAD_BATCH_H
#define OPENMERC_QUAD_BATCH_H

#include <span>
#include <vector>

#include "gfx/render.h" /* color_t */

struct SDL_GPUTexture;

enum class Blend {
    Normal,   /* over what is there, by its alpha */
    Add,      /* light */
    Subtract, /* shade */
    Multiply,
    Repeat /* Normal with the texture repeating past its edges */
};

class QuadBatch {
  public:
    struct Vertex {
        float x, y, u, v;         /* canvas pixels, texture position 0..1 */
        unsigned char r, g, b, a; /* tint, multiplies the texture */
        unsigned int fx;          /* the effect word (gfx/fx_bits.h) */
    };
    struct Batch {
        SDL_GPUTexture *texture;
        int first, count; /* vertices, three to a triangle */
        Blend blend;
    };
    static constexpr size_t MOST = 1 << 20; /* vertices: 174,762 quads a frame; what is more is left out */

    /* what the quads that follow get */
    Blend blend = Blend::Normal;
    unsigned int fx = 0;
    /* the world drawn larger or smaller about a point */
    float zoom = 1.0f, zoom_x = 0, zoom_y = 0;

    /* the box x, y, w, h with the part u0, v0 .. u1, v1 of the texture */
    void quad(SDL_GPUTexture *tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
              color_t tint, int alpha);
    /* the whole texture, w x h round the middle mx, my, turned: its "up" points along (sin_a, -cos_a) */
    void turned(SDL_GPUTexture *tex, float mx, float my, float w, float h, float sin_a, float cos_a, color_t tint,
                int alpha);
    /* triangles as they are: not zoomed, their own effect */
    void triangles(SDL_GPUTexture *tex, std::span<const Vertex> corners);

    void zoomed(float *x, float *y) const
    {
        *x = zoom_x + (*x - zoom_x) * zoom;
        *y = zoom_y + (*y - zoom_y) * zoom;
    }
    const std::vector<Vertex> &vertices(void) const
    {
        return vertices_;
    }
    const std::vector<Batch> &batches(void) const
    {
        return batches_;
    }
    void clear(void);

  private:
    std::vector<Vertex> vertices_;
    std::vector<Batch> batches_;
};

#endif
