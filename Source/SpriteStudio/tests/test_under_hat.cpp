/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figures_test.h"

#include <cmath>

#include "draw/picture.h"
#include "figure/outline.h"
#include "figure/surface.h"
#include "figure/under_hat.h"
#include "figure/worn.h"

namespace {

constexpr double LONG = 5; /* pixels, the head's bone */

/* a part in the middle of the head with these rings, its ends flat */
Part on_head(const std::string &name, std::vector<Ring> rings, Place place, size_t material = 0)
{
    Part p;

    p.name = name;
    p.bone = Bone::Head;
    p.side = Side::Middle;
    p.place = place;
    p.material = material;
    p.rings = std::move(rings);
    return p;
}

/* as wide everywhere, from one place of the bone to another */
Part drum(const std::string &name, double from, double to, double wide, Place place, size_t material = 0)
{
    return on_head(name, {{from, wide, wide, wide}, {to, wide, wide, wide}}, place, material);
}

/* open in front up to the middle of the head, closed from there up */
Part hood()
{
    return on_head("Hood", {{0, 4, 0, 4}, {50, 4, 0, 4}, {60, 4, 4, 4}, {120, 4, 4, 4}}, Place::Hat, 1);
}

Ring ring_at(const Part &p, double at)
{
    REQUIRE(at >= p.rings.front().at);
    REQUIRE(at <= p.rings.back().at);
    return outline_at(p.rings, at);
}

/* how many of its pixels are red, whoever stands behind him and above */
int red_from_behind(const Figure &f)
{
    const Picture p = draw_figure(f, {}, 90);
    int red = 0;

    for (int y = 0; y < PICTURE_SIZE; y++) {
        for (int x = 0; x < PICTURE_SIZE; x++) {
            red += p.solid(x, y) && p.at(x, y)[0] > 40;
        }
    }
    return red;
}

} // namespace

TEST_CASE("a head that has room under its hat stays exactly as it is")
{
    const Part head = drum("Head", 0, 100, 3, Place::Head);
    const Part seen = under_hat(head, {hood()}, LONG);

    CHECK(seen == head);
}

TEST_CASE("a head that is too wide and too tall for its hat stays inside it")
{
    Part head = drum("Skull", 0, 110, 6, Place::Head);

    head.round_end = 4; /* far above the hat */
    const Part seen = under_hat(head, {hood()}, LONG);

    CHECK(seen.rings.back().at <= 120);
    CHECK(seen.round_end == 0);
    for (const Ring &r : seen.rings) {
        CAPTURE(r.at);
        CHECK(r.wide < 4);
        CHECK(r.back < 4);
    }
    CHECK(ring_at(seen, 100).fore < 4);
}

TEST_CASE("a face stays in the open up to where the hat closes in front of it")
{
    const Part seen = under_hat(drum("Skull", 0, 110, 3.8, Place::Head), {hood()}, LONG);

    CHECK(ring_at(seen, 20).fore == doctest::Approx(3.8));
    CHECK(ring_at(seen, 50).fore == doctest::Approx(3.8));
    CHECK(ring_at(seen, 90).fore == doctest::Approx(3.5));

    /* also one that reaches out farther than the hat at any height */
    const Part deep = under_hat(drum("Snout", 0, 110, 9, Place::Head), {hood()}, LONG);

    CHECK(ring_at(deep, 50).fore == doctest::Approx(9));
    CHECK(ring_at(deep, 90).fore == doctest::Approx(3.5));
}

TEST_CASE("below the hat a head is as wide as it was")
{
    const Part seen = under_hat(drum("Skull", 0, 110, 6, Place::Head), {drum("Cap", 60, 120, 4, Place::Hat)}, LONG);

    CHECK(ring_at(seen, 40).wide == doctest::Approx(6));
    CHECK(ring_at(seen, 40).back == doctest::Approx(6));
    CHECK(ring_at(seen, 80).wide == doctest::Approx(3.5));
}

TEST_CASE("the hat's round top is part of it")
{
    Part cap = drum("Cap", 40, 80, 4, Place::Hat);
    const Part skull = drum("Skull", 0, 100, 3, Place::Head);

    cap.round_end = 2; /* 40 percent: up to 120 */
    const Part round = under_hat(skull, {cap}, LONG);

    CHECK(round.rings.back().at == doctest::Approx(100));
    CHECK(ring_at(round, 100).wide == doctest::Approx(4 * std::sqrt(0.75) - 0.5));
    cap.rings[1] = {80, 2.5, 2.5, 2.5};
    CHECK(ring_at(under_hat(skull, {cap}, LONG), 100).wide == doctest::Approx(2.5 * std::sqrt(0.75) - 0.5));
    cap.rings[1] = {80, 4, 4, 4};
    cap.round_end = 0;
    const Part flat = under_hat(skull, {cap}, LONG);

    CHECK(flat.rings.back().at <= 80);
}

TEST_CASE("the head's own round top stays round where it has room")
{
    Part skull = drum("Skull", 0, 60, 5, Place::Head);

    skull.round_end = 2; /* up to 100 */
    const Part seen = under_hat(skull, {drum("Cap", 0, 120, 4, Place::Hat)}, LONG);

    CHECK(ring_at(seen, 40).wide == doctest::Approx(3.5));
    CHECK(ring_at(seen, 90).wide == doctest::Approx(5 * std::sqrt(1 - 0.75 * 0.75)).epsilon(0.02));
    CHECK(seen.rings.back().at == doctest::Approx(100));
}

TEST_CASE("a hat and a head may both be off the bone")
{
    Part cap = drum("Cap", 0, 120, 4, Place::Hat), skull = drum("Skull", 0, 100, 6, Place::Head);

    cap.shift_front = -0.5;
    skull.shift_front = 1;
    const Ring r = ring_at(under_hat(skull, {cap}, LONG), 50);

    CHECK(r.fore == doctest::Approx(2));
    CHECK(r.back == doctest::Approx(5));
}

TEST_CASE("a hat that has closed in front stays closed, also where it is shallow again")
{
    const Part peaked = on_head("Hood", {{0, 4, 0, 4}, {60, 4, 4, 4}, {120, 4, 2, 4}}, Place::Hat);
    const Part seen = under_hat(drum("Skull", 0, 100, 3.8, Place::Head), {peaked}, LONG);

    CHECK(ring_at(seen, 95).fore < 3);
}

TEST_CASE("where a part of the head stands counts, and what stands outside the hat stays as it is")
{
    Part eye = drum("Eye", 70, 80, 1, Place::Head);

    eye.side = Side::Both;
    eye.shift_out = 2;
    const Part inside = under_hat(eye, {hood()}, LONG);

    CHECK(inside == eye);
    eye.shift_out = 3;
    const Part narrow = under_hat(eye, {hood()}, LONG);

    CHECK(ring_at(narrow, 75).wide == doctest::Approx(0.5));
    eye.shift_out = 5;
    CHECK(under_hat(eye, {hood()}, LONG) == eye);
    eye.rings = {{20, 1, 1, 1}, {40, 1, 1, 1}}; /* also beside the open part of it */
    CHECK(under_hat(eye, {hood()}, LONG) == eye);

    Part snout = drum("Snout", 0, 110, 2, Place::Head);

    snout.shift_front = 6;
    CHECK(under_hat(snout, {hood()}, LONG) == snout);
}

TEST_CASE("a narrow thing on the hat does not make room for the head")
{
    const Part skull = drum("Skull", 0, 100, 5, Place::Head);
    const Part snout = on_head("Snout", {{60, 1, 9, 0}, {110, 1, 9, 0}}, Place::Hat);
    const Part seen = under_hat(skull, {hood(), snout}, LONG);

    CHECK(ring_at(seen, 90).fore == doctest::Approx(3.5));

    Part horn = drum("Horn", 0, 110, 2, Place::Hat);

    horn.side = Side::Both;
    horn.shift_out = 5;
    CHECK(ring_at(under_hat(skull, {hood(), horn}, LONG), 90).wide == doctest::Approx(3.5));
}

TEST_CASE("a skull does not come through what he wears on it; flesh is as it was made")
{
    Figure f = plain_figure({drum("Skull", 0, 130, 5, Place::Head), drum("Cap", 0, 110, 4, Place::Hat, 1)});

    f.body.head = LONG;
    f.worn = {{Place::Head, "Bare skull", {}, {}}, {Place::Hat, "Cap", {}, {}}};
    CHECK(red_from_behind(f) == 0);

    Figure flesh = f;

    flesh.worn.erase(flesh.worn.begin());
    flesh.parts[0].place = Place::Body;
    CHECK(as_seen(flesh).parts[0].rings == flesh.parts[0].rings);
    CHECK(red_from_behind(flesh) > 0);

    f.worn.pop_back(); /* no hat */
    f.parts.pop_back();
    CHECK(as_seen(f).parts[0].rings == f.parts[0].rings);
}
