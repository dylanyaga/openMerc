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
#include "gfx/quad_batch.h"
#include <algorithm>
#include <iterator>

void QuadBatch::clear(void)
{
    vertices_.clear();
    batches_.clear();
    cut_ = false;
}

std::vector<QuadBatch::Vertex> &QuadBatch::add(QuadBatch &other)
{
    for (Batch &b : other.batches_) {
        b.first += (int)(vertices_.size() / 4);
    }
    vertices_.insert(vertices_.end(), other.vertices_.begin(), other.vertices_.end());
    return vertices_;
}

size_t QuadBatch::cut(void)
{
    cut_ = true;
    return batches_.size();
}

void QuadBatch::corners(const Texture &tex, const Vertex (&four)[4])
{
    if (vertices_.size() >= MOST * 4) {
        return;
    }
    Batch *last = batches_.empty() || cut_ ? nullptr : &batches_.back();

    if (last && last->blend == blend && last->program == program &&
        (!tex.gpu || !last->texture || last->texture == tex.gpu)) {
        last->texture = last->texture ? last->texture : tex.gpu;
    } else {
        batches_.push_back({tex.gpu, (int)vertices_.size() / 4, 0, blend, program});
        cut_ = false;
        last = &batches_.back();
    }
    for (const Vertex &corner : four) {
        vertices_.push_back(corner);
        vertices_.back().layer = tex.layer;
    }
    last->count++;
}

bool QuadBatch::beside(const Vertex (&four)[4]) const
{
    auto all = [&](auto &&beyond) {
        return std::all_of(std::begin(four), std::end(four), beyond);
    };
    return all([](const Vertex &v) { return v.x <= 0; }) || all([&](const Vertex &v) { return v.x >= canvas_w; }) ||
           all([](const Vertex &v) { return v.y <= 0; }) || all([&](const Vertex &v) { return v.y >= canvas_h; });
}

void QuadBatch::falling(const Texture &grid, const FallingCells &cells)
{
    if (cells.vertices() > 0) {
        batches_.push_back({grid.gpu, 0, cells.vertices(), Blend::Normal, Program::Falling, cells});
        cut_ = false;
    }
}

void QuadBatch::quad(const Texture &tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
                     color_t tint, int alpha)
{
    const unsigned char r = (unsigned char)(tint >> 16), g = (unsigned char)(tint >> 8), b = (unsigned char)tint;
    const unsigned char a = (unsigned char)alpha;

    if (zoom != 1.0f) {
        zoomed(&x, &y);
        w *= zoom;
        h *= zoom;
    }
    if (x >= canvas_w || y >= canvas_h || x + w <= 0.0f || y + h <= 0.0f) {
        return;
    }
    const Vertex four[4] = {{x, y, u0, v0, r, g, b, a, fx, tex.layer, stand_x, stand_y},
                            {x + w, y, u1, v0, r, g, b, a, fx, tex.layer, stand_x, stand_y},
                            {x, y + h, u0, v1, r, g, b, a, fx, tex.layer, stand_x, stand_y},
                            {x + w, y + h, u1, v1, r, g, b, a, fx, tex.layer, stand_x, stand_y}};

    corners(tex, four);
}

void QuadBatch::turned(const Texture &tex, float mx, float my, float w, float h, float sin_a, float cos_a, color_t tint,
                       int alpha)
{
    const unsigned char r = (unsigned char)(tint >> 16), g = (unsigned char)(tint >> 8), b = (unsigned char)tint;
    const unsigned char a = (unsigned char)alpha;

    if (zoom != 1.0f) {
        zoomed(&mx, &my);
        w *= zoom;
        h *= zoom;
    }
    auto corner = [&](float lx, float ly, float u, float v) {
        lx *= w / 2;
        ly *= h / 2;
        return Vertex{mx + lx * cos_a - ly * sin_a,
                      my + lx * sin_a + ly * cos_a,
                      u,
                      v,
                      r,
                      g,
                      b,
                      a,
                      fx,
                      tex.layer,
                      stand_x,
                      stand_y};
    };
    const Vertex four[4] = {corner(-1, -1, 0, 0), corner(1, -1, 1, 0), corner(-1, 1, 0, 1), corner(1, 1, 1, 1)};

    corners(tex, four);
}
