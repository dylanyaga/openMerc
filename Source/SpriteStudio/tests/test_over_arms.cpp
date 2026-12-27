/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A cloak goes back over an arm behind it and falls from there; an arm that only hangs beside it does not move it. */
#include "figures_test.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "figure/over_arms.h"
#include "figure/skeleton.h"
#include "figure/surface.h"

namespace {

constexpr double SIDE = 8, FRONT = 3, BACK = 4; /* the cloth goes so far to the sides, and is so far behind him */
constexpr double APART = 2;                     /* pixels from one cross-section to the next */
constexpr int RINGS = 21;                       /* from 0 up to 40 */
constexpr double TOP = APART * (RINGS - 1);

/* `out` to the side, `back` behind the middle of him, `up` from the hem */
Vec3 at(double out, double back, double up)
{
    return {-back, out, up};
}

/* straight cloth: each cross-section goes along its front from one side to the other, and along its back again */
struct Sheet {
    std::vector<std::vector<Vec3>> corners;

    Sheet()
    {
        for (int i = 0; i < RINGS; i++) {
            std::vector<Vec3> ring;

            for (double out = -SIDE; out <= SIDE; out++) {
                ring.push_back(at(out, FRONT, i * APART));
            }
            for (double out = SIDE; out >= -SIDE; out--) {
                ring.push_back(at(out, BACK, i * APART));
            }
            corners.push_back(ring);
        }
    }
    std::vector<ClothRing> rings()
    {
        std::vector<ClothRing> all;

        for (std::vector<Vec3> &ring : corners) {
            all.push_back({ring.data(), ring.size(), {}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}});
        }
        return all;
    }
};

double back_of(const Vec3 &v)
{
    return -v.x;
}

/* a cross-section's corner on its front or its back, so far to the side */
size_t front_corner(double out)
{
    return (size_t)(out + SIDE);
}

size_t back_corner(double out)
{
    return (size_t)(2 * SIDE + 1 + SIDE - out);
}

/* the cloth over these arms */
Sheet over(const std::vector<Lines> &arms)
{
    Sheet s;

    lie_over(s.rings(), arms);
    return s;
}

/* how far the farthest corner of a cross-section is moved; all of it with -1 */
double moved(const Sheet &s, int ring = -1)
{
    const Sheet was;
    double most = 0;

    for (size_t i = 0; i < RINGS; i++) {
        for (size_t k = 0; k < s.corners[i].size() && (ring < 0 || (int)i == ring); k++) {
            most = std::max(most, length(s.corners[i][k] - was.corners[i][k]));
        }
    }
    return most;
}

/* an arm straight across the back, `out` to the side, so far behind him at its lower and its upper end */
Lines arm_at(double out, double low_back, double high_back, double low = 14, double high = 30)
{
    return {{at(out, high_back, high), at(out, low_back, low)}};
}

constexpr int LOW = 7, HIGH = 15; /* the cross-sections at that arm's ends */

} // namespace

TEST_CASE("an arm before the cloth, beside it or at its edge does not move it")
{
    CHECK(moved(over({})) == 0);
    CHECK(moved(over({arm_at(0, 2, 2)})) == 0);
    CHECK_MESSAGE(moved(over({arm_at(SIDE + 3, 9, 9)})) == 0, "beside it, however far behind him");
    CHECK_MESSAGE(moved(over({arm_at(SIDE - 0.4, 6, 6)})) == 0, "it hangs against the edge");
    CHECK_MESSAGE(moved(over({arm_at(-SIDE + 0.4, 6, 6)})) == 0, "on the other side too");
    CHECK_MESSAGE(moved(over({arm_at(0, 9, 9, TOP + 5, TOP + 20)})) == 0, "it is above the cloth");
    CHECK_MESSAGE(moved(over({arm_at(0, 9, 9, -20, -5)})) == 0, "it is below the hem");
    CHECK(moved(over({arm_at(0, 6, 6)})) > 1);
}

TEST_CASE("the cloth goes behind an arm that is behind it, all along the arm")
{
    for (const double out : {-5.0, 0.0, 5.0}) {
        for (const double low_back : {5.5, 8.0, 11.0}) {
            CAPTURE(out);
            CAPTURE(low_back);
            const Sheet s = over({arm_at(out, low_back, 2)});

            for (int i = LOW; i <= HIGH; i++) {
                const double arm = std::lerp(low_back, 2, (double)(i - LOW) / (HIGH - LOW));
                const std::vector<Vec3> &ring = s.corners[(size_t)i];

                CAPTURE(i);
                CHECK(back_of(ring[back_corner(out)]) > arm + 0.3);
                CHECK(back_of(ring[back_corner(out)]) >= BACK - 1e-9);
                if (arm > BACK + 1) {
                    CHECK_MESSAGE(back_of(ring[front_corner(out)]) > arm - 0.1, "its front too, or it would be seen");
                    CHECK_MESSAGE(back_of(ring[back_corner(out)]) > back_of(ring[front_corner(out)]) + 0.5,
                                  "it is still a cloth with two sides");
                }
            }
        }
    }
}

TEST_CASE("cloth moves straight back: neither to the side nor up")
{
    const Sheet was, is = over({arm_at(3, 9, 5)});

    for (size_t i = 0; i < RINGS; i++) {
        for (size_t k = 0; k < is.corners[i].size(); k++) {
            const Vec3 by = is.corners[i][k] - was.corners[i][k];

            CHECK(back_of(by) >= 0);
            CHECK(std::hypot(by.y, by.z) == doctest::Approx(0));
        }
    }
}

TEST_CASE("below an arm the cloth falls straight, above it it comes from the shoulders without a fold")
{
    const Sheet s = over({arm_at(2, 10, 10)});
    const auto back = [&s](int ring, double out) {
        return back_of(s.corners[(size_t)ring][back_corner(out)]);
    };

    for (int i = 0; i < LOW; i++) {
        CHECK(back(i, 2) == doctest::Approx(back(LOW, 2)));
    }
    CHECK_MESSAGE(moved(s, RINGS - 1) == 0, "it stays on his shoulders");
    for (int i = 0; i + 1 < RINGS; i++) {
        CHECK(back(i, 2) - back(i + 1, 2) <= APART + 1e-9);
        CHECK(back(i + 1, 2) - back(i, 2) <= 1e-9);
    }
    for (double out = -SIDE; out < SIDE; out++) {
        CHECK_MESSAGE(std::abs(back(LOW, out + 1) - back(LOW, out)) <= 1 + 1e-9, "to the sides it slopes too");
    }
    CHECK(back(LOW, -SIDE) == doctest::Approx(BACK));

    /* an arm that is far behind close under the shoulders: no more than a pixel for a pixel down */
    const Sheet high = over({arm_at(0, 14, 14, 30, 38)});

    for (int i = 0; i < RINGS; i++) {
        CHECK(moved(high, i) <= (RINGS - 1 - i) * APART + (BACK - FRONT) + 1e-9);
    }
}

TEST_CASE("an arm that is behind the cloth at one end only takes it along from there")
{
    const Sheet s = over({arm_at(0, 8, 0)});

    CHECK(moved(s, LOW) > 4);
    CHECK(moved(s, HIGH) < 1);
    CHECK(moved(s, 0) >= moved(s, LOW) - 1e-9);
}

TEST_CASE("cloth gives way little by little when an arm goes back")
{
    constexpr double STEP = 0.1;
    Sheet was;

    for (double back = 3.5; back < 7; back += STEP) {
        const Sheet is = over({arm_at(1, back, back)});
        double jump = 0;

        for (size_t i = 0; i < RINGS; i++) {
            for (size_t k = 0; k < is.corners[i].size(); k++) {
                jump = std::max(jump, length(is.corners[i][k] - was.corners[i][k]));
            }
        }
        CAPTURE(back);
        CHECK(jump < 5 * STEP);
        was = is;
    }
}

TEST_CASE("each arm moves the cloth for itself: one that hangs at the edge does not, because the other is behind")
{
    const Lines behind = arm_at(5, 7, 7), hangs = arm_at(-SIDE + 0.4, 6, 6);
    const Sheet one = over({behind}), both = over({behind, hangs}), turned = over({hangs, behind});

    for (size_t i = 0; i < RINGS; i++) {
        for (size_t k = 0; k < one.corners[i].size(); k++) {
            CHECK(length(both.corners[i][k] - one.corners[i][k]) == 0);
            CHECK(length(turned.corners[i][k] - one.corners[i][k]) == 0);
        }
    }
    const Sheet two = over({behind, arm_at(-5, 7, 7)});

    CHECK(back_of(two.corners[LOW][back_corner(-5)]) == doctest::Approx(back_of(two.corners[LOW][back_corner(5)])));
    CHECK(back_of(two.corners[LOW][back_corner(-5)]) > 7);
}

TEST_CASE("the part of an arm that is beside the cloth does not count, the rest of it does")
{
    const Lines behind = arm_at(5, 7, 7), beside = arm_at(SIDE + 2, 12, 12);
    Lines across = behind;

    across.insert(across.end(), beside.begin(), beside.end());
    const Sheet one = over({behind}), both = over({across});

    for (size_t i = 0; i < RINGS; i++) {
        for (size_t k = 0; k < one.corners[i].size(); k++) {
            CHECK(length(both.corners[i][k] - one.corners[i][k]) == 0);
        }
    }
}

TEST_CASE("an arm that lies nearly level behind the cloth is covered from one end to the other")
{
    constexpr double UP = LOW * APART;
    const Sheet s = over({{{at(-4, 9, UP - 0.5), at(4, 9, UP + 0.5)}}});

    for (const double out : {-4.0, 0.0, 4.0}) {
        CHECK(back_of(s.corners[LOW][back_corner(out)]) > 9);
    }
}

TEST_CASE("cloth that hangs at a slant is as far back at each place as it is there")
{
    /* its back goes in one line from 1 pixel behind him at one side to 9 at the other */
    const auto moves = [](double out, double back) {
        const std::vector<Vec3> was = {at(-SIDE, 0, 0), at(SIDE, 0, 0), at(SIDE, 9, 0), at(-SIDE, 1, 0)};
        std::vector<std::vector<Vec3>> cloth(RINGS, was);
        std::vector<ClothRing> rings;
        bool moved = false;

        for (size_t i = 0; i < RINGS; i++) {
            for (Vec3 &v : cloth[i]) {
                v.z = (double)i * APART;
            }
            rings.push_back({cloth[i].data(), was.size(), {}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}});
        }
        lie_over(rings, {arm_at(out, back, back)});
        for (const std::vector<Vec3> &ring : cloth) {
            for (size_t k = 0; k < was.size(); k++) {
                moved = moved || back_of(ring[k]) != back_of(was[k]);
            }
        }
        return moved;
    };

    /* it has corners at its sides only, 4 pixels from the arm: they move when the arm is more than that behind it */
    CHECK(moves(4, 12));
    CHECK_FALSE(moves(4, 6));
    CHECK(moves(-4, 8));
    CHECK_FALSE(moves(-4, 2));
}

TEST_CASE("a cloth of one cross-section or of none is no mistake")
{
    Sheet s;
    std::vector<ClothRing> one = {s.rings()[LOW]};

    lie_over({}, {arm_at(0, 9, 9)});
    lie_over(one, {arm_at(0, 9, 9)});
    CHECK_MESSAGE(moved(s) == 0, "it is his shoulders");
}

namespace {

/* on a bone of either side */
Part tube(const std::string &name, Bone bone, double radius, Side side = Side::Both)
{
    Part p;

    p.name = name;
    p.bone = bone;
    p.side = side;
    p.rings = {{0, radius, radius, radius}, {100, radius, radius, radius}};
    return p;
}

constexpr double WIDE = 9; /* pixels the cloak goes to either side: he has his arms before it */

/* somebody with these parts under a cloak of two halves */
Figure cloaked(const std::vector<Part> &under = {}, double wide = WIDE)
{
    Part upper = tube("Cape", Bone::Torso, 0, Side::Middle);

    upper.place = Place::Back;
    upper.material = 1;
    upper.rings = {{0, wide, 0, 3}, {100, wide, 0, 3}};
    Part lower = upper;

    lower.name = "Cape below";
    lower.bone = Bone::Hips;
    lower.hang = Hang::Open;
    lower.rings = {{-110, wide, 0, 3}, {0, wide, 0, 3}};

    std::vector<Part> parts = {upper, lower};

    parts.insert(parts.end(), under.begin(), under.end());
    Figure f = plain_figure(parts);

    f.worn = {{Place::Back, "Cloak", {}, {}}, {Place::Arms, "Sleeves", {}, {}}, {Place::Shoulders, "Pads", {}, {}}};
    return f;
}

/* the corners of all triangles of the parts with this name, as they are in the surface */
std::vector<size_t> corners_of(const Surface &s, const std::string &name)
{
    std::vector<size_t> all;

    for (const Surface::Triangle &t : s.triangles) {
        if (s.pieces[(size_t)t.piece].name == name) {
            all.insert(all.end(), t.corners.begin(), t.corners.end());
        }
    }
    return all;
}

/* how far these parts under it move a half of the cloak, at most */
double cloak_moved(const std::vector<Part> &under, const Pose &p, const std::string &half = "Cape below",
                   double wide = WIDE)
{
    const Surface is = figure_surface(cloaked(under, wide), p), was = figure_surface(cloaked({}, wide), p);
    const size_t others = is.corners.size() - was.corners.size(); /* cloth comes last */
    double most = -1;

    for (const size_t c : corners_of(is, half)) {
        REQUIRE(c >= others);
        most = std::max(most, length(is.corners[c].at - was.corners[c - others].at));
    }
    return most;
}

/* how far back the cloak is seen from straight behind him at this place; -1000 where there is none */
double cloak_behind(const Surface &s, const Vec3 &place)
{
    double back = -1000;

    for (const Surface::Triangle &t : s.triangles) {
        const Vec3 &a = s.corners[(size_t)t.corners[0]].at, &b = s.corners[(size_t)t.corners[1]].at,
                   &c = s.corners[(size_t)t.corners[2]].at;
        const double area = (b.y - a.y) * (c.z - a.z) - (c.y - a.y) * (b.z - a.z);

        if (t.material != 1 || std::abs(area) < 1e-9) {
            continue;
        }
        const double v = ((place.y - a.y) * (c.z - a.z) - (c.y - a.y) * (place.z - a.z)) / area;
        const double w = ((b.y - a.y) * (place.z - a.z) - (place.y - a.y) * (b.z - a.z)) / area;

        if (v >= 0 && w >= 0 && v + w <= 1) {
            back = std::max(back, back_of(a + (b - a) * v + (c - a) * w));
        }
    }
    return back;
}

const std::vector<Part> ARM = {tube("Upper arm", Bone::UpperArm, 1), tube("Forearm", Bone::Forearm, 1),
                               tube("Hand", Bone::Hand, 1)};

Pose swung(double Pose::*arm, double back)
{
    Pose p;

    p.*arm = -back;
    return p;
}

} // namespace

TEST_CASE("an arm that swings back is not seen through his cloak, whichever it is and however he bends")
{
    for (double Pose::*arm : {&Pose::right_arm, &Pose::left_arm}) {
        for (const double swing : {15.0, 30.0, 45.0}) {
            for (const double lean : {0.0, 25.0}) {
                Pose p = swung(arm, swing);

                p.lean = lean;
                CAPTURE(swing);
                CAPTURE(lean);
                CHECK(cloak_moved(ARM, p) > 1);

                const Surface s = figure_surface(cloaked(ARM), p);
                int looked_at = 0;

                for (const Part &part : ARM) {
                    for (const size_t c : corners_of(s, part.name)) {
                        const Vec3 &corner = s.corners[c].at;
                        const double cloak = cloak_behind(s, corner);

                        if (cloak > -1000 && std::abs(corner.y) < WIDE - 1.5) {
                            looked_at++;
                            CHECK(back_of(corner) < cloak);
                        }
                    }
                }
                CHECK(looked_at > 100);
            }
        }
    }
}

TEST_CASE("arms that hang leave his cloak alone, also when he bends or it trails")
{
    for (const double lean : {0.0, 30.0}) {
        Pose p;

        p.lean = lean;
        p.right_arm = p.left_arm = lean;
        p.cape = 20;
        CAPTURE(lean);
        CHECK(cloak_moved(ARM, p) == 0);
        CHECK(cloak_moved(ARM, p, "Cape") == 0);
    }
}

TEST_CASE("one arm behind his cloak does not make it give way to the other, which only swings along its edge")
{
    const Skeleton stands = place_bones(cloaked().body, {});
    const double edge = std::abs(stands.bone(Bone::UpperArm, Side::Right).from.y) - 1; /* an arm's thickness */

    for (const Side in : {Side::Right, Side::Left}) {
        const bool right = in == Side::Right;
        Pose p;

        p.right_arm = p.left_arm = -25;
        p.*(right ? &Pose::right_arm_out : &Pose::left_arm_out) = -15; /* this one goes behind his back */

        const auto arm_on = [](Side side) {
            std::vector<Part> arm = ARM;

            for (Part &part : arm) {
                part.side = side;
            }
            return arm;
        };
        std::vector<Part> both = arm_on(in);
        const std::vector<Part> one = both, other = arm_on(right ? Side::Left : Side::Right);

        both.insert(both.end(), other.begin(), other.end());
        CHECK(cloak_moved(one, p, "Cape below", edge) > 1);
        CHECK(cloak_moved(other, p, "Cape below", edge) == 0);

        const Surface with_one = figure_surface(cloaked(one, edge), p),
                      with_both = figure_surface(cloaked(both, edge), p);
        const size_t more = with_both.corners.size() - with_one.corners.size();
        double most = 0;

        for (const size_t c : corners_of(with_both, "Cape below")) {
            most = std::max(most, length(with_both.corners[c].at - with_one.corners[c - more].at));
        }
        CHECK(most == 0);
    }
}

TEST_CASE("both halves of a cloak go over an arm")
{
    /* an upper arm straight back is behind the half on his back, and the other falls from there */
    const Pose p = swung(&Pose::left_arm, 80);

    CHECK(cloak_moved({ARM[0]}, p, "Cape") > 1);
    CHECK(cloak_moved({ARM[0]}, p) > 1);
}

TEST_CASE("each part of an arm moves the cloak, with what is worn on it, but nothing else of him does")
{
    const Pose p = swung(&Pose::right_arm, 30);

    for (const Part &part : ARM) {
        CHECK(cloak_moved({part}, p) > 1);
    }
    Part sleeve = tube("Sleeve", Bone::UpperArm, 3), pad = sleeve;

    sleeve.place = Place::Arms;
    pad.place = Place::Shoulders;
    CHECK(cloak_moved({ARM[0], sleeve}, p) > cloak_moved({ARM[0]}, p) + 1);
    CHECK_MESSAGE(cloak_moved({pad}, p) == 0, "it stays on the shoulder");
    CHECK(cloak_moved({tube("Seat", Bone::Hips, 6, Side::Middle)}, p) == 0);
    CHECK(cloak_moved({tube("Head", Bone::Head, 6, Side::Middle)}, p, "Cape") == 0);
}

TEST_CASE("the holes in a torn cloak are where they are in its upper half alone, and its seam has none")
{
    constexpr double TORN = 30; /* percent: so far up the lower end of the half alone hangs in tongues */
    const Mesh mesh{72};        /* as finely as cloth is made */
    Figure sound = cloaked(), torn = sound;

    sound.worn[0].torn = 0.1; /* as finely made as a torn one, but too little for a hole */
    torn.worn[0].torn = TORN;
    Figure alone = torn;

    alone.parts.pop_back();
    alone.parts[0].hinged = true; /* as finely made as with the other half */

    /* the corners of the triangles above the tongues, seen from outside and from inside */
    const auto above = [&mesh](const Figure &f) {
        const Surface s = figure_surface(f, {}, mesh);
        const PlacedBone torso = place_bones(f.body, {}).bone(Bone::Torso, Side::Right);
        std::vector<Vec3> all;

        for (const size_t c : corners_of(s, "Cape")) {
            all.push_back(s.corners[c].at);
        }
        for (size_t i = all.size(); i > 0; i -= 3) {
            const auto first = all.begin() + (ptrdiff_t)i - 3;

            if (std::any_of(first, first + 3, [&torso](const Vec3 &v) {
                    return dot(v - torso.from, torso.along) < (TORN + 5) / 100 * torso.length;
                })) {
                all.erase(first, first + 3);
            }
        }
        return all;
    };
    const std::vector<Vec3> half = above(alone), whole = above(torn);

    CHECK_MESSAGE(whole.size() < above(sound).size(), "it has holes");
    REQUIRE(half.size() == whole.size());
    for (size_t i = 0; i < half.size(); i++) {
        CHECK(length(half[i] - whole[i]) < 1e-9);
    }

    const Surface s = figure_surface(torn, {}, mesh);
    std::vector<bool> below; /* the seam and the lower half: are they torn? */

    for (const Surface::Piece &p : s.pieces) {
        if (p.name == "Cape below") {
            below.push_back(p.torn);
        }
    }
    CHECK(below == std::vector<bool>{false, true});
}
