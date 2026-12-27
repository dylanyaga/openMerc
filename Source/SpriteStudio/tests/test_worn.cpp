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

#include <algorithm>
#include <atomic>
#include <fstream>
#include <numbers>

#include "Common/char_motion.h"
#include "draw/character_set.h"
#include "edit/fittings.h"
#include "edit/wardrobe.h"
#include "figure/figure_text.h"
#include "figure/surface.h"
#include "figure/worn.h"

namespace {

Part named(const std::string &name, Part p, Place place = Place::Body)
{
    p.name = name;
    p.place = place;
    return p;
}

/* red all over, with a green hat */
Figure somebody()
{
    Figure f = plain_figure({named("Trunk", ball(Bone::Torso, Side::Middle, 50, 5)),
                             named("Thigh", ball(Bone::Thigh, Side::Both, 50, 2)),
                             named("Hat", ball(Bone::Head, Side::Middle, 100, 3, 1), Place::Hat)});

    f.worn = {{Place::Hat, "Green hat", {}, {"Hair"}}};
    return f;
}

/* one thing to put on, of these materials */
Figure thing(Place place, const std::string &name, std::vector<Part> parts, std::vector<Material> materials)
{
    Figure f;

    f.name = name;
    f.materials = std::move(materials);
    f.parts = std::move(parts);
    for (Part &p : f.parts) {
        p.place = place;
    }
    f.worn = {{place, name, {}, {}}};
    return f;
}

Material plain(const std::string &name, Colour colour)
{
    return {name, colour, 50, 50, 0, 1};
}

const Part &part(const Figure &f, const std::string &name)
{
    const auto found = std::ranges::find(f.parts, name, &Part::name);

    REQUIRE_MESSAGE(found != f.parts.end(), name);
    return *found;
}

std::string material_of(const Figure &f, const std::string &name)
{
    return f.materials[part(f, name).material].name;
}

std::vector<std::string> materials(const Figure &f)
{
    std::vector<std::string> out;

    for (const Material &m : f.materials) {
        out.push_back(m.name);
    }
    return out;
}

using Names = std::vector<std::string>;

/* skin all over, with arms */
Figure armed()
{
    Figure f = plain_figure({named("Arm", ball(Bone::UpperArm, Side::Both, 50, 3)),
                             named("Thigh", ball(Bone::Thigh, Side::Both, 50, 2))});

    f.materials[0].name = SKIN;
    return f;
}

/* bones instead of the arm, as the wardrobe has them: for the right one, but the parts on both sides */
Figure bare_arm()
{
    Figure f = thing(Place::RightArm, "Bare arm", {named("Arm bone", ball(Bone::UpperArm, Side::Both, 50, 1))},
                     {plain("bone", {200, 200, 180})});

    f.worn[0].hides = {"Arm"};
    return f;
}

Figure shirt_over(const std::string &part)
{
    Figure f = thing(Place::Top, "Shirt", {}, {plain("linen", {200, 200, 200})});

    f.worn[0].covers = {{part, 0}};
    return f;
}

using Sides = std::vector<Side>;

/* the sides the parts of this name are on */
Sides sides_of(const Figure &f, const std::string &name)
{
    Sides out;

    for (const Part &p : f.parts) {
        if (p.name == name) {
            out.push_back(p.side);
        }
    }
    return out;
}

/* the sides of the parts of this material */
Sides sides_with(const Figure &f, const std::string &material)
{
    Sides out;

    for (const Part &p : f.parts) {
        if (f.materials[p.material].name == material) {
            out.push_back(p.side);
        }
    }
    return out;
}

/* a robe or a cloak down to under the knees over two legs */
Figure clothed(Hang hang)
{
    Figure f = plain_figure({ball(Bone::Thigh, Side::Both, 0, 2), ball(Bone::Shin, Side::Both, 0, 2)});

    for (Part &p : f.parts) {
        p.rings = {{0, 2, 2, 2}, {100, 2, 2, 2}};
    }
    Part cloth;

    cloth.name = "Cloth";
    cloth.bone = Bone::Hips;
    cloth.material = 1;
    cloth.hang = hang;
    cloth.rings = {{-130, 5, 3, 3}, {0, 5, 3, 3}};
    f.parts.push_back(cloth);
    return f;
}

/* how far what is made of the material reaches into this direction where it is cut at the height z */
double reach_at(const Surface &s, int material, double z, const Vec3 &way)
{
    double far = -100;

    for (const Surface::Triangle &t : s.triangles) {
        for (size_t k = 0; k < 3 && t.material == material; k++) {
            const Vec3 &a = s.corners[(size_t)t.corners[k]].at, &b = s.corners[(size_t)t.corners[(k + 1) % 3]].at;

            if ((a.z <= z) != (b.z <= z)) {
                far = std::max(far, dot(a + (b - a) * ((z - a.z) / (b.z - a.z)), way));
            }
        }
    }
    return far;
}

/* the farthest a leg comes out of the cloth, all around him and from the hem to the hips */
double out_of_cloth(const Figure &f, const Pose &pose)
{
    const Surface s = figure_surface(f, pose);
    const PlacedBone hips = place_bones(f.body, pose).bone(Bone::Hips, Side::Right);
    const double waist = hips.from.z, hem = waist + (f.parts.back().rings.front().at + 5) / 100 * hips.length;
    double most = -100;

    for (double z = hem; z < waist - 4; z += 0.5) {
        for (int k = 0; k < 16; k++) {
            const double a = 2 * std::numbers::pi * k / 16;
            const Vec3 way{std::cos(a), std::sin(a), 0};

            most = std::max(most, reach_at(s, 0, z, way) - reach_at(s, 1, z, way));
        }
    }
    return most;
}

double out_of_cloth(Hang hang, const Pose &pose)
{
    return out_of_cloth(clothed(hang), pose);
}

/* its cloth is torn */
Figure with_tears(double percent)
{
    Figure f = clothed(Hang::Closed);

    f.parts.back().place = Place::Top;
    f.worn = {{Place::Top, "Robe", {}, {}, percent}};
    return f;
}

/* the lowest place of what is made of the material, in each of some directions around him */
std::vector<double> hems(const Surface &s, int material)
{
    std::vector<double> out(24, 100);

    for (const Surface::Triangle &t : s.triangles) {
        for (size_t k = 0; k < 3 && t.material == material; k++) {
            const Vec3 &at = s.corners[(size_t)t.corners[k]].at;
            const double way = std::atan2(at.y / 5, at.x / 3) / (2 * std::numbers::pi) + 0.5;
            double &low = out[std::min(out.size() - 1, (size_t)(way * (double)out.size()))];

            low = std::min(low, at.z);
        }
    }
    return out;
}
double ups_and_downs(const Surface &s, int material = 1)
{
    const auto [low, high] = std::ranges::minmax(hems(s, material));

    return high - low;
}
/* of the triangles that are not flat ends */
double longest_side(const Surface &s, int material)
{
    double most = 0;

    for (const Surface::Triangle &t : s.triangles) {
        const Vec3 n = s.corners[(size_t)t.corners[0]].normal;

        for (size_t k = 0; k < 3 && t.material == material && std::abs(n.z) < 0.5; k++) {
            const Vec3 way = s.corners[(size_t)t.corners[k]].at - s.corners[(size_t)t.corners[(k + 1) % 3]].at;

            most = std::max(most, std::sqrt(dot(way, way)));
        }
    }
    return most;
}
double at_waist(const Surface &s)
{
    double high = 0;

    for (const Surface::Triangle &t : s.triangles) {
        if (t.material == 1) {
            high = std::max(high, s.corners[(size_t)t.corners[0]].at.z);
        }
    }
    return high;
}
double area(const Surface &s)
{
    double sum = 0;

    for (const Surface::Triangle &t : s.triangles) {
        if (t.material == 1) {
            const Vec3 &a = s.corners[(size_t)t.corners[0]].at;
            const Vec3 n = cross(s.corners[(size_t)t.corners[1]].at - a, s.corners[(size_t)t.corners[2]].at - a);

            sum += std::sqrt(dot(n, n)) / 2;
        }
    }
    return sum;
}

Pose long_step()
{
    Pose p;

    p.right_leg = 35;
    p.left_leg = -30;
    p.left_knee = 20;
    return p;
}

constexpr Vec3 FRONT{1, 0, 0}, BACK{-1, 0, 0};

} // namespace

TEST_CASE("what is put on takes the place of what was there")
{
    Figure f = somebody();
    const Figure cap =
            thing(Place::Hat, "Cap", {named("Cap", ball(Bone::Head, Side::Middle, 90, 3))}, {plain("wool", {9, 9, 9})});

    put_on(f, cap, Place::Hat);
    REQUIRE(f.worn.size() == 1);
    CHECK(f.worn[0].name == "Cap");
    CHECK(f.worn[0].hides.empty());
    CHECK(material_of(f, "Cap") == "wool");
    CHECK(std::ranges::find(f.parts, "Hat", &Part::name) == f.parts.end());
    const Names left{"red", "wool"};

    CHECK_MESSAGE(materials(f) == left, "nothing is green any more");
    CHECK(material_of(f, "Trunk") == "red");

    /* nothing at a place takes off what is there */
    put_on(f, Figure{}, Place::Hat);
    CHECK(f.worn.empty());
    CHECK(f.parts.size() == 2);
    CHECK(materials(f) == Names{"red"});
}

TEST_CASE("a material he has already keeps his colours, and comes with those of the thing if he has not")
{
    Figure f = somebody();
    const Colour mine{1, 2, 3};
    Figure gloves = thing(Place::Arms, "Gloves", {named("Glove", ball(Bone::Hand, Side::Both, 50, 2))},
                          {plain("green", {7, 7, 7})});

    f.materials[1].colour = mine;
    put_on(f, gloves, Place::Arms);
    CHECK(f.materials[part(f, "Glove").material].colour == mine);
    CHECK(f.materials.size() == 2);
    /* what changes places keeps its colour too */
    put_on(f, Figure{}, Place::Hat);
    put_on(f, gloves, Place::Arms);
    CHECK(f.materials[part(f, "Glove").material].colour == mine);
}

TEST_CASE("a weapon brings its length")
{
    Figure f = somebody();
    Figure club = thing(Place::Weapon, "Club", {named("Club", ball(Bone::Weapon, Side::Right, 50, 2))},
                        {plain("wood", {9, 9, 9})});
    Figure cap = thing(Place::Hat, "Cap", {}, {});

    f.body.weapon = 10;
    club.body.weapon = 25;
    cap.body.weapon = 40;
    put_on(f, cap, Place::Hat);
    CHECK(f.body.weapon == 10);
    put_on(f, club, Place::Weapon);
    CHECK(f.body.weapon == 25);
    CHECK_MESSAGE(f.worn[0].place == Place::Hat, "in the order of the places");
}

TEST_CASE("tight clothes are the body's own parts in another material, and the later place wins")
{
    Figure f = somebody();
    Figure shirt = thing(Place::Top, "Shirt", {named("Tail", ball(Bone::Hips, Side::Middle, 0, 5))},
                         {plain("linen", {200, 200, 200})});
    Figure trousers = thing(Place::Legs, "Trousers", {named("Trunk", ball(Bone::Hips, Side::Middle, 5, 5))},
                            {plain("linen", {0, 0, 0}), plain("wool", {90, 90, 90})});

    shirt.worn[0].covers = {{"Trunk", 0}, {"Thigh", 0}, {"Wing", 0}};
    trousers.worn[0].covers = {{"Thigh", 1}};
    trousers.worn[0].hides = {"Tail", "Trunk"};
    trousers.parts[0].material = 1;
    /* in either order */
    put_on(f, trousers, Place::Legs);
    put_on(f, shirt, Place::Top);
    CHECK(material_of(f, "Thigh") == "red"); /* he himself does not change */

    const Figure seen = as_seen(f);

    CHECK(material_of(seen, "Thigh") == "wool");
    CHECK(seen.worn.empty());
    CHECK(std::ranges::find(seen.parts, "Tail", &Part::name) == seen.parts.end());
    REQUIRE_MESSAGE(std::ranges::count(seen.parts, "Trunk", &Part::name) == 1, "a thing does not hide its own parts");
    CHECK(part(seen, "Trunk").bone == Bone::Hips);
    CHECK_MESSAGE(material_of(seen, "Trunk") == "wool", "only the body is covered, not what else is worn");

    put_on(f, Figure{}, Place::Legs);
    CHECK(material_of(as_seen(f), "Trunk") == "linen");
    CHECK(material_of(as_seen(f), "Thigh") == "linen");
    put_on(f, Figure{}, Place::Top);
    CHECK(material_of(as_seen(f), "Thigh") == "red");
}

TEST_CASE("a limb of bones takes the place of the flesh on its own side only")
{
    Figure f = armed();

    CHECK(sides_of(as_seen(f), "Arm") == Sides{Side::Both});
    put_on(f, bare_arm(), Place::RightArm);
    CHECK(sides_of(as_seen(f), "Arm") == Sides{Side::Left});
    CHECK(sides_of(as_seen(f), "Arm bone") == Sides{Side::Right});
    CHECK(sides_of(as_seen(f), "Thigh") == Sides{Side::Both});
    CHECK(part(f, "Arm").side == Side::Both);

    /* the same thing fits his other side, and has his own place there */
    put_on(f, bare_arm(), Place::LeftArm);
    REQUIRE(f.worn.size() == 2);
    CHECK(f.worn[1].place == Place::LeftArm);
    CHECK(sides_of(as_seen(f), "Arm").empty());
    CHECK(sides_of(as_seen(f), "Arm bone") == Sides{Side::Right, Side::Left});
    f.parts[0].side = Side::Left; /* a scar, say */
    CHECK(sides_of(as_seen(f), "Arm").empty());
    put_on(f, Figure{}, Place::RightArm);
    CHECK_MESSAGE(sides_of(as_seen(f), "Arm").empty(), "that arm is bare still");
    f.parts[0].side = Side::Both;
    CHECK(sides_of(as_seen(f), "Arm") == Sides{Side::Right});
    CHECK(sides_of(as_seen(f), "Arm bone") == Sides{Side::Left});
}

TEST_CASE("clothes have the shape of the flesh, also over bare bones")
{
    Figure f = armed();

    put_on(f, bare_arm(), Place::RightArm);
    put_on(f, bare_arm(), Place::LeftArm);
    put_on(f, shirt_over("Arm"), Place::Top);

    const Figure seen = as_seen(f);

    CHECK(sides_of(seen, "Arm") == Sides{Side::Right, Side::Left});
    CHECK(material_of(seen, "Arm") == "linen");
    CHECK(part(seen, "Arm").rings == part(f, "Arm").rings);
    CHECK_MESSAGE(sides_of(seen, "Arm bone").size() == 2, "they may come out at its end");
}

TEST_CASE("under torn clothes is what is under them: skin a little deeper, or bones")
{
    Figure f = armed();

    put_on(f, shirt_over("Arm"), Place::Top);
    f.worn[0].torn = 30;

    const Figure skin = as_seen(f);

    REQUIRE(sides_of(skin, "Arm").size() == 2);
    const auto first = std::ranges::find(skin.parts, "Arm", &Part::name);
    const Part &arm = *first,
               &cloth = *std::find_if(first + 1, skin.parts.end(), [](const Part &p) { return p.name == "Arm"; });

    CHECK(skin.materials[arm.material].name == SKIN);
    CHECK(arm.torn == 0);
    CHECK(skin.materials[cloth.material].name == "linen");
    CHECK(cloth.torn == 30);
    CHECK(cloth.rings[0].wide > arm.rings[0].wide);
    CHECK(cloth.rings[0].fore > arm.rings[0].fore);
    CHECK(cloth.rings[0].back > arm.rings[0].back);

    put_on(f, bare_arm(), Place::RightArm);
    put_on(f, bare_arm(), Place::LeftArm);
    CHECK_MESSAGE(sides_of(as_seen(f), "Arm").size() == 2, "only the cloth, on either side");
    CHECK(material_of(as_seen(f), "Arm") == "linen");
}

TEST_CASE("rotten flesh is torn, the bones in it are not")
{
    Figure f = armed(), rotten = bare_arm();

    rotten.worn[0].hides.clear();
    rotten.worn[0].covers = {{"Arm", 0}};
    rotten.worn[0].torn = 40;
    put_on(f, rotten, Place::LeftArm);

    const Figure seen = as_seen(f);
    const auto torn = [&seen](const std::string &name, Side side) {
        const auto found =
                std::ranges::find_if(seen.parts, [&](const Part &p) { return p.name == name && p.side == side; });

        REQUIRE(found != seen.parts.end());
        return found->torn;
    };

    CHECK_MESSAGE(sides_with(seen, "bone") == Sides({Side::Left, Side::Left}), "the flesh has the material of rot");
    CHECK(torn("Arm", Side::Left) == 40);
    CHECK(torn("Arm", Side::Right) == 0);
    CHECK(torn("Arm bone", Side::Left) == 0);

    /* what is not skin is an undershirt: only torn */
    f.materials[f.parts[0].material].name = "linen";
    CHECK(sides_with(as_seen(f), "bone") == Sides{Side::Left});
}

TEST_CASE("a torn thing is ragged where it ends, not where it goes on")
{
    Figure f = armed();
    Figure robe = thing(Place::Top, "Robe",
                        {named("Vest", ball(Bone::Torso, Side::Middle, 50, 5)),
                         named("Skirt", ball(Bone::Hips, Side::Middle, 0, 5))},
                        {plain("linen", {200, 200, 200})});

    robe.parts[1].hang = Hang::Closed;
    robe.worn[0].covers = {{"Arm", 0}, {"Thigh", 0}};
    put_on(f, robe, Place::Top);
    CHECK_FALSE_MESSAGE(part(as_seen(f), "Skirt").loose, "nothing is torn");
    f.worn[0].torn = 50;
    /* the skirt hangs free, though the thighs are covered too */
    CHECK(part(as_seen(f), "Skirt").loose);
    CHECK_FALSE(part(as_seen(f), "Vest").loose);
    const auto sleeve = [](const Figure &he) {
        return std::ranges::find_if(he.parts, [](const Part &p) { return p.name == "Arm" && p.torn > 0; })->loose;
    };

    CHECK(sleeve(as_seen(f)));
    f.parts.push_back(named("Sleeve", ball(Bone::Forearm, Side::Both, 50, 2), Place::Top));
    CHECK_FALSE(sleeve(as_seen(f)));
    f.parts.back() = named("Forearm", ball(Bone::Forearm, Side::Both, 50, 2));
    CHECK(sleeve(as_seen(f)));
    f.worn[0].covers.push_back({"Forearm", 0});
    CHECK_FALSE_MESSAGE(sleeve(as_seen(f)), "tight clothes go on as well");
}

TEST_CASE("each material knows what is made of it, as far as it is seen")
{
    Figure f = somebody();

    CHECK(seen_on(f) == std::vector<Names>{{"body"}, {"Green hat"}});
    put_on(f,
           thing(Place::Arms, "Gloves", {named("Glove", ball(Bone::Hand, Side::Both, 50, 2))},
                 {plain("green", {7, 7, 7})}),
           Place::Arms);
    CHECK(seen_on(f) == std::vector<Names>{{"body"}, {"Gloves", "Green hat"}});
    f.worn[0].covers = {{"Trunk", 1}};
    CHECK(seen_on(f) == std::vector<Names>{{"body"}, {"Gloves", "Green hat"}});
    f.worn[0].covers = {{"Trunk", 1}, {"Thigh", 1}};
    f.worn[1].hides = {"Glove"};
    CHECK_MESSAGE(seen_on(f) == std::vector<Names>({{}, {"Gloves", "Green hat"}}), "none of his body is seen");
}

TEST_CASE("a look: its shape, its clothes with their colours, or both; the body stays his")
{
    Figure look = thing(Place::Weapon, "Janitor", {named("Broom", ball(Bone::Weapon, Side::Right, 90, 3))},
                        {plain("straw", {200, 180, 90}), plain("red", {99, 0, 0})});

    look.shape[(size_t)Shape::Belly] = 150;
    look.body.weapon = 22;
    look.body.thigh = 30;

    Figure f = somebody();
    const Body body = f.body;

    f.shape[(size_t)Shape::Head] = 120;
    take_look(f, look, {.clothes = false});
    CHECK(f.shape == look.shape);
    CHECK(f.worn == somebody().worn);
    CHECK(f.materials == somebody().materials);

    f = somebody();
    take_look(f, look, {.shape = false});
    CHECK(f.shape == AS_HE_IS);
    REQUIRE(f.worn.size() == 1);
    CHECK_MESSAGE(f.worn[0].place == Place::Weapon, "the hat is not part of the look");
    CHECK(f.materials[part(f, "Trunk").material].colour == Colour{99, 0, 0});
    CHECK(f.body.weapon == 22);
    CHECK(f.body.thigh == body.thigh);

    /* and what he looks like fits another one */
    Figure other = somebody();

    f.body.thigh = 20;
    const Figure mine = look_of(f);

    CHECK(mine.parts.size() == 1);
    CHECK(mine.poses.empty());
    CHECK_MESSAGE(mine.body.thigh == Body{}.thigh, "nothing of his body goes along");
    f.body.thigh = other.body.thigh;
    take_look(other, mine, {});
    CHECK(as_seen(other) == as_seen(f));
}

TEST_CASE("a look's limbs are taken for themselves, or left as they are")
{
    Figure f = armed(), look = shirt_over("Arm");

    put_on(look, bare_arm(), Place::RightArm);
    take_look(f, look, {.limbs = false});
    CHECK(worn_at(f, Place::Top));
    CHECK_FALSE(worn_at(f, Place::RightArm));

    f = armed();
    take_look(f, look, {.shape = false, .clothes = false});
    CHECK_FALSE(worn_at(f, Place::Top));
    CHECK(worn_at(f, Place::RightArm));
    CHECK_FALSE_MESSAGE(worn_at(f, Place::LeftArm), "only the arm that is bare in the look");

    /* a look with whole limbs makes them whole */
    take_look(f, shirt_over("Arm"), {});
    CHECK_FALSE(worn_at(f, Place::RightArm));
}

TEST_CASE("what is worn, hanging cloth and sliders are the same after they were written and read")
{
    Figure f = somebody(), back;
    std::string err;
    Figure robe = thing(Place::Top, "A \"long\" robe", {clothed(Hang::Closed).parts[2]},
                        {plain("wool", {1, 2, 3}), plain("linen", {4, 5, 6})});

    robe.worn[0].covers = {{"Trunk", 0}, {"Thigh", 1}, {"Shin", 1}, {"Foot", 0}};
    robe.worn[0].hides = {"Tail", "Belt"};
    robe.worn[0].torn = 35;
    put_on(f, robe, Place::Top);
    f.shape[(size_t)Shape::Legs] = 61;
    f.shape[(size_t)Shape::Head] = 120;
    std::ranges::stable_sort(f.parts, {}, &Part::place); /* the body first, then place by place */
    REQUIRE_MESSAGE(figure_from_toml(figure_toml(f), back, err), err);
    CHECK(back == f);

    robe.parts[0].hang = Hang::Open;
    REQUIRE_MESSAGE(look_from_toml(look_toml(robe), back, err), err);
    CHECK(back == robe);

    Figure club = thing(Place::Weapon, "Club", {named("Club", ball(Bone::Weapon, Side::Right, 50, 2))},
                        {plain("wood", {9, 9, 9})});

    club.body.weapon = 25;
    REQUIRE_MESSAGE(look_from_toml(look_toml(club), back, err), err);
    CHECK(back.body.weapon == 25);
}

TEST_CASE("a mistake in what is worn is named")
{
    const auto told = [](const std::string &more) {
        Figure f;
        std::string err;

        CHECK_FALSE(look_from_toml("name = \"A\"\nmaterials = [[\"wool\", 1, 2, 3, 4, 5, 6, 7]]\n" + more, f, err));
        return err;
    };
    const auto cloth = [](const std::string &bone, const std::string &side, const std::string &hang) {
        return "worn = [[\"top\", \"Robe\", [], [], [[\"Cloth\", \"" + bone + "\", \"" + side +
               "\", \"wool\", 0, [0, 0], [0, 0], " + hang + "[0, 1, 1, 1], [9, 1, 1, 1]]]]]\n";
    };
    Figure f;
    std::string err;

    REQUIRE_MESSAGE(look_from_toml("name = \"A\"\nmaterials = [[\"wool\", 1, 2, 3, 4, 5, 6, 7]]\n" +
                                           cloth("hips", "middle", "\"open\", "),
                                   f, err),
                    err);
    CHECK(f.parts[0].hang == Hang::Open);
    CHECK(told(cloth("hips", "middle", "\"loose\", ")) == "Cloth: how it hangs is unknown: loose");
    CHECK(told(cloth("torso", "middle", "\"open\", ")) == "Cloth: only a part on the middle of the hips can hang");
    CHECK(told("worn = [[\"wing\", \"X\", [], [], []]]\n") == "X: the place is unknown: wing");
    CHECK(told("worn = [[\"body\", \"X\", [], [], []]]\n") == "X: nothing can be worn at the place body");
    CHECK(told("worn = [[\"hat\", \"X\", [], [], []], [\"hat\", \"Y\", [], [], []]]\n") == "Y: the place hat is taken");
    CHECK(told("worn = [[\"hat\", \"X\", [[\"gold\", \"Trunk\"]], [], []]]\n") == "X: there is no material gold");
    CHECK(told("worn = [[\"hat\", \"X\", [], [], [], 120]]\n") == "X: how torn it is must be a number from 0 to 100");
    CHECK(told("shape = [[\"Tail\", 120]]\n") == "shape: there is no slider Tail");
    CHECK(told("shape = [[\"Build\", 900]]\n") == "shape: Build must be a number from 60 to 180");
}

TEST_CASE("legs do not come through a robe, however long the step")
{
    CHECK_MESSAGE(out_of_cloth(Hang::No, long_step()) > 3, "a stiff one they would");
    CHECK(out_of_cloth(Hang::Closed, long_step()) < 0);
    for (int k = 0; k < 8; k++) {
        Pose p;

        p.right_leg = 40 * std::cos(k * 0.7);
        p.left_leg = -p.right_leg;
        p.right_knee = 8.0 * k;
        p.left_leg_out = 3.0 * k;
        CAPTURE(k);
        CHECK(out_of_cloth(Hang::Closed, p) < 0.25); /* pixels: the tip of a foot kicked far back */
    }
}

TEST_CASE("a foot that is lifted behind him stays under a long robe")
{
    Figure f = clothed(Hang::Closed);
    Part foot = ball(Bone::Foot, Side::Both, 0, 1.5);

    foot.rings = {{0, 1.5, 1.5, 1.5}, {100, 1.5, 1.5, 1.5}};
    f.parts.insert(f.parts.begin(), foot);
    f.parts.back().rings.front().at = -190;
    for (const double knee : {30.0, 60.0, 80.0}) {
        for (const double ankle : {-30.0, 0.0, 30.0}) {
            Pose p;

            p.right_leg = -15;
            p.right_knee = knee;
            p.right_ankle = ankle;
            CAPTURE(knee);
            CAPTURE(ankle);
            CHECK(out_of_cloth(f, p) < 0.3);
        }
    }
}

TEST_CASE("cloth hangs as it is cut where nothing pushes it, and falls straight from where something does")
{
    const Surface still = figure_surface(clothed(Hang::Closed), {});

    CHECK(reach_at(still, 1, 12, FRONT) == doctest::Approx(3).epsilon(0.05));
    CHECK(reach_at(still, 1, 12, {0, 1, 0}) == doctest::Approx(5).epsilon(0.05));

    Pose knee_up;

    knee_up.right_leg = 60;
    knee_up.right_knee = 110; /* the shin goes back again below it */
    const Surface s = figure_surface(clothed(Hang::Closed), knee_up);
    double out = 0;

    for (double z = 24; z > 9; z -= 1.5) {
        const double here = reach_at(s, 1, z, FRONT);

        CHECK(here > out - 0.3);
        out = std::max(out, here);
    }
    CHECK(out > 8);
}

TEST_CASE("a cloak is pushed from behind only and trails; a robe does not trail")
{
    const Surface still = figure_surface(clothed(Hang::Open), {}),
                  step = figure_surface(clothed(Hang::Open), long_step());

    CHECK(reach_at(step, 1, 12, FRONT) < reach_at(still, 1, 12, FRONT) + 0.5);
    CHECK(reach_at(step, 1, 12, BACK) > reach_at(still, 1, 12, BACK) + 3);

    Pose windy;

    windy.cape = 30;
    const Surface blown = figure_surface(clothed(Hang::Open), windy),
                  robe = figure_surface(clothed(Hang::Closed), windy);

    CHECK(reach_at(blown, 1, 12, BACK) > reach_at(still, 1, 12, BACK) + 4);
    CHECK_MESSAGE(reach_at(blown, 1, 26, BACK) < reach_at(still, 1, 26, BACK) + 2, "it is held at the hips");
    CHECK(reach_at(robe, 1, 12, BACK) == doctest::Approx(3).epsilon(0.05));
}

/* a narrow piece in front of him, or behind him */
Figure with_flap(double shift)
{
    Figure f = clothed(Hang::Flap);

    f.parts[2].shift_front = shift;
    f.parts[2].rings = {{-100, 1, 0.5, 0.5}, {0, 3, 0.5, 0.5}};
    return f;
}

TEST_CASE("a flap is pushed to its side by the legs and stays as narrow as it is")
{
    const Vec3 left{0, 1, 0};
    const Surface still = figure_surface(with_flap(3), {}), step = figure_surface(with_flap(3), long_step()),
                  behind = figure_surface(with_flap(-3), long_step());

    CHECK(reach_at(still, 1, 14, left) < 2);
    CHECK(reach_at(step, 1, 14, left) < 2);
    /* its inner side is in front of the leg in front, and behind the one behind */
    CHECK(reach_at(still, 1, 14, BACK) < -2);
    CHECK(-reach_at(step, 1, 14, BACK) > reach_at(step, 0, 14, FRONT));
    CHECK(-reach_at(behind, 1, 14, FRONT) > reach_at(behind, 0, 14, BACK));
    /* it lies close to the leg, and where nothing is in its way it stays where it is */
    CHECK(-reach_at(step, 1, 14, BACK) < reach_at(step, 0, 14, FRONT) + 3);

    Figure alone = with_flap(3);

    alone.parts = {alone.parts[2]};
    CHECK(reach_at(figure_surface(alone, {}), 1, 14, FRONT) == doctest::Approx(3.5));
}

TEST_CASE("a cloak hangs over what else hangs")
{
    Figure f = clothed(Hang::Open);
    Part skirt = f.parts[2];

    skirt.hang = Hang::Closed;
    skirt.material = 0;
    skirt.rings = {{-100, 7, 6, 8}, {0, 4, 3, 3}};
    f.parts.push_back(skirt);
    const Surface s = figure_surface(f, {});

    CHECK(reach_at(s, 0, 14, BACK) > 7);
    CHECK(reach_at(s, 1, 14, BACK) > reach_at(s, 0, 14, BACK));
    CHECK_MESSAGE(reach_at(s, 1, 14, FRONT) < 4, "in front it is open");
}

/* a red trunk under a green cloak of two halves, 4 pixels off the middle; `past` percent they reach past each other */
Figure cloaked(double past)
{
    Figure f = plain_figure({ball(Bone::Torso, Side::Middle, 0, 3)});
    Part upper;

    f.parts[0].rings.back().at = 70;
    upper.name = "Cape";
    upper.place = Place::Back;
    upper.material = 1;
    upper.rings = {{-past, 5, 4, 4}, {100, 5, 4, 4}};
    Part lower = upper;

    lower.name = "Cape below";
    lower.bone = Bone::Hips;
    lower.hang = Hang::Open;
    lower.rings = {{-110, 5, 4, 4}, {past, 5, 4, 4}};
    f.parts.push_back(upper);
    f.parts.push_back(lower);
    f.worn = {{Place::Back, "Cloak", {}, {}}};
    return f;
}

/* how far what `which` takes of a surface reaches out from his hips, straight behind his middle, `turn` degrees up from
   level: its skin is cut there */
template <class Which> double behind_him(const Surface &s, const PlacedBone &hips, double turn, const Which &which)
{
    const Vec3 way = about_y(turn) * Vec3{-1, 0, 0}, across = about_y(turn) * Vec3{0, 0, 1};
    double far = 0;

    for (const Surface::Triangle &t : s.triangles) {
        for (size_t k = 0; k < 3 && which(t); k++) {
            const Vec3 a = s.corners[(size_t)t.corners[k]].at - hips.from,
                       b = s.corners[(size_t)t.corners[(k + 1) % 3]].at - hips.from;
            const double from = dot(a, across), to = dot(b, across);

            if ((from <= 0) != (to <= 0) && std::abs(a.y) < 0.6) {
                far = std::max(far, dot(a + (b - a) * (-from / (to - from)), way));
            }
        }
    }
    return far;
}

TEST_CASE("a cloak goes around the hips in one piece when he bends")
{
    for (const double past : {0.0, 20.0}) {
        for (const double lean : {-10, 0, 30, 60, 85}) {
            CAPTURE(past);
            CAPTURE(lean);
            Pose pose;

            pose.lean = lean;
            const Figure f = cloaked(past);
            const Skeleton skeleton = place_bones(f.body, pose);
            const PlacedBone &hips = skeleton.bone(Bone::Hips, Side::Right),
                             &torso = skeleton.bone(Bone::Torso, Side::Right);
            const Surface s = figure_surface(f, pose);
            double nearest = 100, farthest = 0;

            /* between the halves */
            for (double turn = 1; turn < lean; turn += 2) {
                const double far =
                        behind_him(s, hips, turn, [](const Surface::Triangle &t) { return t.material == 1; });

                nearest = std::min(nearest, far);
                farthest = std::max(farthest, far);
            }
            if (lean > 0) {
                CHECK(nearest > 3.9);
                CHECK(farthest < 4.1);
            }
            CHECK(reach_at(s, 1, hips.from.z - 8, BACK) == doctest::Approx(4).epsilon(0.05));
            CHECK(torso.from.z == hips.from.z);

            /* from behind nothing of the trunk is seen */
            const Picture seen = draw_figure(f, pose, 90);
            int red = 0;

            for (int i = 0; i < PICTURE_SIZE * PICTURE_SIZE; i++) {
                const uint8_t *const dot = seen.at(i % PICTURE_SIZE, i / PICTURE_SIZE);

                red += dot[3] && dot[0] > dot[1];
            }
            CHECK(red == 0);
        }
    }
}

TEST_CASE("a cloak goes on only from its own upper half")
{
    const auto lowest = [](const Figure &f) {
        const Surface s = figure_surface(f, {});
        double low = 100;

        for (const Surface::Triangle &t : s.triangles) {
            for (const int c : t.corners) {
                low = t.material == 1 ? std::min(low, s.corners[(size_t)c].at.z) : low;
            }
        }
        return low;
    };
    Figure f = cloaked(20), alone = f;

    f.parts[1].place = Place::Top; /* a jerkin of the same cloth, which ends below the waist */
    f.worn = {{Place::Back, "Cloak", {}, {}}, {Place::Top, "Jerkin", {}, {}}};
    f.parts[2].rings = {{-10, 5, 4, 4}, {20, 5, 4, 4}};
    alone.parts.erase(alone.parts.begin() + 2);
    CHECK(lowest(f) == doctest::Approx(lowest(alone)));

    /* halves that do not come to the waist, or lie all on its other side, stay as they are */
    const std::pair<std::vector<Ring>, std::vector<Ring>> apart[] = {
            {{{10, 5, 4, 4}, {90, 5, 4, 4}}, {{-60, 5, 4, 4}, {0, 5, 4, 4}}},
            {{{-40, 5, 4, 4}, {-10, 5, 4, 4}}, {{-60, 5, 4, 4}, {0, 5, 4, 4}}},
            {{{0, 5, 4, 4}, {90, 5, 4, 4}}, {{-60, 5, 4, 4}, {-10, 5, 4, 4}}},
            {{{0, 5, 4, 4}, {90, 5, 4, 4}}, {{0, 5, 4, 4}, {30, 5, 4, 4}}},
    };

    for (const auto &[upper, lower] : apart) {
        Figure two = cloaked(0), first = two, second = two;

        two.parts[1].rings = first.parts[1].rings = upper;
        two.parts[2].rings = second.parts[2].rings = lower;
        first.parts.erase(first.parts.begin() + 2);
        second.parts.erase(second.parts.begin() + 1);
        CHECK(figure_surface(two, {}).triangles.size() ==
              figure_surface(first, {}).triangles.size() + figure_surface(second, {}).triangles.size() -
                      figure_surface(plain_figure({two.parts[0]}), {}).triangles.size());
    }
}

/* a trunk and a seat that stands out behind him, over them a robe that hangs from the hips; does it cover them too? */
Figure robed(bool covers, double torn = 0)
{
    Figure f = plain_figure(
            {named("Trunk", ball(Bone::Torso, Side::Middle, 0, 3)), named("Seat", ball(Bone::Hips, Side::Both, 0, 2))});
    Part robe = named("Robe", ball(Bone::Hips, Side::Middle, 0, 3));

    f.parts[0].rings = {{-10, 4, 3, 3}, {90, 4, 3, 3}};
    f.parts[1].shift_front = -3; /* farther than the robe is wide */
    f.parts[1].shift_out = 1;
    robe.place = Place::Top;
    robe.material = 1;
    robe.hang = Hang::Closed;
    robe.rings = {{-120, 8, 7, 7}, {5, 5, 4, 4}};
    f.parts.push_back(robe);
    f.worn = {{Place::Top, "Robe", {}, {}, torn}};
    if (covers) {
        f.worn[0].covers = {{"Trunk", 1}, {"Seat", 1}};
    }
    return f;
}

/* the pieces a surface has of a part */
std::vector<size_t> pieces_of(const Surface &s, const std::string &name)
{
    std::vector<size_t> out;

    for (size_t i = 0; i < s.pieces.size(); i++) {
        if (s.pieces[i].name == name) {
            out.push_back(i);
        }
    }
    return out;
}

TEST_CASE("a robe goes on over his seat to his back in one piece when he bends")
{
    for (const double lean : {-10, 0, 30, 60, 85}) {
        Pose pose;

        pose.lean = lean;
        Figure f = robed(true);
        Part breeches = named("Breeches", ball(Bone::Hips, Side::Middle, 0, 5));

        breeches.place = Place::Legs;
        f.parts.insert(f.parts.begin(), breeches);
        f.worn.push_back({Place::Legs, "Breeches", {}, {}});
        const PlacedBone hips = place_bones(f.body, pose).bone(Bone::Hips, Side::Right);
        const Surface s = figure_surface(f, pose);
        const auto reach = [&](double turn, const std::string &name) {
            return behind_him(s, hips, turn,
                              [&](const Surface::Triangle &t) { return s.pieces[(size_t)t.piece].name == name; });
        };

        CAPTURE(lean);
        for (double turn = 1; turn < lean - 1; turn += 2) {
            CAPTURE(turn);
            CHECK(reach(turn, "Robe") == doctest::Approx(4).epsilon(0.05)); /* as wide as at the waist, not the hem */
            CHECK(reach(turn, "Seat") < reach(turn, "Robe"));
            CHECK(reach(turn, "Breeches") < reach(turn, "Robe"));
        }
        double nearest = 100; /* it goes in to him, or one could look into it from above */

        for (const Surface::Triangle &t : s.triangles) {
            for (const int c : t.corners) {
                if (t.piece == (int)pieces_of(s, "Robe").front()) {
                    nearest = std::min(nearest, length(s.corners[(size_t)c].at - hips.from));
                }
            }
        }
        CHECK(nearest == doctest::Approx(3).epsilon(0.05));
    }
}

TEST_CASE("a skirt that is not of the cloth of his trunk ends at his hips")
{
    CHECK(pieces_of(figure_surface(robed(true), {}), "Robe").size() == 2);
    CHECK(pieces_of(figure_surface(robed(false), {}), "Robe").size() == 1);

    Figure other = robed(true), above = other, below = other;

    other.materials.push_back(plain("wool", {90, 90, 90}));
    other.worn[0].covers[0].material = other.materials.size() - 1;
    CHECK(pieces_of(figure_surface(other, {}), "Robe").size() == 1);
    above.parts[2].rings.front().at = 0; /* it does not hang below the waist, or does not come up to it */
    below.parts[2].rings.back().at = -5;
    CHECK(pieces_of(figure_surface(above, {}), "Robe").size() == 1);
    CHECK(pieces_of(figure_surface(below, {}), "Robe").size() == 1);

    Figure flap = robed(true), kilt = flap;

    flap.parts[2].hang = Hang::Flap;
    CHECK(pieces_of(figure_surface(flap, {}), "Robe").size() == 1);
    kilt.parts[2].place = Place::Legs; /* of the same stuff as what is on his trunk, but another thing */
    kilt.worn.push_back({Place::Legs, "Kilt", {}, {}});
    CHECK(pieces_of(figure_surface(kilt, {}), "Robe").size() == 1);
}

TEST_CASE("a torn robe is whole around his seat, and torn as it was elsewhere")
{
    const Surface s = figure_surface(robed(true, 40), {}), alone = figure_surface(robed(false, 40), {});
    const std::vector<size_t> pieces = pieces_of(s, "Robe");

    REQUIRE(pieces.size() == 2);
    CHECK(s.pieces[pieces[0]].torn != s.pieces[pieces[1]].torn);
    CHECK(ups_and_downs(s) > 1);
    const std::vector<double> now = hems(s, 1), was = hems(alone, 1);

    for (size_t i = 0; i < now.size(); i++) {
        CAPTURE(i);
        CHECK(std::abs(now[i] - was[i]) < 0.05); /* pixels: its cross-sections are a little closer to each other */
    }
}

TEST_CASE("cloth does not go into the ground, and its hem goes with the length of the legs")
{
    const auto hem = [](const Figure &f, const Pose &pose) {
        const Surface s = figure_surface(f, pose);
        double low = 100;

        for (const Surface::Triangle &t : s.triangles) {
            for (const int c : t.corners) {
                low = t.material == 1 ? std::min(low, s.corners[(size_t)c].at.z) : low;
            }
        }
        return low;
    };
    Pose squat;

    squat.right_leg = squat.left_leg = 110;
    squat.right_knee = squat.left_knee = 150;
    CHECK(hem(clothed(Hang::No), squat) < 0);
    CHECK(hem(clothed(Hang::Closed), squat) > 0);
    CHECK(hem(with_flap(3), squat) > 0);

    Figure f = clothed(Hang::Closed);
    const double usual = hem(f, {}), hips = place_bones(f.body, {}).bone(Bone::Hips, Side::Right).from.z;

    f.shape[(size_t)Shape::Legs] = 50;
    CHECK(hips - (f.body.thigh + f.body.shin) / 2 - hem(f, {}) == doctest::Approx((hips - usual) / 2).epsilon(0.02));
    f.shape = AS_HE_IS;
    f.shape[(size_t)Shape::Torso] = 150;
    CHECK(hem(f, {}) == doctest::Approx(usual).epsilon(0.02));
}

TEST_CASE("cloth hangs in tongues where it is torn, and there are holes in it")
{
    const Figure whole = clothed(Hang::Closed);
    const Surface before = figure_surface(whole, {});

    CHECK_MESSAGE(ups_and_downs(before) < 0.01, "a straight hem");
    for (const double percent : {20.0, 60.0}) {
        const Surface s = figure_surface(with_tears(percent), {});
        const double most = percent / 100 * 1.3 * whole.body.torso; /* the cloth is so long */

        CAPTURE(percent);
        CHECK(ups_and_downs(s) > 0.4 * most);
        CHECK(ups_and_downs(s) < most + 1);
        CHECK_MESSAGE(at_waist(s) == doctest::Approx(at_waist(before)).epsilon(0.02), "the upper end stays");
    }
    CHECK(area(figure_surface(with_tears(60), {})) < 0.8 * area(figure_surface(with_tears(20), {})));
}

TEST_CASE("a part that another one goes on from has holes only, and no two are torn alike")
{
    Figure f = clothed(Hang::Closed);
    Part vest = named("Vest", ball(Bone::Torso, Side::Middle, 0, 5), Place::Top);

    vest.material = 2;
    vest.rings = {{0, 5, 4, 4}, {90, 5, 4, 4}};
    vest.round_start = vest.round_end = 0;
    f.materials.push_back(plain("wool", {9, 9, 9}));
    f.parts.back().place = Place::Top;
    f.parts.push_back(vest);
    f.worn = {{Place::Top, "Robe", {}, {}, 60}};
    CHECK(ups_and_downs(figure_surface(f, {}), 2) < 0.2);
    CHECK(ups_and_downs(figure_surface(f, {}), 1) > 5);
    /* the ragged edge is that of small steps */
    CHECK(longest_side(figure_surface(f, {}), 2) < 1.3);

    f.parts[2].name = "Other";
    CHECK(hems(figure_surface(f, {}), 1) != hems(figure_surface(with_tears(60), {}), 1));
}

TEST_CASE("a torn thing is seen from inside too, and torn alike however he moves")
{
    const Surface still = figure_surface(with_tears(50), {}), walking = figure_surface(with_tears(50), long_step());
    const auto cloth = [](const Surface &s) {
        std::vector<std::array<int, 3>> out;

        for (const Surface::Triangle &t : s.triangles) {
            if (t.material == 1) {
                out.push_back({t.corners[0], t.corners[1], t.corners[2]});
            }
        }
        return out;
    };
    const auto all = cloth(still);

    CHECK(all == cloth(walking));
    REQUIRE_FALSE(all.empty());
    for (const auto &[a, b, c] : all) {
        REQUIRE(std::ranges::find(all, std::array<int, 3>{a, c, b}) != all.end());
    }
}

TEST_CASE("a lizard wears only what is a lizard's, and nobody else does; weapons and emblems of people are for it too")
{
    const Figure hat = thing(Place::Hat, "Wide hat", {}, {}), broom = thing(Place::Weapon, "Broom", {}, {});
    Figure star = thing(Place::OnChest, "Star", {}, {});
    Figure claws = thing(Place::Arms, "Claws", {}, {}), man = somebody(), lizard = man, spider = man;

    claws.kind = lizard.kind = BodyKind::Lizard;
    claws.shape[(size_t)Shape::Size] = 120;
    spider.kind = BodyKind::Spider;
    for (const Figure *who : {&man, &lizard, &spider}) {
        const bool scaly = who == &lizard, man_too = who == &man;
        Figure he = *who;

        CAPTURE(KIND_NAMES[(int)who->kind]);
        put_on(he, claws, Place::Arms);
        CHECK((worn_at(he, Place::Arms) != nullptr) == scaly);
        CHECK((he == *who) == !scaly);
        he = *who;
        take_look(he, claws, {true, true, true});
        CHECK((worn_at(he, Place::Arms) != nullptr) == scaly);
        CHECK((he == *who) == !scaly);
        put_on(he, hat, Place::Hat);
        CHECK((worn_at(he, Place::Hat) && worn_at(he, Place::Hat)->name == "Wide hat") == man_too);
        put_on(he, broom, Place::Weapon);
        CHECK((worn_at(he, Place::Weapon) && worn_at(he, Place::Weapon)->name == "Broom") == (man_too || scaly));
        put_on(he, star, Place::OnChest);
        CHECK((worn_at(he, Place::OnChest) != nullptr) == (man_too || scaly));
        he = *who;
        take_look(he, broom, {true, true, true});
        CHECK_MESSAGE((worn_at(he, Place::Weapon) && worn_at(he, Place::Weapon)->name == "Broom") == man_too,
                      "a whole look is for its own kind");
        CHECK_MESSAGE(he.kind == who->kind, "nobody becomes another by what he wears");
    }

    const Scratch s;
    Wardrobe w;
    std::string err;

    std::filesystem::create_directories(s.dir / "wardrobe");
    std::ofstream(s.dir / "wardrobe/claws.toml") << look_toml(claws);
    std::ofstream(s.dir / "wardrobe/hat.toml") << look_toml(hat);
    std::ofstream(s.dir / "wardrobe/broom.toml") << look_toml(broom);
    REQUIRE_MESSAGE(w.load(s.dir.string(), err), err);
    CHECK(w.pieces(Place::Arms, BodyKind::Lizard).size() == 1);
    CHECK(w.pieces(Place::Arms, BodyKind::Person).empty());
    CHECK(w.pieces(Place::Arms, BodyKind::Spider).empty());
    CHECK(w.pieces(Place::Hat, BodyKind::Lizard).empty());
    CHECK(w.pieces(Place::Hat, BodyKind::Person).size() == 1);
    CHECK(w.pieces(Place::Hat, BodyKind::Spider).empty());
    CHECK(w.pieces(Place::Weapon, BodyKind::Lizard).size() == 1);
    CHECK(w.pieces(Place::Weapon, BodyKind::Person).size() == 1);
    CHECK(w.pieces(Place::Weapon, BodyKind::Spider).empty());
}

TEST_CASE("the wardrobe reads its folders, and what is broken does not keep the rest away")
{
    const Scratch s;
    Wardrobe w;
    std::string err;
    const auto file = [&s](const std::string &path, const std::string &text) {
        std::filesystem::create_directories((s.dir / path).parent_path());
        std::ofstream(s.dir / path) << text;
    };

    CHECK_MESSAGE(w.load(s.dir.string(), err), err);
    CHECK(w.presets().empty());
    file("wardrobe/b.toml", look_toml(thing(Place::Hat, "Wide hat", {}, {})));
    file("wardrobe/a.toml", look_toml(thing(Place::Hat, "Zylinder", {}, {})));
    file("wardrobe/c.toml", look_toml(thing(Place::Feet, "Boots", {}, {})));
    file("wardrobe/notes.txt", "not one");
    file("presets/k.toml", look_toml(thing(Place::Feet, "Knight", {}, {})));
    CHECK_MESSAGE(w.load(s.dir.string(), err), err);
    REQUIRE(w.pieces(Place::Hat, BodyKind::Person).size() == 2);
    CHECK(w.pieces(Place::Hat, BodyKind::Person)[0]->name == "Wide hat");
    CHECK(w.pieces(Place::Hat, BodyKind::Person)[1]->name == "Zylinder");
    CHECK(w.pieces(Place::Beard, BodyKind::Person).empty());
    file("wardrobe/d.toml", look_toml(bare_arm()));
    CHECK_MESSAGE(w.load(s.dir.string(), err), err);
    CHECK(w.pieces(Place::RightArm, BodyKind::Person).size() == 1);
    CHECK_MESSAGE(w.pieces(Place::LeftArm, BodyKind::Person) == w.pieces(Place::RightArm, BodyKind::Person),
                  "one thing for both");
    CHECK(w.pieces(Place::LeftLeg, BodyKind::Person).empty());
    file("wardrobe/broken.toml", "nonsense");
    CHECK_FALSE(w.load(s.dir.string(), err));
    CHECK(err.find("broken.toml") != std::string::npos);
    CHECK(w.pieces(Place::Hat, BodyKind::Person).size() == 2);
    CHECK(w.presets().size() == 1);
}

TEST_CASE("a look is kept as a preset without the body it was made on")
{
    const Scratch s;
    Wardrobe w;
    std::string err;
    Figure f = somebody();

    REQUIRE(w.load(s.dir.string(), err));
    f.shape[(size_t)Shape::Size] = 80;
    CHECK_FALSE(w.has_preset("Small One"));
    REQUIRE_MESSAGE(w.save_preset(f, "Small One", err), err);
    CHECK(w.has_preset("Small One"));
    REQUIRE(w.presets().size() == 1);
    CHECK(w.presets()[0].name == "Small One");
    CHECK(w.presets()[0].shape == f.shape);
    CHECK(w.presets()[0].parts.size() == 1);
    CHECK(std::filesystem::exists(s.file("presets/small_one.toml")));
    f.shape = AS_HE_IS;
    REQUIRE(w.save_preset(f, "Small One", err));
    REQUIRE(w.presets().size() == 1);
    CHECK(w.presets()[0].shape == AS_HE_IS);
    CHECK_FALSE(w.save_preset(f, "?", err));
    CHECK(err.find("letter") != std::string::npos);
    CHECK_FALSE(w.has_preset("?"));
    CHECK_FALSE_MESSAGE(w.has_preset(std::string(300, 'a')), "no file can have such a long name");
}

TEST_CASE("the wardrobe that comes with the program fits the characters that do")
{
    const std::string folder = "../../Resources/Figures";
    Wardrobe w;
    Figure f;
    PoseSet poses;
    std::string err;

    REQUIRE_MESSAGE(w.load(folder, err), err);
    REQUIRE_MESSAGE(load_figure(folder + "/mercenary.toml", f, poses, err), err);
    for (int place = 1; place < PLACES; place++) {
        const std::vector<const Figure *> all = w.pieces((Place)place, BodyKind::Person);

        CAPTURE(PLACE_NAMES[place]);
        CHECK_MESSAGE(all.empty() == ((Place)place == Place::Tail), "only a lizard has a tail");
        for (const Figure *look : all) {
            CAPTURE(look->name);
            REQUIRE(look->worn.size() == 1);
            CHECK(look->worn[0].name == look->name);
            CHECK_MESSAGE(look->worn[0].place <= twin_of(look->worn[0].place), "a limb is made for the right side");
            for (const Cover &c : look->worn[0].covers) {
                CAPTURE(c.part);
                CHECK(std::ranges::any_of(f.parts,
                                          [&c](const Part &p) { return p.place == Place::Body && p.name == c.part; }));
            }
        }
    }
}

TEST_CASE("the markings and spiders that come with the program go on the spider, and on nobody else")
{
    const std::string folder = "../../Resources/Figures";
    Wardrobe w;
    Figure spider, man;
    PoseSet poses;
    std::string err;

    REQUIRE_MESSAGE(w.load(folder, err), err);
    REQUIRE_MESSAGE(load_figure(folder + "/spider.toml", spider, poses, err), err);
    REQUIRE_MESSAGE(load_figure(folder + "/mercenary.toml", man, poses, err), err);
    for (const Place place : {Place::OnBack, Place::Legs}) {
        const std::vector<const Figure *> all = w.pieces(place, BodyKind::Spider);

        CAPTURE(PLACE_NAMES[(int)place]);
        CHECK_FALSE(all.empty());
        for (const Figure *look : all) {
            CAPTURE(look->name);
            Figure he = spider, other = man;

            put_on(he, *look, place);
            put_on(other, *look, place);
            CHECK(worn_at(he, place));
            CHECK(other == man);
            const Figure seen = as_seen(he);

            CHECK_MESSAGE(std::ranges::any_of(seen.parts,
                                              [&](const Part &p) {
                                                  return place == Place::Legs
                                                                 ? p.bone == Bone::Upper1 && p.name != "Leg 1 upper"
                                                                 : p.bone == Bone::Abdomen && !p.emblems.empty();
                                              }),
                          "it is seen where it belongs");
        }
    }
    size_t spiders = 0;

    for (const Figure &look : w.presets()) {
        if (look.kind == BodyKind::Spider) {
            CAPTURE(look.name);
            Figure he = spider;

            take_look(he, look, {true, true, true});
            CHECK_FALSE(he == spider);
            spiders++;
        }
    }
    CHECK(spiders > 0);
}

TEST_CASE("a spider saved as a preset is still a spider's")
{
    const Scratch s;
    Wardrobe w;
    Figure spider;
    PoseSet poses;
    std::string err;

    REQUIRE_MESSAGE(load_figure("../../Resources/Figures/black_widow.toml", spider, poses, err), err);
    REQUIRE(w.load(s.dir.string(), err));
    REQUIRE_MESSAGE(w.save_preset(spider, "Mine", err), err);
    REQUIRE(w.presets().size() == 1);
    CHECK(w.presets()[0].kind == BodyKind::Spider);
    CHECK(worn_at(w.presets()[0], Place::OnBack));
}

TEST_CASE("fittings are drawn when he or what he tries has changed, and only then")
{
    const Scratch s;
    Document d;
    Fittings f;
    std::string err;
    std::atomic<int> put = 0;

    std::filesystem::create_directories(s.dir / "poses");
    REQUIRE(save_text(poses_toml(standing()), s.file("poses/test.toml"), err));
    REQUIRE(save_text(figure_toml(somebody()), s.file("a.toml"), err));
    REQUIRE_MESSAGE(d.open(s.file("a.toml"), err), err);
    const auto show = [&](const std::string &what) {
        put = 0;
        f.show(what, d, DX_UP, 3, [&put](size_t i, Figure &figure) {
            put++;
            figure.shape[(size_t)Shape::Size] = 60 + 20 * (double)i;
        });
        return put.load();
    };

    CHECK(show("size") == 3);
    CHECK(show("size") == 0);
    CHECK(f.at(2) == draw_figure(d.figure(), d.poses().stand, facing_yaw(DX_UP)));
    CHECK_FALSE(f.at(0) == f.at(2));
    CHECK(show("other") == 3);
    d.set_shape(Shape::Head, 150);
    CHECK(show("other") == 3);
    CHECK_MESSAGE(d.shape(Shape::Size) == 100, "he himself tries nothing on");
}
