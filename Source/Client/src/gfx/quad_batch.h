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
 * into batches of one texture, one shader and one way of blending (a quad
 * without a picture goes into any of them). The GPU renderer uploads
 * and draws it; nothing here needs a GPU (a texture is only a name).
 */
#ifndef OPENMERC_QUAD_BATCH_H
#define OPENMERC_QUAD_BATCH_H

#include <vector>

#include "gfx/falling.h"
#include "gfx/texture.h"

enum class Blend {
    Normal,   /* over what is there, by its alpha */
    Add,      /* light */
    Subtract, /* shade */
    Multiply,
    Darker, /* the darker of the two */
    Over    /* Normal, of a picture whose colours are multiplied by its alpha already */
};
inline constexpr int BLENDS = 6;

/* the shader a quad is drawn by, which also says what its effect word means (gfx/fx_bits.h) */
enum class Program {
    Sprites,     /* pictures, with their light and marks */
    Weather,     /* the grid of a weather, spread over the view */
    Spells,      /* soft lights, shapes, fire */
    Shadows,     /* what things throw on the ground (QuadBatch::fx: which light) */
    WallShadows, /* the same on the walls, over their picture */
    Falling      /* what falls or rises: no quads of the frame's, the shader makes them (gfx/falling.h) */
};
inline constexpr int PROGRAMS = 6;

class QuadBatch {
  public:
    static constexpr float NOWHERE = -30000.0f;
    struct Vertex {
        float x, y, u, v;                           /* canvas pixels, texture position 0..1 */
        unsigned char r, g, b, a;                   /* tint, multiplies the texture */
        unsigned int fx;                            /* the effect word (gfx/fx_bits.h) */
        int layer = -1;                             /* the picture (Texture::layer), -1 = none: the tint alone */
        float stand_x = NOWHERE, stand_y = NOWHERE; /* where the thing it belongs to stands (see stand_x below) */
    };
    struct Batch {
        SDL_GPUTexture *texture; /* nullptr: it needs none */
        int first, count;        /* quads (Falling: the vertices its shader makes) */
        Blend blend;
        Program program;
        FallingCells cells = {}; /* Falling */
    };
    static constexpr size_t MOST = 1 << 18; /* quads a frame; what is more is left out */
    /* a quad's corners are upper left, upper right, lower left, lower right; these make its two triangles */
    static constexpr int TRIANGLES[6] = {0, 1, 2, 1, 3, 2};

    /* what the quads that follow get */
    Blend blend = Blend::Normal;
    Program program = Program::Sprites;
    unsigned int fx = 0;
    /* the canvas point (before the zoom) at the foot of what they show: the weather drawn over them asks how much of
       it there is there, not on the ground they hide. NOWHERE = a picture of nothing that stands (the ground, light) */
    float stand_x = NOWHERE, stand_y = NOWHERE;
    /* the world drawn larger or smaller about a point */
    float zoom = 1.0f, zoom_x = 0, zoom_y = 0;
    /* the canvas: a quad that does not touch it is left out */
    float canvas_w = 1e9f, canvas_h = 1e9f;

    /* the box x, y, w, h with the part u0, v0 .. u1, v1 of the picture, which repeats past its edges */
    void quad(const Texture &tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
              color_t tint, int alpha);
    /* the whole picture, w x h round the middle mx, my, turned: its "up" points along (sin_a, -cos_a) */
    void turned(const Texture &tex, float mx, float my, float w, float h, float sin_a, float cos_a, color_t tint,
                int alpha);
    /* any four corners as they are: not zoomed, their own effect (a triangle has the last one twice) */
    void corners(const Texture &tex, const Vertex (&four)[4]);
    /* they all lie beyond the same edge of the canvas: nothing of the quad is seen */
    bool beside(const Vertex (&four)[4]) const;

    /* what falls or rises in these cells, by the weather's grid */
    void falling(const Texture &grid, const FallingCells &cells);

    void zoomed(float *x, float *y) const
    {
        *x = zoom_x + (*x - zoom_x) * zoom;
        *y = zoom_y + (*y - zoom_y) * zoom;
    }
    /* four to a quad */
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
    /* the quads of another one behind its own, for drawing both from one buffer: that one's batches are told where */
    std::vector<Vertex> &add(QuadBatch &other);

  private:
    std::vector<Vertex> vertices_;
    std::vector<Batch> batches_;
    bool cut_ = false;
};

#endif
