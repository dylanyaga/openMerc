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
/* Pictures on what someone wears: where they lie, from where they are seen, how they are put on and kept. */
#include "figures_test.h"

#include <algorithm>

#include "draw/picture.h"
#include "figure/figure_text.h"
#include "figure/surface.h"
#include "figure/worn.h"

namespace {

using Names = std::vector<std::string>;

constexpr double TO_THE_EYE = -90, AWAY = 90, TO_THE_RIGHT = 0, TO_THE_LEFT = 180;

Part named(const std::string &name, Part p, Place place = Place::Body)
{
    p.name = name;
    p.place = place;
    return p;
}

/* red all over: a trunk and two arms */
Figure somebody()
{
    Figure f = plain_figure({named("Trunk", ball(Bone::Torso, Side::Middle, 60, 9)),
                             named("Arm", ball(Bone::UpperArm, Side::Both, 50, 4))});

    f.body.shoulder = 13;
    return f;
}

/* an emblem of these rows, 1 is blue and 2 is yellow */
Figure emblem(const std::vector<std::string> &rows, Place place = Place::OnChest)
{
    Figure f;

    f.name = "Flag";
    f.materials = {{"blue", {0, 0, 200}, 100, 0, 0, 1}, {"yellow", {200, 200, 0}, 100, 0, 0, 1}};
    f.worn = {{place, "Flag"}};
    f.worn[0].drawing = {6, 0, 0, {0, 1}, rows};
    return f;
}

Figure with(Figure f, const Figure &look, Place place)
{
    put_on(f, look, place);
    return f;
}

/* the pixels that are more of this colour than of any other thing, and their middle */
struct Seen {
    int pixels = 0;
    double x = 0, y = 0;
};
Seen seen(const Figure &f, const Colour &colour, double yaw)
{
    const Picture p = draw_figure(f, {}, yaw);
    Seen out;

    for (int y = 0; y < PICTURE_SIZE; y++) {
        for (int x = 0; x < PICTURE_SIZE; x++) {
            const uint8_t *at = p.at(x, y);

            if (std::abs(at[0] - colour.r) < 60 && std::abs(at[1] - colour.g) < 60 && std::abs(at[2] - colour.b) < 60 &&
                p.solid(x, y)) {
                out.pixels++;
                out.x += x;
                out.y += y;
            }
        }
    }
    if (out.pixels) {
        out.x /= out.pixels;
        out.y /= out.pixels;
    }
    return out;
}
constexpr Colour GREEN = {0, 200, 0}, BLUE = {0, 0, 200}, YELLOW = {200, 200, 0};

/* "material name" of the parts an emblem at this place lies on */
Names under(const Figure &f, Place place)
{
    const Figure he = as_seen(f);
    Names out;

    for (const Part &p : he.parts) {
        for (const size_t e : p.emblems) {
            if (he.worn[e].place == place) {
                out.push_back(he.materials[p.material].name + " " + p.name);
            }
        }
    }
    return out;
}

/* wool over his trunk with a belt and a skirt */
Figure coat()
{
    Figure f;

    f.name = "Coat";
    f.materials = {{"wool", {90, 90, 90}}, {"leather", {90, 60, 30}}};
    f.parts = {named("Belt", ball(Bone::Torso, Side::Middle, 10, 9, 1), Place::Top),
               named("Skirt", ball(Bone::Hips, Side::Middle, 0, 9, 0), Place::Top)};
    f.worn = {{Place::Top, "Coat", {{"Trunk", 0}}, {}}};
    return f;
}

} // namespace

TEST_CASE("what he wears over his top keeps the top, and takes the emblem from the chest but not from a sleeve")
{
    Figure tabard;

    tabard.name = "Tabard";
    tabard.materials = {{"linen", {200, 200, 200}}, {"cord", {90, 60, 30}}};
    tabard.parts = {named("Tabard", ball(Bone::Torso, Side::Middle, 60, 11, 0), Place::Over),
                    named("Cord", ball(Bone::Torso, Side::Middle, 10, 11, 1), Place::Over)};
    tabard.worn = {{Place::Over, "Tabard"}};

    Figure f = with(with(somebody(), coat(), Place::Top), tabard, Place::Over);

    REQUIRE(worn_at(f, Place::Top));
    REQUIRE(worn_at(f, Place::Over));
    f = with(with(f, emblem({"1"}), Place::OnChest), emblem({"1"}, Place::OnRightSleeve), Place::OnRightSleeve);
    CHECK(under(f, Place::OnChest) == Names{"linen Tabard"});
    CHECK(under(f, Place::OnRightSleeve) == Names{"red Arm"});
}

TEST_CASE("an emblem is seen from its own side only, and the right way round")
{
    const struct {
        Place place;
        double yaw;
    } sides[] = {{Place::OnChest, TO_THE_EYE},
                 {Place::OnBack, AWAY},
                 {Place::OnRightSleeve, TO_THE_RIGHT},
                 {Place::OnLeftSleeve, TO_THE_LEFT}};

    for (const auto &s : sides) {
        const Figure f = with(somebody(), emblem({"12", "12"}), s.place);
        const Seen left = seen(f, BLUE, s.yaw), right = seen(f, YELLOW, s.yaw);

        CAPTURE(PLACE_NAMES[(int)s.place]);
        CHECK(left.pixels > 3);
        CHECK(right.pixels > 3);
        CHECK(left.x + 1 < right.x);
        CHECK(std::abs(left.y - right.y) < 1);
        CHECK(seen(f, BLUE, s.yaw + 180).pixels + seen(f, YELLOW, s.yaw + 180).pixels == 0);
    }
    /* the same over the two halves of a chest, which are one part and its mirror image */
    Figure halves = somebody();

    halves.parts[0] = named("Chest", ball(Bone::Torso, Side::Both, 60, 5));
    halves.parts[0].shift_out = 4;
    put_on(halves, emblem({"12", "12"}), Place::OnChest);
    CHECK(seen(halves, BLUE, TO_THE_EYE).x + 1 < seen(halves, YELLOW, TO_THE_EYE).x);

    /* its first row is the upper one, on the trunk and on an arm, which goes down */
    CHECK(seen(with(somebody(), emblem({"1", "2"}), Place::OnChest), BLUE, TO_THE_EYE).y + 1 <
          seen(with(somebody(), emblem({"1", "2"}), Place::OnChest), YELLOW, TO_THE_EYE).y);
    CHECK(seen(with(somebody(), emblem({"1", "2"}), Place::OnRightSleeve), BLUE, TO_THE_RIGHT).y + 1 <
          seen(with(somebody(), emblem({"1", "2"}), Place::OnRightSleeve), YELLOW, TO_THE_RIGHT).y);
}

TEST_CASE("where the picture of an emblem is empty, the cloth is seen")
{
    Figure he = somebody();

    he.parts[0].material = 1; /* green */
    const Figure whole = with(he, emblem({"111", "111", "111"}), Place::OnChest);
    const Figure ring = with(he, emblem({"111", "1.1", "111"}), Place::OnChest);
    const Seen all = seen(whole, BLUE, TO_THE_EYE), rest = seen(ring, BLUE, TO_THE_EYE);

    CHECK(all.pixels > 25);
    CHECK(rest.pixels < all.pixels);
    CHECK(rest.pixels > all.pixels / 2);
    CHECK(seen(ring, GREEN, TO_THE_EYE).pixels > seen(whole, GREEN, TO_THE_EYE).pixels);
}

TEST_CASE("an emblem on a sleeve is on the outer half of it")
{
    Figure f = somebody();

    f.parts = {f.parts[1]};
    f.parts[0].side = Side::Right;
    put_on(f, emblem({"1"}), Place::OnRightSleeve);
    CHECK(seen(f, BLUE, TO_THE_RIGHT).pixels > 5);
    CHECK_MESSAGE(seen(f, BLUE, TO_THE_LEFT).pixels == 0, "nothing hides the inner half");
}

TEST_CASE("an emblem is as large as it says and is moved up and aside for who looks at it")
{
    Figure f = with(somebody(), emblem({"1"}), Place::OnChest);
    Drawing &d = f.worn[0].drawing;
    const Seen usual = seen(f, BLUE, TO_THE_EYE);

    CHECK(usual.pixels == doctest::Approx(36).epsilon(0.2));
    d.up = 3;
    CHECK(seen(f, BLUE, TO_THE_EYE).y == doctest::Approx(usual.y - 3).epsilon(0.03));
    d.up = 0;
    d.aside = 3;
    CHECK(seen(f, BLUE, TO_THE_EYE).x == doctest::Approx(usual.x + 3).epsilon(0.02));
    d.aside = 0;
    d.wide = 3;
    CHECK(seen(f, BLUE, TO_THE_EYE).pixels == doctest::Approx(9).epsilon(0.4));

    /* a child's is smaller, and lies as far from his middle as he is large */
    d = {6, 4, 2, d.materials, d.rows};
    f.shape[(size_t)Shape::Size] = 50;
    const Drawing small = as_seen(f).worn[0].drawing;

    CHECK(small.wide == 3);
    CHECK(small.up == 2);
    CHECK(small.aside == 1);

    /* the same way for who looks at his back or his left arm */
    for (const auto &[place, yaw] : {std::pair{Place::OnBack, AWAY}, std::pair{Place::OnLeftSleeve, TO_THE_LEFT}}) {
        Figure other = with(somebody(), emblem({"1"}), place);
        const double x = seen(other, BLUE, yaw).x;

        other.worn[0].drawing.aside = 1.5;
        CHECK(seen(other, BLUE, yaw).x > x + 1);
    }
}

TEST_CASE("an emblem lies on the outermost cloth, or on the skin")
{
    Figure f = with(somebody(), emblem({"1"}), Place::OnChest);

    put_on(f, emblem({"1"}), Place::OnBack);
    put_on(f, emblem({"1"}), Place::OnRightSleeve);
    CHECK(under(f, Place::OnChest) == Names{"red Trunk"});
    CHECK(under(f, Place::OnBack) == Names{"red Trunk"});
    CHECK(under(f, Place::OnRightSleeve) == Names{"red Arm"});

    put_on(f, coat(), Place::Top);
    CHECK_MESSAGE(under(f, Place::OnChest) == Names({"wool Trunk", "wool Skirt"}), "not on the belt");
    CHECK_MESSAGE(under(f, Place::OnRightSleeve) == Names({"red Arm"}), "it has no sleeves");
    f.worn[0].torn = 40;
    CHECK_MESSAGE(under(f, Place::OnChest) == Names({"wool Trunk", "wool Skirt"}), "not on the skin in the holes");

    Figure cloak = coat();

    for (Part &p : cloak.parts) {
        p.place = Place::Back;
        p.name = "Cloak";
    }
    cloak.worn = {{Place::Back, "Cloak", {}, {}}};
    put_on(f, cloak, Place::Back);
    CHECK(under(f, Place::OnBack) == Names{"leather Cloak", "wool Cloak"});
    CHECK(under(f, Place::OnChest) == Names{"wool Trunk", "wool Skirt"});

    /* bones for the flesh of his trunk */
    Figure bones = somebody();

    bones.materials[1].name = "bone";
    bones.parts = {named("Rib", ball(Bone::Torso, Side::Middle, 60, 5, 1), Place::Trunk)};
    bones.worn = {{Place::Trunk, "Ribs", {}, {"Trunk"}}};
    Figure bare = with(somebody(), emblem({"1"}), Place::OnChest);

    put_on(bare, bones, Place::Trunk);
    CHECK(under(bare, Place::OnChest) == Names{"bone Rib"});
}

TEST_CASE("an emblem stays on its spot of the cloth, whatever pushes it, and is not seen from inside")
{
    Figure f = somebody();
    Part robe = named("Robe", ball(Bone::Hips, Side::Middle, 0, 1), Place::Back);
    Pose step;

    robe.hang = Hang::Closed;
    robe.rings = {{-130, 6, 6, 6}, {100, 6, 6, 6}};
    f.parts.push_back(robe);
    f.parts.push_back(named("Leg", ball(Bone::Thigh, Side::Both, 60, 4)));
    f.worn = {{Place::Back, "Robe", {}, {}, 50}};
    put_on(f, emblem({"1"}), Place::OnBack);
    step.right_leg = 50;
    step.left_leg = -50;

    const Surface still = figure_surface(f, {}), walking = figure_surface(f, step);
    double moved = 0;

    REQUIRE(still.corners.size() == walking.corners.size());
    for (size_t i = 0; i < still.corners.size(); i++) {
        moved = std::max(moved, std::abs(still.corners[i].at.x - walking.corners[i].at.x));
        REQUIRE(still.corners[i].aside == walking.corners[i].aside);
        REQUIRE(still.corners[i].down == walking.corners[i].down);
    }
    CHECK(moved > 2);

    int on = 0;

    for (const Surface::Triangle &t : still.triangles) {
        const auto corner = [&](size_t k) -> const Surface::Corner & {
            return still.corners[(size_t)t.corners[k]];
        };
        const Vec3 faces = cross(corner(1).at - corner(0).at, corner(2).at - corner(0).at);

        if (t.emblem >= 0) {
            on++;
            REQUIRE(dot(faces, corner(0).normal + corner(1).normal + corner(2).normal) > 0);
        }
    }
    CHECK(on > 100);
}

TEST_CASE("an emblem fits every place for one; a new one lies as the old one did")
{
    const Figure flag = emblem({"1"});
    Figure other = emblem({"22"}), f = somebody();

    CHECK(fitting(flag, Place::OnBack) == &flag.worn[0]);
    CHECK(fitting(flag, Place::OnLeftSleeve) == &flag.worn[0]);
    CHECK_FALSE(fitting(flag, Place::Hat));
    CHECK_FALSE(fitting(coat(), Place::OnChest));

    put_on(f, flag, Place::OnBack);
    put_on(f, flag, Place::OnLeftSleeve);
    CHECK(worn_at(f, Place::OnBack)->drawing.wide == 6);
    CHECK_MESSAGE(worn_at(f, Place::OnLeftSleeve)->drawing.wide == doctest::Approx(3.6), "a sleeve is narrow");
    put_on(f, emblem({"1"}, Place::OnRightSleeve), Place::OnChest);
    CHECK_MESSAGE(worn_at(f, Place::OnChest)->drawing.wide == doctest::Approx(10), "and a chest is not");
    put_on(f, emblem({"1"}, Place::OnRightSleeve), Place::OnRightSleeve);
    CHECK(worn_at(f, Place::OnRightSleeve)->drawing.wide == 6);

    for (Worn &w : f.worn) {
        if (w.place == Place::OnBack) {
            w.drawing.lie_as({9, 1, 2, {}, {}});
        }
    }
    put_on(f, flag, Place::OnLeftSleeve);
    CHECK_MESSAGE(worn_at(f, Place::OnLeftSleeve)->drawing.wide == doctest::Approx(3.6), "and not narrower each time");
    other.worn[0].name = "Other";
    put_on(f, other, Place::OnBack);
    const Worn &now = *worn_at(f, Place::OnBack);

    CHECK(now.name == "Other");
    CHECK(now.drawing.rows == Names{"22"});
    CHECK(now.drawing.wide == 9);
    CHECK(now.drawing.up == 1);
    CHECK(now.drawing.aside == 2);
    CHECK(f.materials[now.drawing.materials[1]].name == "yellow");

    /* nothing there: it is gone, with its colours when the last one is */
    for (const Place p : {Place::OnBack, Place::OnLeftSleeve, Place::OnChest, Place::OnRightSleeve}) {
        put_on(f, {}, p);
        CHECK_FALSE(worn_at(f, p));
    }
    CHECK(f.materials.size() == 1);

    /* a preset has its emblems where they are and as they lie */
    Figure look = with({}, flag, Place::OnBack);

    look.worn[0].drawing.wide = 12;
    put_on(f, flag, Place::OnBack);
    put_on(f, flag, Place::OnChest);
    take_look(f, look, {});
    CHECK(worn_at(f, Place::OnBack)->drawing.wide == 12);
    CHECK_FALSE(worn_at(f, Place::OnChest));
}

TEST_CASE("the colours of an emblem are known by its name, once")
{
    Figure f = with(somebody(), emblem({"12"}), Place::OnRightSleeve);

    put_on(f, emblem({"12"}), Place::OnLeftSleeve);
    const std::vector<Names> on = seen_on(f);

    for (size_t i = 0; i < on.size(); i++) {
        CAPTURE(f.materials[i].name);
        CHECK(on[i] == (f.materials[i].name == "red" ? Names{"body"} : Names{"Flag"}));
    }
}

TEST_CASE("an emblem is the same after it was written and read, and a file without any does not speak of them")
{
    Figure f = with(somebody(), emblem({"1.2", "..1"}), Place::OnBack), back;
    std::string err;

    f.worn[0].drawing.lie_as({7.5, -1.2, 0.3, {}, {}});
    put_on(f, coat(), Place::Top);
    REQUIRE_MESSAGE(figure_from_toml(figure_toml(f), back, err), err);
    CHECK(back == f);
    CHECK(figure_toml(somebody()).find("emblem") == std::string::npos);
}

TEST_CASE("a mistake in an emblem is named")
{
    const auto told = [](const std::string &list) {
        Figure f;
        std::string err;

        look_from_toml("name = \"A\"\nmaterials = [[\"wool\", 1, 2, 3, 4, 5, 6, 7]]\n" + list + "\n", f, err);
        return err;
    };
    const auto row = [](const std::string &place, const std::string &picture, const std::string &wide = "80") {
        return "[\"" + place + "\", \"X\", " + wide + ", 0, 0, [\"wool\"], [" + picture + "]]";
    };

    CHECK(told("emblems = [" + row("on the chest", "\"1.\", \".1\"") + "]").empty());
    CHECK(told("emblems = [" + row("hat", "\"1\"") + "]") == "X: there can't be an emblem hat");
    CHECK(told("emblems = [" + row("on the chest", "\"1\"") + ", " + row("on the chest", "\"1\"") + "]") ==
          "X: there can't be an emblem on the chest");
    CHECK(told("worn = [[\"on the chest\", \"X\", [], [], []]]") == "X: the place on the chest is for an emblem");
    CHECK(told("emblems = [" + row("on the chest", "\"1\"", "5") + "]") ==
          "X: its width must be a number from 10 to 600");
    CHECK(told("emblems = [" + row("on the chest", "") + "]") == "X: its picture must be a list of 1 to 64");
    CHECK(told("emblems = [" + row("on the chest", "\"11\", \"1\"") + "]") ==
          "X: the rows of its picture must be as long as each other, and up to 64");
    CHECK(told("emblems = [" + row("on the chest", "\"" + std::string(65, '1') + "\"") + "]") ==
          "X: the rows of its picture must be as long as each other, and up to 64");
    for (const std::string wrong : {"2", "0", "a"}) {
        CHECK(told("emblems = [" + row("on the chest", "\"" + wrong + "\"") + "]") ==
              "X: its picture is made of dots and the numbers of its materials: " + wrong);
    }
}
