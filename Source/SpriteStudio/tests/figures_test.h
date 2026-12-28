/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the tests share: small made-up figures and a scratch folder. */
#ifndef FIGURES_TEST_H
#define FIGURES_TEST_H

#include "doctest.h"

#include <filesystem>
#include <string>
#include <unistd.h>

#include "figure/figure.h"
#include "figure/pose.h"

/* a folder that is gone after the case */
struct Scratch {
    std::filesystem::path dir;

    Scratch()
    {
        static int made = 0;

        dir = std::filesystem::temp_directory_path() /
              ("figures-test-" + std::to_string(getpid()) + "-" + std::to_string(made++));
        std::filesystem::create_directories(dir);
    }
    ~Scratch()
    {
        std::error_code ec;

        std::filesystem::remove_all(dir, ec);
    }
    Scratch(const Scratch &) = delete;
    Scratch &operator=(const Scratch &) = delete;

    std::string file(const std::string &name) const
    {
        return (dir / name).string();
    }
};

/* started from another folder, until the case is over */
struct Elsewhere {
    std::filesystem::path before = std::filesystem::current_path();

    explicit Elsewhere(const std::filesystem::path &dir)
    {
        std::filesystem::current_path(dir);
    }
    ~Elsewhere()
    {
        std::filesystem::current_path(before);
    }
    Elsewhere(const Elsewhere &) = delete;
    Elsewhere &operator=(const Elsewhere &) = delete;
};

/* a ball of this radius around the place `at` percent along the bone */
inline Part ball(Bone bone, Side side, double at, double radius, size_t material = 0)
{
    Part p;

    p.name = "Ball";
    p.bone = bone;
    p.side = side;
    p.material = material;
    p.round_start = p.round_end = radius;
    p.rings = {{at, radius, radius, radius}, {at + 1, radius, radius, radius}};
    return p;
}

/* as wide everywhere, `from` and `to` percent of the bone */
inline Part tube(const std::string &name, Bone bone, Side side, double from, double to, double radius,
                 size_t material = 0, Place worn_at = Place::Body)
{
    Part p;

    p.name = name;
    p.bone = bone;
    p.side = side;
    p.material = material;
    p.worn_at = worn_at;
    p.rings = {{from, radius, radius, radius}, {to, radius, radius, radius}};
    return p;
}

/* the same part under another name, and what it belongs to */
inline Part named(const std::string &name, Part p, Place place = Place::Body)
{
    p.name = name;
    p.place = place;
    return p;
}

/* a plain red and a plain green, the same from everywhere */
inline Figure plain_figure(std::vector<Part> parts)
{
    Figure f;

    f.name = "Test";
    f.poses = "test";
    f.materials = {{"red", {200, 0, 0}, 100, 0, 0, 1}, {"green", {0, 200, 0}, 100, 0, 0, 1}};
    f.parts = std::move(parts);
    return f;
}

/* a pose in which every value is another one */
inline Pose odd_pose()
{
    Pose p;
    double n = 1;

    for (const PoseValue &v : POSE_VALUES) {
        p.*v.value = n;
        n += 0.5;
    }
    return p;
}

/* a pose set that can be written to a file: everything it can do is standing still */
inline PoseSet standing()
{
    PoseSet s = PoseSet::still({});

    s.name = "Test";
    return s;
}

#endif
