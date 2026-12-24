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
double out_of_cloth(Hang hang, const Pose &pose)
{
    const Figure f = clothed(hang);
    const Surface s = figure_surface(f, pose);
    const double waist = place_bones(f.body, pose).bone(Bone::Hips, Side::Right).from.z;
    double most = -100;

    for (double z = waist - 1.25 * f.body.torso; z < waist - 4; z += 0.5) {
        for (int k = 0; k < 16; k++) {
            const double a = 2 * std::numbers::pi * k / 16;
            const Vec3 way{std::cos(a), std::sin(a), 0};

            most = std::max(most, reach_at(s, 0, z, way) - reach_at(s, 1, z, way));
        }
    }
    return most;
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
    take_look(f, look, true, false);
    CHECK(f.shape == look.shape);
    CHECK(f.worn == somebody().worn);
    CHECK(f.materials == somebody().materials);

    f = somebody();
    take_look(f, look, false, true);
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
    take_look(other, mine, true, true);
    CHECK(as_seen(other) == as_seen(f));
}

TEST_CASE("what is worn, hanging cloth and sliders are the same after they were written and read")
{
    Figure f = somebody(), back;
    std::string err;
    Figure robe = thing(Place::Top, "A \"long\" robe", {clothed(Hang::Closed).parts[2]},
                        {plain("wool", {1, 2, 3}), plain("linen", {4, 5, 6})});

    robe.worn[0].covers = {{"Trunk", 0}, {"Thigh", 1}, {"Shin", 1}, {"Foot", 0}};
    robe.worn[0].hides = {"Tail", "Belt"};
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
    CHECK(told("worn = [[\"tail\", \"X\", [], [], []]]\n") == "X: the place is unknown: tail");
    CHECK(told("worn = [[\"body\", \"X\", [], [], []]]\n") == "X: the place body is taken");
    CHECK(told("worn = [[\"hat\", \"X\", [], [], []], [\"hat\", \"Y\", [], [], []]]\n") == "Y: the place hat is taken");
    CHECK(told("worn = [[\"hat\", \"X\", [[\"gold\", \"Trunk\"]], [], []]]\n") == "X: there is no material gold");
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
    REQUIRE(w.pieces(Place::Hat).size() == 2);
    CHECK(w.pieces(Place::Hat)[0]->name == "Wide hat");
    CHECK(w.pieces(Place::Hat)[1]->name == "Zylinder");
    CHECK(w.pieces(Place::Beard).empty());
    file("wardrobe/broken.toml", "nonsense");
    CHECK_FALSE(w.load(s.dir.string(), err));
    CHECK(err.find("broken.toml") != std::string::npos);
    CHECK(w.pieces(Place::Hat).size() == 2);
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
        const std::vector<const Figure *> all = w.pieces((Place)place);

        CAPTURE(PLACE_NAMES[place]);
        CHECK_FALSE(all.empty());
        for (const Figure *look : all) {
            CAPTURE(look->name);
            REQUIRE(look->worn.size() == 1);
            CHECK(look->worn[0].name == look->name);
            for (const Cover &c : look->worn[0].covers) {
                CAPTURE(c.part);
                CHECK(std::ranges::any_of(f.parts,
                                          [&c](const Part &p) { return p.place == Place::Body && p.name == c.part; }));
            }
        }
    }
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
