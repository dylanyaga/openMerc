/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What he wears on a shoulder is not in his head, and stays where it is when the arm goes forward or up. */
#include "figures_test.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "figure/clear_arms.h"
#include "figure/skeleton.h"
#include "figure/surface.h"

namespace {

constexpr double HEAD = 5, PIECE = 2; /* how thick they are, from the middle */
constexpr double MOST = 3;            /* pixels a piece is moved at most */
constexpr double SEEN = 0.3;          /* pixels: less of it in his head does not count */
constexpr double STEP = 0.25;

Part tube(Bone bone, Side side, double from, double to, double radius, Place worn_at)
{
    Part p;

    p.name = "Tube";
    p.bone = bone;
    p.side = side;
    p.worn_at = worn_at;
    p.rings = {{from, radius, radius, radius}, {to, radius, radius, radius}};
    return p;
}

const Part SKULL = tube(Bone::Head, Side::Middle, 0, 100, HEAD, Place::Body);

Part piece(Side side = Side::Both, double radius = PIECE)
{
    return tube(Bone::UpperArm, side, -10, 10, radius, Place::Shoulders);
}

PlacedBone &arm_of(Skeleton &s, Side side)
{
    return s.bones[(int)Bone::UpperArm][side == Side::Left ? 1 : 0];
}

/* he stands, and the middle of what is on his shoulders is so many pixels to the side of the middle of his head, at this
   percent of its height */
Skeleton beside_head(const Figure &f, double pixels, double at = 50)
{
    Skeleton s = place_bones(f.body, {});

    for (const Side side : {Side::Right, Side::Left}) {
        arm_of(s, side).from = s.bone(Bone::Head, side).point(at) + s.bone(Bone::Torso, side).out * pixels;
    }
    return s;
}

/* how far a side's pieces are moved from there */
Vec3 moved(const Figure &f, const Skeleton &from, Side side = Side::Right)
{
    Skeleton s = from;

    clear_shoulders(s, f);
    return s.bone(Bone::UpperArm, side).from - from.bone(Bone::UpperArm, side).from;
}

} // namespace

TEST_CASE("a shoulder piece in his head is moved out of it to the side, no farther than it has to be")
{
    const Figure f = plain_figure({SKULL, piece()});

    for (const double deep : {1.0, 2.0}) {
        const Skeleton s = beside_head(f, HEAD + PIECE - deep);

        for (const Side side : {Side::Right, Side::Left}) {
            const Vec3 by = moved(f, s, side);
            const double out = dot(by, s.bone(Bone::Torso, side).out);

            CHECK(out >= deep - SEEN - 1e-9);
            CHECK(out <= deep - SEEN + STEP);
            CHECK_MESSAGE(length(by) == doctest::Approx(out), "neither back into his cape nor up");
        }
    }
}

TEST_CASE("a shoulder piece beside his head stays where it is")
{
    const Figure f = plain_figure({SKULL, piece()});

    CHECK(length(moved(f, beside_head(f, HEAD + PIECE + 0.1))) == 0);
    CHECK_MESSAGE(length(moved(f, beside_head(f, HEAD + PIECE - SEEN + 0.1))) == 0, "so little is not seen");
    CHECK_MESSAGE(length(moved(f, beside_head(f, 1, -40))) == 0, "it is below his head");
}

TEST_CASE("a shoulder piece stays on the shoulder, however large the head is")
{
    const Figure f = plain_figure({tube(Bone::Head, Side::Middle, 0, 100, 20, Place::Body), piece()});

    CHECK(length(moved(f, beside_head(f, 10))) == doctest::Approx(MOST));
}

TEST_CASE("a round chin and a hat are of his head, hair gives way")
{
    Part chin = tube(Bone::Head, Side::Middle, 60, 100, HEAD, Place::Body);
    const Skeleton low = beside_head(plain_figure({chin, piece()}), 3, 45);

    CHECK(length(moved(plain_figure({chin, piece()}), low)) == 0);
    chin.round_start = 4;
    CHECK(length(moved(plain_figure({chin, piece()}), low)) > 1);
    /* the chin gets thinner towards its end: here a thin piece is beside it */
    const double chin_ends = 60 - 100 * chin.round_start / low.bone(Bone::Head, Side::Right).length;
    const Figure thin = plain_figure({chin, tube(Bone::UpperArm, Side::Both, 0, 0.1, 0.1, Place::Shoulders)});

    CHECK(length(moved(thin, beside_head(thin, HEAD - 1, chin_ends + 1))) == 0);
    CHECK(length(moved(thin, beside_head(thin, HEAD - 1, 59))) > 0);
    CHECK_MESSAGE(arm_in_body(plain_figure({chin, tube(Bone::UpperArm, Side::Both, 0, 100, 1, Place::Body)}),
                              beside_head(thin, 0, 55), Side::Right) == 0,
                  "an arm is not turned for a chin");

    for (const auto &[worn_at, moves] : {std::pair{Place::Hat, true}, {Place::Hair, false}, {Place::Beard, false}}) {
        const Figure f = plain_figure({tube(Bone::Head, Side::Middle, 0, 100, HEAD, worn_at), piece()});

        CHECK((length(moved(f, beside_head(f, HEAD))) > 0) == moves);
    }
}

TEST_CASE("the pieces on one shoulder are moved together, and only for what is in his head there")
{
    const Figure f = plain_figure({SKULL, piece(Side::Right), piece(Side::Left), piece(Side::Left, PIECE + 1)});
    const Skeleton s = beside_head(f, HEAD + PIECE + 0.5);

    CHECK(length(moved(f, s, Side::Right)) == 0);
    CHECK(length(moved(f, s, Side::Left)) > 0);

    /* his trunk is not in their way */
    const Figure stout = plain_figure({tube(Bone::Torso, Side::Middle, 0, 200, 20, Place::Body), piece()});

    CHECK(length(moved(stout, beside_head(stout, 5))) == 0);

    /* a sleeve is where the arm is */
    const Figure sleeve = plain_figure({SKULL, tube(Bone::UpperArm, Side::Both, -10, 10, PIECE, Place::Arms)});

    CHECK(length(moved(sleeve, beside_head(sleeve, HEAD))) == 0);
}

TEST_CASE("the whole outside of a shoulder piece is looked at")
{
    Part barrel = piece();

    barrel.rings = {{-40, 0.5, 0.5, 0.5}, {0, 3, 3, 3}, {40, 0.5, 0.5, 0.5}};
    const Figure f = plain_figure({SKULL, barrel});

    CHECK(length(moved(f, beside_head(f, HEAD + 2))) > 0);
    CHECK(length(moved(f, beside_head(f, HEAD + 3.1))) == 0);

    Part aside = piece(); /* its middle is not on the bone */

    aside.shift_out = -2;
    const Figure g = plain_figure({SKULL, aside});

    CHECK(length(moved(g, beside_head(g, HEAD + PIECE + 1))) > 0);
}

TEST_CASE("a shoulder piece before or behind his head is moved only if it reaches into it")
{
    /* the piece is so many pixels before the middle of his head */
    const auto moved_at = [](const Part &p, double before) {
        const Figure f = plain_figure({SKULL, p});
        Skeleton s = beside_head(f, 0);

        arm_of(s, Side::Right).from += s.bone(Bone::Torso, Side::Right).front * before;
        return length(moved(f, s));
    };
    Part flat = piece(); /* it reaches farther forward than back */

    flat.rings = {{-10, 0.5, 4, 0.5}, {10, 0.5, 4, 0.5}};
    CHECK(moved_at(flat, -HEAD - 2) > 0);
    CHECK(moved_at(flat, HEAD + 2) == 0);
    flat.shift_front = -4;
    CHECK(moved_at(flat, -HEAD - 2) == 0);
    CHECK(moved_at(flat, HEAD + 2) > 0);
}

TEST_CASE("a shoulder piece stays where it is when the arm goes forward or up, and tilts when it goes to the side")
{
    /* how far the corners of what is on this arm are from where they are when he only stands, at most */
    const auto moves = [](const Figure &f, const Pose &p) {
        const Surface is = figure_surface(f, p, {}), was = figure_surface(f, {}, {});
        double most = 0;

        REQUIRE(is.corners.size() == was.corners.size());
        for (size_t i = 0; i < is.corners.size(); i++) {
            most = std::max(most, length(is.corners[i].at - was.corners[i].at));
        }
        return most;
    };

    for (const Side side : {Side::Right, Side::Left}) {
        Part pad = piece(side);

        pad.rings = {{-60, 1, 1, 2}, {0, 2, 1, 3}};
        pad.place = Place::Shoulders;
        Figure f = plain_figure({pad});

        f.worn = {{Place::Shoulders, "Pad", {}, {}}};
        Figure sleeve = f;

        sleeve.parts[0].place = Place::Top;
        sleeve.worn = {{Place::Top, "Sleeve", {}, {}}};
        double Pose::*const ahead = side == Side::Left ? &Pose::left_arm : &Pose::right_arm;
        double Pose::*const out = side == Side::Left ? &Pose::left_arm_out : &Pose::right_arm_out;
        double Pose::*const turn = side == Side::Left ? &Pose::left_arm_turn : &Pose::right_arm_turn;

        for (const double raised : {-40.0, 20.0, 35.0, 60.0, 90.0, 150.0}) {
            Pose p;

            p.*ahead = raised;
            p.*turn = 30;
            CHECK(moves(f, p) < 1e-9);
            CHECK_MESSAGE(moves(sleeve, p) > 1, "a sleeve goes with the arm");
        }
        Pose aside, farther;

        aside.*out = 30;
        CHECK_MESSAGE(moves(f, aside) == doctest::Approx(moves(sleeve, aside)),
                      "so far it goes with the arm to the side");
        farther.*out = 80;
        CHECK(moves(f, farther) > moves(f, aside));
        CHECK(moves(f, farther) < moves(sleeve, farther) - 1);
    }
}

TEST_CASE("the pictures have a shoulder piece beside his head, and the arm where it was")
{
    /* the farthest to the middle that what is on his right shoulder reaches, and his arm */
    const auto inmost = [](double head) {
        Part pad = ball(Bone::UpperArm, Side::Right, 0, PIECE), arm = ball(Bone::UpperArm, Side::Right, 100, 1, 1);

        pad.place = Place::Shoulders;
        Figure f = plain_figure({tube(Bone::Head, Side::Middle, -100, 100, head, Place::Body), pad, arm});

        f.worn = {{Place::Shoulders, "Pad", {}, {}}};
        f.body.shoulder = 6;
        const Surface s = figure_surface(f, {}, {});
        double pads = -1000, arms = -1000;

        for (const Surface::Triangle &t : s.triangles) {
            const Surface::Piece &p = s.pieces[(size_t)t.piece];

            for (const int c : t.corners) {
                if (p.bone == Bone::UpperArm) {
                    double &most = p.worn_at == Place::Shoulders ? pads : arms;

                    most = std::max(most, s.corners[(size_t)c].at.y);
                }
            }
        }
        return std::pair{pads, arms};
    };
    const auto [free, arm] = inmost(1);
    const auto [beside, same_arm] = inmost(HEAD);

    CHECK(free > -HEAD);
    CHECK(beside < -HEAD + SEEN + 1e-9);
    CHECK(same_arm == arm);
}
