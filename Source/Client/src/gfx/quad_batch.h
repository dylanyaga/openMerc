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
 * into batches of one texture, one shader and one way of blending. The GPU renderer uploads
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
    Multiply
};
inline constexpr int BLENDS = 4;

/* the shader a quad is drawn by, which also says what its effect word means (gfx/fx_bits.h) */
enum class Program {
    Sprites, /* pictures, with their light and marks */
    Weather, /* the grid of a weather, spread over the view */
    Spells   /* soft lights, shapes, fire */
};
inline constexpr int PROGRAMS = 3;

class QuadBatch {
  public:
    static constexpr float NOWHERE = -30000.0f;
    struct Vertex {
        float x, y, u, v;                           /* canvas pixels, texture position 0..1 */
        unsigned char r, g, b, a;                   /* tint, multiplies the texture */
        unsigned int fx;                            /* the effect word (gfx/fx_bits.h) */
        float stand_x = NOWHERE, stand_y = NOWHERE; /* where the thing it belongs to stands (see stand_x below) */
    };
    struct Batch {
        SDL_GPUTexture *texture;
        int first, count; /* vertices, three to a triangle */
        Blend blend;
        Program program;
        bool repeat;
    };
    static constexpr size_t MOST = 1 << 20; /* vertices: 174,762 quads a frame; what is more is left out */

    /* what the quads that follow get */
    Blend blend = Blend::Normal;
    Program program = Program::Sprites;
    bool repeat = false; /* the texture repeats past its edges */
    unsigned int fx = 0;
    /* the canvas point (before the zoom) at the foot of what they show: the weather drawn over them asks how much of
       it there is there, not on the ground they hide. NOWHERE = a picture of nothing that stands (the ground, light) */
    float stand_x = NOWHERE, stand_y = NOWHERE;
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
    /* what follows goes into a batch of its own, whose number this is */
    size_t cut(void);
    void clear(void);

  private:
    std::vector<Vertex> vertices_;
    std::vector<Batch> batches_;
    bool cut_ = false;
};

#endif
