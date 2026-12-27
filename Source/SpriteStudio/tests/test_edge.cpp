/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The blade of an axe faces whoever is before him, wherever his arm is. */
#include "figures_test.h"

#include <cmath>
#include <vector>

#include "figure/edge.h"
#include "figure/figure_text.h"
#include "figure/skeleton.h"
#include "figure/surface.h"

namespace {

Part blade(Side side = Side::Right, bool edge = true)
{
    Part p;

    p.name = "Blade";
    p.bone = Bone::Weapon;
    p.side = side;
    p.edge = edge;
    p.rings = {{60, 0.5, 6, 0}, {100, 0.5, 6, 0}};
    return p;
}

/* a weapon in this hand that points this way, turned around itself by so many degrees */
Skeleton pointing(const Vec3 &way, double rolled = 0, Side side = Side::Right)
{
    Skeleton s = place_bones(Body{}, {});
    PlacedBone &w = s.bones[(int)Bone::Weapon][side == Side::Left ? 1 : 0];
    const double mirrored = dot(cross(w.along, w.front), w.out) < 0 ? -1 : 1;

    w.along = unit(way);
    const Vec3 any = unit(cross(w.along, std::abs(w.along.y) < 0.9 ? Vec3{0, 1, 0} : Vec3{0, 0, 1}));

    w.front = any * std::cos(radians(rolled)) + cross(w.along, any) * std::sin(radians(rolled));
    w.out = cross(w.along, w.front) * mirrored;
    return s;
}

/* where the edge is then */
Vec3 edge_of(const Vec3 &way, double rolled = 0)
{
    Skeleton s = pointing(way, rolled);

    turn_edges(s, plain_figure({blade()}));
    return s.bone(Bone::Weapon, Side::Right).front;
}

} // namespace

TEST_CASE("the edge of a weapon faces forwards when he holds it up or to the side, and down when it points at somebody")
{
    CHECK(edge_of({0, 0, 1}).x == doctest::Approx(1));
    CHECK(edge_of({0, 1, 0}).x > 0.85);
    CHECK(edge_of({0, -1, 0}).x > 0.85);
    CHECK(edge_of({0, 0, -1}).x == doctest::Approx(1));
    CHECK(edge_of({1, 0, 0}).z == doctest::Approx(-1));
    const Vec3 before_him = edge_of({1, 0, 1});

    CHECK(before_him.x == doctest::Approx(std::sqrt(0.5)));
    CHECK(before_him.z == doctest::Approx(-std::sqrt(0.5)));
    CHECK_MESSAGE(edge_of({-1, 0, 0.2}).z > 0.9, "behind his head, before a blow: up");
}

TEST_CASE("in a blow from behind his head down to the front the edge leads all the way and turns evenly")
{
    const auto at = [](double degrees) { /* 0: it points up; it falls forwards */
                                         return Vec3{std::sin(radians(degrees)), 0.1, std::cos(radians(degrees))};
    };

    for (double d = -90; d < 110; d += 5) {
        const Vec3 edge = edge_of(at(d)), next = edge_of(at(d + 5)), moves = unit(at(d + 1) - at(d - 1));

        CAPTURE(d);
        CHECK(dot(edge, moves) > 0.9);
        CHECK(dot(edge, next) > 0.98);
    }
}

TEST_CASE("the edge does not depend on how his forearm is turned, and the weapon goes on pointing where it did")
{
    const Vec3 way = unit({0.5, 0.3, 0.6}), usual = edge_of(way);

    for (double rolled = 0; rolled < 360; rolled += 30) {
        for (const Side side : {Side::Right, Side::Left}) {
            Skeleton s = pointing(way, rolled, side);
            const PlacedBone was = s.bone(Bone::Weapon, side);

            turn_edges(s, plain_figure({blade(side)}));
            const PlacedBone &w = s.bone(Bone::Weapon, side);

            CAPTURE(rolled);
            CHECK(length(w.front - usual) < 1e-9);
            CHECK(length(w.along - was.along) == 0);
            CHECK(length(w.from - was.from) == 0);
            CHECK(w.length == was.length);
            CHECK(std::abs(dot(w.front, w.along)) < 1e-9);
            CHECK(std::abs(dot(w.out, w.along)) < 1e-9);
            CHECK(std::abs(dot(w.out, w.front)) < 1e-9);
            CHECK(length(w.out) == doctest::Approx(1));
            CHECK(dot(cross(w.along, w.front), w.out) * dot(cross(was.along, was.front), was.out) > 0);
        }
    }
}

TEST_CASE("where the edge could face up or down as well, it stays as it is: in one piece")
{
    Skeleton s = pointing({std::sqrt(0.75), 0, -0.5}, 40);

    turn_edges(s, plain_figure({blade()}));
    const PlacedBone &w = s.bone(Bone::Weapon, Side::Right);

    CHECK(length(w.front) == doctest::Approx(1));
    CHECK(length(w.out) == doctest::Approx(1));
    CHECK(std::abs(dot(w.front, w.along)) < 1e-9);
    CHECK(std::abs(dot(w.front, w.out)) < 1e-9);
}

TEST_CASE("only the hand that holds an edge is turned: a sword or a staff stays as his forearm has it")
{
    const auto turned = [](const std::vector<Part> &parts, Side side) {
        Skeleton s = pointing({0.5, 0.3, 0.6}, 100, side);
        const Vec3 was = s.bone(Bone::Weapon, side).front;

        turn_edges(s, plain_figure(parts));
        return length(s.bone(Bone::Weapon, side).front - was) > 0;
    };

    CHECK(turned({blade()}, Side::Right));
    CHECK_FALSE(turned({blade()}, Side::Left));
    CHECK(turned({blade(Side::Left)}, Side::Left));
    CHECK_FALSE(turned({blade(Side::Left)}, Side::Right));
    CHECK(turned({blade(Side::Both)}, Side::Left));
    CHECK(turned({blade(Side::Both)}, Side::Right));
    CHECK_FALSE(turned({blade(Side::Right, false)}, Side::Right));
    CHECK_FALSE(turned({}, Side::Right));
}

TEST_CASE("he is drawn with the edge to the front, in the middle of a blow too")
{
    const Figure f = plain_figure({blade()});
    Pose blow;

    blow.right_arm = 120;
    blow.right_arm_turn = 90;
    blow.right_elbow = 60;
    const Surface s = figure_surface(f, blow);
    Skeleton bones = place_bones(f.body, blow);
    const PlacedBone &w = bones.bone(Bone::Weapon, Side::Right);
    Vec3 middle;

    for (const Surface::Corner &c : s.corners) {
        middle += c.at * (1 / (double)s.corners.size());
    }
    const Vec3 off = middle - w.point(80), edge = off - w.along * dot(off, w.along);

    turn_edges(bones, f);
    CHECK(length(edge) > 1);
    CHECK(dot(unit(edge), w.front) > 0.99);
}

TEST_CASE("the words for an edge and a pointed cloak are kept in the file, and only where they belong")
{
    const std::string start = "name = \"A\"\nposes = \"b\"\nmaterials = [[\"skin\", 1, 2, 3, 4, 5, 6, 7]]\nparts = [";
    const auto part = [&start](const std::string &bone, const std::string &side, const std::string &words) {
        return start + "[\"P\", \"" + bone + "\", \"" + side + "\", \"skin\", 0, [0, 0], [0, 0], " + words +
               "[0, 10, 10, 10], [100, 10, 10, 10]]]\n";
    };
    const auto read = [](const std::string &text, Figure &f) {
        std::string err;

        return figure_from_toml(text, f, err) ? "" : err;
    };
    Figure axe, cloak, back;

    REQUIRE(read(part("weapon", "right", "\"edge\", "), axe) == "");
    CHECK(axe.parts[0].edge);
    CHECK_FALSE(axe.parts[0].plate);
    REQUIRE(read(figure_toml(axe), back) == "");
    CHECK(back == axe);
    REQUIRE(read(part("hips", "middle", "\"open\", \"pointed\", "), cloak) == "");
    CHECK(cloak.parts[0].pointed);
    CHECK(cloak.parts[0].hang == Hang::Open);
    REQUIRE(read(figure_toml(cloak), back) == "");
    CHECK(back == cloak);
    REQUIRE(read(part("hips", "middle", "\"open\", "), cloak) == "");
    CHECK_FALSE(cloak.parts[0].pointed);

    CHECK(read(part("hand", "right", "\"edge\", "), back) == "P: only a weapon has an edge");
    CHECK(read(part("hips", "middle", "\"open\", \"round\", "), back) == "P: how its lower edge is is unknown: round");
    CHECK(read(part("hips", "middle", "\"closed\", \"pointed\", "), back) != "");
    CHECK(read(part("weapon", "right", "\"edge\", \"pointed\", "), back) != "");
}
