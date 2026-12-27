/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "draw/picture.h"

#include "figure/fur.h"

#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_error.h>
#include <algorithm>
#include <limits>

namespace {

/* what a dot of the large drawing shows */
struct Dot {
    float depth;
    int triangle; /* of the surface; -1: nothing */
    float u, v;   /* where in it: the shares of its first two corners */
};

/* The large drawing. Its dots stay for the next picture of this thread: there are many of them. */
struct Large {
    int fine, width;
    std::vector<Dot> &dots;

    Large(int in_pixel, int pixels) : fine(in_pixel), width(pixels * in_pixel), dots(kept())
    {
        dots.assign((size_t)(width * width), {-std::numeric_limits<float>::infinity(), -1, 0, 0});
    }

    /* does `work` with each dot of a pixel that shows something, row by row */
    template <class Work> void each_dot(int x, int y, const Work &work) const
    {
        for (int row = y * fine; row < (y + 1) * fine; row++) {
            for (int column = x * fine; column < (x + 1) * fine; column++) {
                const Dot &d = dots[(size_t)(row * width + column)];

                if (d.triangle >= 0) {
                    work(d);
                }
            }
        }
    }

    /* how many dots of a pixel show something */
    int covered(int x, int y) const
    {
        int n = 0;

        each_dot(x, y, [&n](const Dot &) { n++; });
        return n;
    }

  private:
    static std::vector<Dot> &kept()
    {
        static thread_local std::vector<Dot> d;

        return d;
    }
};

struct SeenCorner {
    Vec3 at, normal; /* the place in dots; both as the eye sees them */
};

/* the colour of a surface with this normal (as the eye sees it: right, up, towards it) */
Vec3 lit(const Material &m, const Vec3 &normal, const Vec3 &light)
{
    const double falls = std::clamp(dot(normal, light), 0.0, 1.0), faces = std::clamp(normal.z, 0.0, 1.0);
    const double bright = (m.ambient + m.diffuse * falls * faces + m.shine * std::pow(falls, m.sharpness)) / 100;
    const auto part = [bright](double c) {
        return std::min(c * bright, 255.0);
    };

    return {part(m.colour.r), part(m.colour.g), part(m.colour.b)};
}

/* by how much the grain of a surface changes the light at this pixel of a part, from -1 to 1 */
double speck(double aside, double down)
{
    uint32_t h = (uint32_t)(int32_t)std::floor(aside) * 73856093u ^ (uint32_t)(int32_t)std::floor(down) * 19349663u;

    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 1023) / 511.5 - 1;
}

/* by how much a pattern changes the light at a place of a part: -1 is its darkest mark */
double mark(Pattern pattern, double round, double down)
{
    const auto within = [](double v, double length) { /* how far into its repeat, 0 to 1 */
                                                      return v / length - std::floor(v / length);
    };

    switch (pattern) {
    case Pattern::Stripes: /* zigzag bands */
        return within(down + 3 * std::abs(within(round, 6) - 0.5), 5) < 0.4 ? -1 : 0;
    case Pattern::Spots: {
        const double across = std::floor(round / 4), along = std::floor(down / 4);

        if (speck(across * 7, along * 13) > 0.1) {
            return 0;
        }
        return std::hypot(round - across * 4 - 2, down - along * 4 - 2) < 1.6 ? -1 : 0;
    }
    case Pattern::Scales: { /* rows, every other one half a scale along */
        const double row = std::floor(down / 2.5), across = within(round + (within(row, 2) > 0.25 ? 1.5 : 0), 3);

        return within(down, 2.5) > 0.6 || across < 0.25 ? -1 : 0.35;
    }
    case Pattern::Fur:
        return fur_mark(round, down);
    default:
        return 0;
    }
}

/* of the triangle a, b and x, y; under 0 if they go around it the other way */
double twice_area(const Vec3 &a, const Vec3 &b, double x, double y)
{
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

void draw_triangle(Large &large, int number, const Vec3 &a, const Vec3 &b, const Vec3 &c)
{
    const double area = twice_area(a, b, c.x, c.y);

    if (area >= 0) { /* seen from behind: the front of the same part hides it */
        return;
    }
    const auto [left, right] = std::minmax({a.x, b.x, c.x});
    const auto [top, bottom] = std::minmax({a.y, b.y, c.y});
    const auto within = [&large](double v) {
        return (int)std::clamp(v, -1.0, (double)large.width);
    };

    const int from = std::max(0, within(left)), to = std::min(large.width - 1, within(right));
    /* the shares of the corners a and b at a dot, and what they change by from one dot to the next */
    const double u_step = (b.y - c.y) / area, v_step = (c.y - a.y) / area;

    for (int y = std::max(0, within(top)); y <= std::min(large.width - 1, within(bottom)); y++) {
        double u = twice_area(b, c, from + 0.5, y + 0.5) / area, v = twice_area(c, a, from + 0.5, y + 0.5) / area;
        Dot *d = &large.dots[(size_t)(y * large.width + from)];

        for (int x = from; x <= to; x++, d++, u += u_step, v += v_step) {
            if (u < 0 || v < 0 || u + v > 1) {
                continue;
            }
            const float depth = (float)(c.z + u * (a.z - c.z) + v * (b.z - c.z));

            if (depth > d->depth) {
                *d = {depth, number, (float)u, (float)v};
            }
        }
    }
}

/* a surface as the eye sees it */
struct SeenSurface {
    const Surface &surface;
    std::vector<SeenCorner> corners;
    Vec3 light;
    bool inside = true; /* all of it is in the picture */

    SeenSurface(const Surface &s, double yaw, const View &view) : surface(s), light(unit(view.light))
    {
        const Eye eye(view, yaw);

        corners.reserve(surface.corners.size());
        for (const Surface::Corner &c : surface.corners) {
            const Vec3 p = eye.place(c.at);

            corners.push_back({{p.x * view.fine, p.y * view.fine, p.z}, eye.direction(c.normal)});
            inside = inside && p.x >= 0 && p.y >= 0 && p.x <= PICTURE_SIZE && p.y <= PICTURE_SIZE;
        }
    }

    /* `moved` to the right and down by so many pixels */
    void draw(Large &large, int moved) const
    {
        const Vec3 by = Vec3{(double)moved, (double)moved, 0} * large.fine;

        for (size_t i = 0; i < surface.triangles.size(); i++) {
            const auto &[a, b, c] = surface.triangles[i].corners;

            draw_triangle(large, (int)i, corners[(size_t)a].at + by, corners[(size_t)b].at + by,
                          corners[(size_t)c].at + by);
        }
    }

    Vec3 colour_of(const Dot &d) const
    {
        const Surface::Triangle &t = surface.triangles[(size_t)d.triangle];
        const auto between = [&](const auto &all, auto what) {
            return all[(size_t)t.corners[0]].*what * d.u + all[(size_t)t.corners[1]].*what * d.v +
                   all[(size_t)t.corners[2]].*what * (1 - d.u - d.v);
        };
        const auto on_part = [&](double Surface::Corner::*way) {
            return between(surface.corners, way);
        };
        const int material =
                t.emblem < 0 ? t.material
                             : surface.emblems[(size_t)t.emblem].material_at(
                                       on_part(&Surface::Corner::aside), on_part(&Surface::Corner::down), t.material);
        const Material &m = surface.materials[(size_t)material];
        const Vec3 colour = lit(m, unit(between(corners, &SeenCorner::normal)), light);

        if (!m.grain && m.pattern == Pattern::Plain) {
            return colour;
        }
        const double aside = on_part(&Surface::Corner::aside), down = on_part(&Surface::Corner::down);
        const double by = (1 + m.grain / 100 * speck(aside, down)) *
                          (1 + m.marked / 100 * mark(m.pattern, aside + on_part(&Surface::Corner::ahead), down));

        return {std::min(colour.x * by, 255.0), std::min(colour.y * by, 255.0), std::min(colour.z * by, 255.0)};
    }
};

Picture make_small(const Large &large, double cut, const SeenSurface &seen)
{
    const int in_pixel = large.fine * large.fine;
    Picture out;

    for (int y = 0; y < PICTURE_SIZE; y++) {
        for (int x = 0; x < PICTURE_SIZE; x++) {
            const int covered = large.covered(x, y);

            if (covered && covered >= cut * in_pixel) {
                Vec3 sum;

                large.each_dot(x, y, [&](const Dot &d) { sum += seen.colour_of(d); });
                const auto mean = [in_pixel](double v) {
                    return (uint8_t)std::lround(v / in_pixel);
                };
                uint8_t *p = &out.rgba[(size_t)(y * PICTURE_SIZE + x) * 4];

                p[0] = mean(sum.x);
                p[1] = mean(sum.y);
                p[2] = mean(sum.z);
                p[3] = 255;
            }
        }
    }
    return out;
}

/* how many pixels it has beyond the edge of the picture: drawn once more, with room around it */
int pixels_outside(const SeenSurface &seen, const View &view)
{
    constexpr int ROOM = 32, ALL = PICTURE_SIZE + 2 * ROOM;
    const auto in_picture = [](int at) {
        return at >= ROOM && at < ROOM + PICTURE_SIZE;
    };
    Large wide(view.fine, ALL);
    int outside = 0;

    seen.draw(wide, ROOM);
    for (int y = 0; y < ALL; y++) {
        for (int x = 0; x < ALL; x++) {
            const int covered = in_picture(x) && in_picture(y) ? 0 : wide.covered(x, y);

            outside += covered && covered >= view.cut * view.fine * view.fine;
        }
    }
    return outside;
}

} // namespace

Eye::Eye(const View &view, double yaw)
    : turn(about_z(yaw)), sine(std::sin(radians(view.elevation))), cosine(std::cos(radians(view.elevation))),
      ground(view.ground)
{}

Vec3 Eye::direction(const Vec3 &v) const
{
    const Vec3 w = turn * v; /* y goes away from the eye */

    return {w.x, w.y * sine + w.z * cosine, w.z * sine - w.y * cosine};
}

Vec3 Eye::place(const Vec3 &v) const
{
    const Vec3 d = direction(v);

    return {PICTURE_SIZE / 2 + d.x, ground - d.y, d.z};
}

Picture draw_figure(const Figure &figure, const Pose &pose, double yaw, const View &view)
{
    return draw_surface(figure_surface(figure, pose), yaw, view);
}

Picture draw_surface(const Surface &surface, double yaw, const View &view)
{
    const SeenSurface seen(surface, yaw, view);
    Large large(view.fine, PICTURE_SIZE);

    seen.draw(large, 0);
    Picture out = make_small(large, view.cut, seen);

    out.lost = seen.inside ? 0 : pixels_outside(seen, view);
    return out;
}

bool save_png(const Picture &picture, const std::string &path, std::string &err)
{
    /* SDL only reads the pixels here */
    SDL_Surface *s = SDL_CreateSurfaceFrom(PICTURE_SIZE, PICTURE_SIZE, SDL_PIXELFORMAT_RGBA32,
                                           const_cast<uint8_t *>(picture.rgba.data()), PICTURE_SIZE * 4);
    const bool saved = s && SDL_SavePNG(s, path.c_str());

    if (!saved) {
        err = path + ": " + SDL_GetError();
    }
    SDL_DestroySurface(s);
    return saved;
}
