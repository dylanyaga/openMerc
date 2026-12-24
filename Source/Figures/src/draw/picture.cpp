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

#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_error.h>
#include <algorithm>
#include <limits>

namespace {

constexpr int FINE = 5; /* the large drawing has this many dots along each pixel */
constexpr int DOTS = PICTURE_SIZE * FINE;

struct Dot {
    double depth = -std::numeric_limits<double>::infinity();
    float r = 0, g = 0, b = 0;
    bool covered = false;
};

/* the colour of a surface with this normal (as the eye sees it: right, up, towards it) */
Vec3 lit(const Material &m, const Vec3 &normal, const Vec3 &light)
{
    const double falls = std::clamp(dot(normal, light), 0.0, 1.0), faces = std::clamp(normal.z, 0.0, 1.0);
    const double bright = (m.ambient + m.diffuse * falls * faces + m.shine * std::pow(falls, m.sharpness)) / 100;
    const auto part = [bright](int c) {
        return std::min(c * bright, 255.0);
    };

    return {part(m.colour.r), part(m.colour.g), part(m.colour.b)};
}

struct Corner {
    Vec3 at, normal; /* in dots and towards the eye */
};

double side_of(const Vec3 &a, const Vec3 &b, double x, double y)
{
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

void draw_triangle(std::vector<Dot> &dots, const Corner &a, const Corner &b, const Corner &c, const Material &material,
                   const Vec3 &light)
{
    const double area = side_of(a.at, b.at, c.at.x, c.at.y);

    if (area == 0) {
        return;
    }
    const auto [left, right] = std::minmax({a.at.x, b.at.x, c.at.x});
    const auto [top, bottom] = std::minmax({a.at.y, b.at.y, c.at.y});
    const auto dot_at = [](double v) {
        return (int)std::clamp(v, -1.0, DOTS + 1.0);
    };

    for (int y = std::max(0, dot_at(top)); y <= std::min(DOTS - 1, dot_at(bottom)); y++) {
        for (int x = std::max(0, dot_at(left)); x <= std::min(DOTS - 1, dot_at(right)); x++) {
            const double px = x + 0.5, py = y + 0.5;
            const double u = side_of(b.at, c.at, px, py) / area, v = side_of(c.at, a.at, px, py) / area, w = 1 - u - v;

            if (u < 0 || v < 0 || w < 0) {
                continue;
            }
            Dot &d = dots[(size_t)(y * DOTS + x)];
            const double depth = u * a.at.z + v * b.at.z + w * c.at.z;

            if (depth > d.depth) {
                const Vec3 rgb = lit(material, unit(a.normal * u + b.normal * v + c.normal * w), light);

                d = {depth, (float)rgb.x, (float)rgb.y, (float)rgb.z, true};
            }
        }
    }
}

Picture make_small(const std::vector<Dot> &dots, double cut)
{
    Picture out;

    for (int y = 0; y < PICTURE_SIZE; y++) {
        for (int x = 0; x < PICTURE_SIZE; x++) {
            float r = 0, g = 0, b = 0;
            int covered = 0;

            for (int i = 0; i < FINE * FINE; i++) {
                const Dot &d = dots[(size_t)((y * FINE + i / FINE) * DOTS + x * FINE + i % FINE)];

                r += d.r;
                g += d.g;
                b += d.b;
                covered += d.covered;
            }
            if (covered && covered >= cut * FINE * FINE) {
                const auto mean = [](float sum) {
                    return (uint8_t)std::lround(sum / (FINE * FINE));
                };
                uint8_t *p = &out.rgba[(size_t)(y * PICTURE_SIZE + x) * 4];

                p[0] = mean(r);
                p[1] = mean(g);
                p[2] = mean(b);
                p[3] = 255;
            }
        }
    }
    return out;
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
    const Surface surface = figure_surface(figure, pose);
    const Eye eye(view, yaw);
    const Vec3 light = unit(view.light);
    std::vector<Corner> corners;
    std::vector<Dot> dots((size_t)(DOTS * DOTS));

    corners.reserve(surface.corners.size());
    for (const Surface::Corner &c : surface.corners) {
        const Vec3 p = eye.place(c.at);

        corners.push_back({{p.x * FINE, p.y * FINE, p.z}, eye.direction(c.normal)});
    }
    for (const Surface::Triangle &t : surface.triangles) {
        draw_triangle(dots, corners[(size_t)t.corners[0]], corners[(size_t)t.corners[1]], corners[(size_t)t.corners[2]],
                      figure.materials[(size_t)t.material], light);
    }
    return make_small(dots, view.cut);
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
