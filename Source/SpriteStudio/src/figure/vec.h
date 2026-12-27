/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Points and turns in three dimensions. A figure looks along x, its left is y, up is z; one unit is one pixel. */
#ifndef FIGURES_VEC_H
#define FIGURES_VEC_H

#include <cmath>
#include <numbers>

struct Vec3 {
    double x = 0, y = 0, z = 0;

    Vec3 operator+(const Vec3 &o) const
    {
        return {x + o.x, y + o.y, z + o.z};
    }
    Vec3 operator-(const Vec3 &o) const
    {
        return {x - o.x, y - o.y, z - o.z};
    }
    Vec3 operator*(double f) const
    {
        return {x * f, y * f, z * f};
    }
    bool operator==(const Vec3 &) const = default;
    Vec3 &operator+=(const Vec3 &o)
    {
        return *this = *this + o;
    }
};

inline double dot(const Vec3 &a, const Vec3 &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 cross(const Vec3 &a, const Vec3 &b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline double length(const Vec3 &a)
{
    return std::sqrt(dot(a, a));
}

/* nothing stays nothing */
inline Vec3 unit(const Vec3 &a)
{
    const double l = length(a);

    return l > 0 ? a * (1 / l) : a;
}

/* a turn, by where it takes the three axes */
struct Turn {
    Vec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};

    Vec3 operator*(const Vec3 &v) const
    {
        return x * v.x + y * v.y + z * v.z;
    }
    /* first o, then this */
    Turn operator*(const Turn &o) const
    {
        return {*this * o.x, *this * o.y, *this * o.z};
    }
};

inline double radians(double degrees)
{
    return degrees * std::numbers::pi / 180;
}
inline double degrees(double radians)
{
    return radians * 180 / std::numbers::pi;
}

/* about x: his left side rises */
inline Turn about_x(double degrees)
{
    const double c = std::cos(radians(degrees)), s = std::sin(radians(degrees));

    return {{1, 0, 0}, {0, c, s}, {0, -s, c}};
}

/* about y: what points up tips forwards, what hangs down swings back */
inline Turn about_y(double degrees)
{
    const double c = std::cos(radians(degrees)), s = std::sin(radians(degrees));

    return {{c, 0, -s}, {0, 1, 0}, {s, 0, c}};
}

/* about z: what points forwards goes to his left */
inline Turn about_z(double degrees)
{
    const double c = std::cos(radians(degrees)), s = std::sin(radians(degrees));

    return {{c, s, 0}, {-s, c, 0}, {0, 0, 1}};
}

/* v turned about an axis of length 1 */
inline Vec3 turned(const Vec3 &v, const Vec3 &axis, double degrees)
{
    const double c = std::cos(radians(degrees)), s = std::sin(radians(degrees));

    return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1 - c));
}

#endif
