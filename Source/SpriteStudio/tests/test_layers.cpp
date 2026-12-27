/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What is worn over something covers it, and what hangs from his head lies on him. */
#include "figures_test.h"

#include <algorithm>
#include <cmath>

#include "figure/figure_text.h"
#include "figure/layers.h"
#include "figure/skeleton.h"
#include "figure/surface.h"

namespace {

/* round, as thick from one place on the bone to the other */
Part tube(const std::string &name, Bone bone, Side side, double from, double to, double radius, size_t material = 0)
{
    Part p;

    p.name = name;
    p.bone = bone;
    p.side = side;
    p.material = material;
    p.rings = {{from, radius, radius, radius}, {to, radius, radius, radius}};
    return p;
}

/* put on him: the parts are the thing's own; `covers` are the parts of his body it gives its own colour, `dyed` */
Figure wearing(Figure f, Place place, std::vector<Part> parts, const std::string &covers = "", size_t dyed = 1)
{
    Worn w{place, "Thing", {}, {}};

    if (covers != "") {
        w.covers = {{covers, dyed}};
    }
    f.worn.push_back(w);
    for (Part &p : parts) {
        p.place = place;
        f.parts.push_back(p);
    }
    return f;
}

/* how far a part goes from the middle of the bone between two places on it, at most; -1 if it has nothing there */
double thick(const Figure &f, const Pose &pose, const std::string &name, Bone bone, double from, double to)
{
    const Surface s = figure_surface(f, pose);
    const PlacedBone b = place_bones(f.body, pose).bone(bone, Side::Right);
    double most = -1;

    for (const Surface::Triangle &t : s.triangles) {
        const Surface::Piece &p = s.pieces[(size_t)t.piece];

        if (p.name != name || p.side == Side::Left) {
            continue;
        }
        for (const int c : t.corners) {
            const Vec3 d = s.corners[(size_t)c].at - b.from;
            const double at = dot(d, b.along) / b.length * 100;

            if (at >= from && at <= to) {
                most = std::max(most, std::hypot(dot(d, b.front), dot(d, b.out)));
            }
        }
    }
    return most;
}

/* how far the part reaches before the middle of his torso (way 1), or behind it (-1) */
double farthest(const Figure &f, const Pose &pose, const std::string &name, double way)
{
    const Surface s = figure_surface(f, pose);
    const PlacedBone torso = place_bones(f.body, pose).bone(Bone::Torso, Side::Right);
    double most = -1000;

    for (const Surface::Triangle &t : s.triangles) {
        for (const int c : t.corners) {
            if (s.pieces[(size_t)t.piece].name == name) {
                most = std::max(most, way * dot(s.corners[(size_t)c].at - torso.from, torso.front));
            }
        }
    }
    return most;
}

Figure bare(Part part)
{
    return plain_figure({std::move(part)});
}

const Pose UPRIGHT;

} // namespace

TEST_CASE("a leg is pressed into the trousers that are tighter than it, and is free beyond their end")
{
    const Figure leg = bare(tube("Leg", Bone::Thigh, Side::Both, 0, 100, 3));
    const Figure he = wearing(leg, Place::Legs, {tube("Trousers", Bone::Thigh, Side::Both, 0, 50, 2.5)});

    CHECK(thick(leg, UPRIGHT, "Leg", Bone::Thigh, 1, 49) == doctest::Approx(3));
    CHECK(thick(he, UPRIGHT, "Leg", Bone::Thigh, 1, 50) < 2.4);
    CHECK(thick(he, UPRIGHT, "Trousers", Bone::Thigh, 0, 50) == doctest::Approx(2.5));
    /* free at once: less than a pixel above the edge, though the leg has no ring of its own there */
    const double pixel = 100 / he.body.thigh;

    CHECK(thick(he, UPRIGHT, "Leg", Bone::Thigh, 50.1, 50 + pixel) == doctest::Approx(3));
    CHECK(thick(he, UPRIGHT, "Leg", Bone::Thigh, 90, 100) == doctest::Approx(3));

    Figure loose = he;

    loose.parts[1].rings = {{0, 4, 4, 4}, {50, 4, 4, 4}};
    CHECK_MESSAGE(thick(loose, UPRIGHT, "Leg", Bone::Thigh, 1, 49) == doctest::Approx(3), "what has room stays");
}

TEST_CASE("the farther out something is worn the deeper is what is under it")
{
    const Figure he = wearing(bare(tube("Trunk", Bone::Torso, Side::Middle, 0, 100, 4)), Place::Top,
                              {tube("Shirt", Bone::Torso, Side::Middle, 0, 100, 4)});
    const Figure clad = wearing(he, Place::Over, {tube("Tabard", Bone::Torso, Side::Middle, 0, 100, 4)});
    const auto at_middle = [&clad](const std::string &name) {
        return thick(clad, UPRIGHT, name, Bone::Torso, 30, 70);
    };

    CHECK(at_middle("Tabard") == doctest::Approx(4));
    CHECK(at_middle("Shirt") < 3.8);
    CHECK(at_middle("Trunk") < at_middle("Shirt") - 0.2);
}

TEST_CASE("a part that goes farther to the front than to the back covers him on each side as far as it goes")
{
    Part bulge = tube("Shirt", Bone::Torso, Side::Middle, 0, 100, 3);

    for (Ring &r : bulge.rings) {
        r.back = 1;
    }
    Figure he = wearing(bare(tube("Trunk", Bone::Torso, Side::Middle, 0, 100, 2)), Place::Top, {bulge});

    CHECK(farthest(he, UPRIGHT, "Trunk", -1) < 1);
    CHECK(farthest(he, UPRIGHT, "Trunk", 1) == doctest::Approx(2));
}

TEST_CASE("cloth that hangs around him covers what is on his hips")
{
    Part skirt = tube("Skirt", Bone::Hips, Side::Middle, -100, 0, 3);

    skirt.hang = Hang::Closed;
    const Figure he = bare(tube("Seat", Bone::Hips, Side::Middle, -90, -10, 4));

    CHECK(thick(he, UPRIGHT, "Seat", Bone::Hips, -80, -20) == doctest::Approx(4));
    CHECK(thick(wearing(he, Place::Top, {skirt}), UPRIGHT, "Seat", Bone::Hips, -80, -20) < 3);
}

TEST_CASE("a shoulder piece presses the arm in only as long as it goes with the arm")
{
    const Figure he = wearing(bare(tube("Arm", Bone::UpperArm, Side::Both, 0, 100, 2)), Place::Shoulders,
                              {tube("Pad", Bone::UpperArm, Side::Both, 0, 60, 1.5)});
    Pose raised;

    raised.right_arm_out = 150;
    CHECK(thick(he, UPRIGHT, "Arm", Bone::UpperArm, 10, 50) < 1.5);
    CHECK(thick(he, raised, "Arm", Bone::UpperArm, 10, 50) == doctest::Approx(2));
}

TEST_CASE("what lies on one side only presses nothing in")
{
    Part greave = tube("Greave", Bone::Shin, Side::Both, 0, 100, 2);
    const Figure calf = bare(tube("Calf", Bone::Shin, Side::Both, 0, 100, 3));

    CHECK(thick(wearing(calf, Place::Feet, {greave}), UPRIGHT, "Calf", Bone::Shin, 10, 90) < 2);
    greave.plate = true;
    CHECK(thick(wearing(calf, Place::Feet, {greave}), UPRIGHT, "Calf", Bone::Shin, 10, 90) == doctest::Approx(3));
}

TEST_CASE("a calf that ends a little above the boot is not pulled down into it, a hip in the trousers is")
{
    Part calf = tube("Calf", Bone::Shin, Side::Both, 0, 100, 2);
    const Figure booted = wearing(bare(calf), Place::Feet, {tube("Boot", Bone::Shin, Side::Both, 20, 100, 1.5)});

    CHECK(booted.body.shin * 0.2 < 3);
    CHECK(thick(booted, UPRIGHT, "Calf", Bone::Shin, -1, 1) == doctest::Approx(2));

    Part thigh = tube("Thigh", Bone::Thigh, Side::Both, 0, 100, 3);

    thigh.round_start = 2;
    CHECK(thick(bare(thigh), UPRIGHT, "Thigh", Bone::Thigh, -50, -1) > 2);
    CHECK(thick(wearing(bare(thigh), Place::Legs, {tube("Trousers", Bone::Thigh, Side::Both, 0, 100, 3)}), UPRIGHT,
                "Thigh", Bone::Thigh, -50, -1) == -1);
}

TEST_CASE("what a thing colours of his body is a part of that thing")
{
    const Figure he = bare(tube("Trunk", Bone::Torso, Side::Middle, 0, 100, 4));
    const std::vector<Part> skirt = {tube("Skirt", Bone::Torso, Side::Middle, 0, 40, 3.5, 1)};
    const auto trunk = [](const Figure &f) {
        return thick(f, UPRIGHT, "Trunk", Bone::Torso, 5, 35);
    };

    CHECK(trunk(wearing(he, Place::Top, skirt)) < 3.5);
    CHECK_MESSAGE(trunk(wearing(he, Place::Top, skirt, "Trunk", 1)) == doctest::Approx(4), "one cloth with the skirt");
    CHECK_MESSAGE(trunk(wearing(he, Place::Top, skirt, "Trunk", 0)) < 3.5, "a belt of another material is over it");

    /* the shirt he is painted with goes over the trousers */
    const Figure trousers = wearing(he, Place::Legs, {tube("Waist", Bone::Torso, Side::Middle, 0, 20, 4.5)});

    CHECK(thick(trousers, UPRIGHT, "Waist", Bone::Torso, 0, 20) == doctest::Approx(4.5));
    CHECK(thick(wearing(trousers, Place::Top, {}, "Trunk"), UPRIGHT, "Waist", Bone::Torso, 0, 20) < 4);
}

TEST_CASE("the bones in an arm he wears stay inside its flesh")
{
    const Figure he = bare(tube("Upper arm", Bone::UpperArm, Side::Both, 0, 100, 2));
    const Figure rotten =
            wearing(he, Place::RightArm, {tube("Bone", Bone::UpperArm, Side::Both, 0, 100, 1, 1)}, "Upper arm", 0);

    CHECK(thick(rotten, UPRIGHT, "Upper arm", Bone::UpperArm, 10, 90) == doctest::Approx(2));
}

TEST_CASE("a cloak covers his back and leaves his front alone, also when he bends")
{
    const Figure he = bare(tube("Trunk", Bone::Torso, Side::Middle, 0, 100, 4));
    Part upper = tube("Cape", Bone::Torso, Side::Middle, 0, 100, 3), lower = upper;

    lower.name = "Cape below";
    lower.bone = Bone::Hips;
    lower.hang = Hang::Open;
    lower.rings = {{-100, 3, 3, 3}, {0, 3, 3, 3}};
    const Figure cloaked = wearing(he, Place::Back, {upper, lower});

    Pose bent;

    bent.lean = 50;
    for (const Pose &p : {UPRIGHT, bent}) {
        CHECK(farthest(cloaked, p, "Trunk", 1) == doctest::Approx(4));
        CHECK(farthest(cloaked, p, "Trunk", -1) < 3);
    }
}

TEST_CASE("the seam of a cloak's halves covers him however he bends, whichever way it is rounded")
{
    const Figure cloaked = wearing(bare(tube("Trunk", Bone::Torso, Side::Middle, 0, 100, 4)), Place::Back,
                                   {tube("Cape", Bone::Torso, Side::Middle, 0, 100, 3)});
    double most = 0;

    for (int lean = -90; lean <= 120; lean += 7) {
        Pose bent;

        bent.lean = lean;
        most = std::max(most, farthest(cloaked, bent, "Trunk", -1));
    }
    CHECK(most < 3);
}

TEST_CASE("under the arc of a cloak around bent hips the trunk is pressed in too")
{
    /* it goes 3 pixels below the waist: bent, that is behind him, above the hips' half and below the torso's */
    const Figure he = bare(tube("Trunk", Bone::Torso, Side::Middle, -20, 100, 4));
    Part upper = tube("Cape", Bone::Torso, Side::Middle, 0, 100, 3),
         lower = tube("Cape below", Bone::Hips, Side::Middle, -100, 0, 3);

    lower.hang = Hang::Open;
    const Figure cloaked = wearing(he, Place::Back, {upper, lower});
    Pose bent;

    bent.lean = 60;
    const auto in_wedge = [&bent](const Figure &f) {
        const Surface s = figure_surface(f, bent);
        const Skeleton bones = place_bones(f.body, bent);
        const PlacedBone &hips = bones.bone(Bone::Hips, Side::Right), &torso = bones.bone(Bone::Torso, Side::Right);
        double most = 0;

        for (const Surface::Triangle &t : s.triangles) {
            for (const int c : t.corners) {
                const Vec3 d = s.corners[(size_t)c].at - hips.from;

                if (s.pieces[(size_t)t.piece].name == "Trunk" && dot(d, hips.along) > 0.1 &&
                    dot(d, torso.along) < -0.1) {
                    most = std::max(most, length(d));
                }
            }
        }
        return most;
    };

    CHECK(in_wedge(he) > 4);
    CHECK(in_wedge(cloaked) < 3);
}

TEST_CASE("cloth that is worn farther out hangs over the rest, whatever hangs all around him")
{
    const auto skirt = [](const std::string &name, Hang hang, double radius) {
        Part p = tube(name, Bone::Hips, Side::Middle, -100, 0, radius);

        p.hang = hang;
        return p;
    };
    const Figure he = bare(tube("Leg", Bone::Thigh, Side::Both, 0, 100, 2));
    const Figure tunic = wearing(he, Place::Top, {skirt("Tunic", Hang::Closed, 6)});
    const Figure clad = wearing(tunic, Place::Over, {skirt("Tabard", Hang::Closed, 4)});

    CHECK(thick(clad, UPRIGHT, "Tabard", Bone::Hips, -90, -10) > thick(clad, UPRIGHT, "Tunic", Bone::Hips, -90, -10));
}

TEST_CASE("the points of a skirt are under the skirt")
{
    Part wrap = tube("Wrap", Bone::Hips, Side::Middle, -100, 0, 2.5),
         point = tube("Point", Bone::Hips, Side::Middle, -90, 0, 1);

    wrap.hang = Hang::Closed;
    point.hang = Hang::Flap;
    point.shift_front = 3;
    const Figure he = wearing(bare(tube("Leg", Bone::Thigh, Side::Both, 0, 100, 2)), Place::Top, {wrap, point});

    CHECK(farthest(he, UPRIGHT, "Wrap", 1) > farthest(he, UPRIGHT, "Point", 1));
}

TEST_CASE("that a part lies on one side only is kept in the file")
{
    Figure f = plain_figure({ball(Bone::Shin, Side::Both, 20, 1.5), ball(Bone::Head, Side::Middle, 40, 2, 1)}), back;
    std::string err;

    f.parts[0].plate = true;
    const std::string text = figure_toml(f);

    REQUIRE_MESSAGE(figure_from_toml(text, back, err), err);
    CHECK(back == f);
    CHECK(text.find(", \"plate\",\n") != std::string::npos);
}

namespace {

/* how far the lowest end of what hangs from his head is before his torso's middle */
double tip_before(const Figure &f, const Pose &pose)
{
    const Surface s = figure_surface(f, pose);
    const Skeleton bones = place_bones(f.body, pose);
    const PlacedBone &torso = bones.bone(Bone::Torso, Side::Right), &head = bones.bone(Bone::Head, Side::Right);
    double lowest = 1000, before = 0;

    for (const Surface::Triangle &t : s.triangles) {
        for (const int c : t.corners) {
            const Vec3 &at = s.corners[(size_t)c].at;

            if (const double up = dot(at - head.from, head.along);
                s.pieces[(size_t)t.piece].name == "Braid" && up < lowest) {
                lowest = up;
                before = dot(at - torso.from, torso.front);
            }
        }
    }
    return before;
}

/* a thin braid down to there (percent of the head), so far before the head or behind it */
Figure braided(double down, double before, Place place = Place::Hair)
{
    Part braid = tube("Braid", Bone::Head, Side::Middle, down, 0, 0.3, 1);

    braid.shift_front = before;
    return wearing(bare(tube("Trunk", Bone::Torso, Side::Middle, 0, 100, 4)), place, {braid});
}

} // namespace

TEST_CASE("a braid lies on his chest or his back and never goes through him")
{
    CHECK(tip_before(braided(-150, 2), UPRIGHT) > 4);
    CHECK(tip_before(braided(-150, -2), UPRIGHT) < -4);
    CHECK_MESSAGE(tip_before(braided(-150, 6), UPRIGHT) == doctest::Approx(6).epsilon(0.06), "it has room there");

    CHECK_MESSAGE(tip_before(braided(-150, 2, Place::Beard), UPRIGHT) > 4, "a beard does the same");

    /* a pixel of it lies on him, however thick it is */
    for (const double side : {1.0, -1.0}) {
        Figure thick_one = braided(-150, 2 * side);

        for (Ring &r : thick_one.parts[1].rings) {
            r.wide = r.fore = r.back = 1.5;
        }
        CHECK(farthest(thick_one, UPRIGHT, "Braid", side) == doctest::Approx(5).epsilon(0.03));
    }
    /* from where he is the thickest it falls straight */
    Figure stout = braided(-250, 2);

    stout.parts[0].rings = {{0, 2, 2, 2}, {40, 2, 2, 2}, {60, 5, 5, 5}, {100, 5, 5, 5}};
    CHECK(tip_before(stout, UPRIGHT) > 5);

    /* the head bent back over a trunk: stiff, the braid before him would come out of his back */
    Pose looks_up;

    looks_up.nod = -60;
    CHECK(tip_before(braided(-150, 2), looks_up) > 4);
    looks_up.nod = 60;
    CHECK(tip_before(braided(-150, 2), looks_up) > 4);
    CHECK(tip_before(braided(-150, -2), looks_up) < -4);
}

TEST_CASE("hair that only goes down to the neck stays with the head, and so does what is on the trunk")
{
    CHECK(tip_before(braided(-40, 2), UPRIGHT) < 2.4);

    Figure long_hair = braided(-150, 2);

    long_hair.parts[1] = tube("Long hair", Bone::Torso, Side::Middle, -60, 100, 1, 1);
    long_hair.parts[1].place = Place::Hair;
    CHECK(thick(long_hair, UPRIGHT, "Long hair", Bone::Torso, 40, 100) == doctest::Approx(1));
}

TEST_CASE("a braid lies over what he wears, and over a cloak only behind him")
{
    const auto clad = [](double before, Place place, double radius) {
        return wearing(braided(-150, before), place, {tube("Cloth", Bone::Torso, Side::Middle, 0, 100, radius)});
    };

    CHECK(tip_before(clad(2, Place::Top, 5), UPRIGHT) > 5);
    CHECK(tip_before(clad(-2, Place::Back, 5), UPRIGHT) < -5);
    CHECK(tip_before(clad(2, Place::Back, 7), UPRIGHT) < 6);
}
