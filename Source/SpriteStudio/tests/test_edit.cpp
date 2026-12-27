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

#include <array>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>

#include "draw/character_set.h"
#include "edit/character_files.h"
#include "edit/document.h"
#include "edit/pictures.h"
#include "edit/stage.h"
#include "figure/skeleton.h"
#include "figure/figure_text.h"
#include "figure/worn.h"

namespace {

/* a trunk with a belly on it, an arm, a leg, a head and a stick in the hand */
Figure whole_figure()
{
    Figure f = plain_figure({ball(Bone::Torso, Side::Middle, 20, 4), ball(Bone::Torso, Side::Middle, 90, 4),
                             ball(Bone::Hips, Side::Both, 0, 4), ball(Bone::Forearm, Side::Both, 50, 2),
                             ball(Bone::Shin, Side::Both, 50, 2), ball(Bone::Head, Side::Middle, 50, 3),
                             ball(Bone::Weapon, Side::Right, 50, 1), ball(Bone::Neck, Side::Middle, 50, 2)});

    f.parts[0].shift_front = 1;
    f.parts[2].shift_out = 2;
    f.parts[3].shift_out = 0.5;
    return f;
}
enum {
    BELLY,
    BREAST,
    HIPS,
    ARM,
    LEG,
    HEAD,
    STICK,
    NECK
};

Figure with(Shape slider, double percent)
{
    Figure f = whole_figure();

    f.shape[(size_t)slider] = percent;
    return shaped(f);
}

/* the parts a slider makes other than they were */
std::set<int> parts_changed(Shape slider)
{
    const Figure was = whole_figure(), is = with(slider, 120);
    std::set<int> out;

    for (size_t i = 0; i < was.parts.size(); i++) {
        if (is.parts[i] != was.parts[i]) {
            out.insert((int)i);
        }
    }
    return out;
}

std::set<std::string> lengths_changed(Shape slider)
{
    const Figure was = whole_figure(), is = with(slider, 120);
    std::set<std::string> out;

    for (const BodyMeasure &m : BODY_MEASURES) {
        if (is.body.*m.value != was.body.*m.value) {
            out.insert(m.name);
        }
    }
    return out;
}

std::string text_of(const std::string &path)
{
    std::ifstream in(path);
    std::stringstream out;

    out << in.rdbuf();
    return out.str();
}

/* a character in a folder of its own */
struct Folder {
    Scratch scratch;
    std::string path = scratch.file("test.toml"), poses = scratch.file("poses/test.toml"), err;
    Document d;

    Folder()
    {
        std::filesystem::create_directories(scratch.dir / "poses");
        std::ofstream(poses) << "# mine\n" + poses_toml(standing());
        std::ofstream(path) << figure_toml(whole_figure());
        REQUIRE_MESSAGE(d.open(path, err), err);
    }
};

} // namespace

TEST_CASE("with every slider at 100 a figure is what it was")
{
    CHECK(shaped(whole_figure()) == whole_figure());
}

TEST_CASE("each slider changes its own part of the body")
{
    using Parts = std::set<int>;
    using Lengths = std::set<std::string>;

    CHECK(parts_changed(Shape::Size) == Parts{BELLY, BREAST, HIPS, ARM, LEG, HEAD, STICK, NECK});
    CHECK(lengths_changed(Shape::Size).size() == std::size(BODY_MEASURES));
    CHECK(parts_changed(Shape::Build) == Parts{BELLY, BREAST, HIPS, ARM, LEG, NECK});
    CHECK(lengths_changed(Shape::Build) == Lengths{"shoulder", "hip"});
    CHECK(parts_changed(Shape::Head) == Parts{HEAD});
    CHECK(lengths_changed(Shape::Head) == Lengths{"head"});
    CHECK(parts_changed(Shape::Shoulders) == Parts{BREAST});
    CHECK(lengths_changed(Shape::Shoulders) == Lengths{"shoulder"});
    CHECK(parts_changed(Shape::Chest) == Parts{BREAST});
    CHECK(parts_changed(Shape::Belly) == Parts{BELLY, HIPS});
    CHECK(parts_changed(Shape::Hips) == Parts{BELLY, HIPS}); /* and the thighs, which he does not have here */
    CHECK(lengths_changed(Shape::Hips) == Lengths{"hip"});
    CHECK(parts_changed(Shape::ArmWidth) == Parts{ARM});
    CHECK(parts_changed(Shape::LegWidth) == Parts{LEG});
    CHECK(lengths_changed(Shape::Torso) == Lengths{"torso"});
    CHECK(lengths_changed(Shape::Arms) == Lengths{"upper_arm", "forearm"});
    CHECK(lengths_changed(Shape::Legs) == Lengths{"thigh", "shin"});
    CHECK(lengths_changed(Shape::Weapon) == Lengths{"weapon"});
    for (const Shape s : {Shape::Torso, Shape::Arms, Shape::Legs, Shape::Weapon}) {
        CHECK(parts_changed(s).empty());
    }
    for (const Shape s : {Shape::Chest, Shape::Belly, Shape::ArmWidth, Shape::LegWidth}) {
        CHECK(lengths_changed(s).empty());
    }
}

TEST_CASE("twice the size is twice everything, and twice the belly comes out twice as far")
{
    const Figure was = whole_figure(), large = with(Shape::Size, 200), fat = with(Shape::Belly, 200);

    CHECK(large.body.thigh == 2 * was.body.thigh);
    CHECK(large.parts[ARM].rings[0].wide == 2 * was.parts[ARM].rings[0].wide);
    CHECK(large.parts[BELLY].shift_front == 2 * was.parts[BELLY].shift_front);
    CHECK(large.parts[HEAD].round_end == 2 * was.parts[HEAD].round_end);
    CHECK(large.parts[ARM].shift_out == 2 * was.parts[ARM].shift_out);
    CHECK_MESSAGE(with(Shape::Hips, 150).parts[HIPS].shift_out == 1.5 * was.parts[HIPS].shift_out,
                  "what lies beside the middle goes apart with it");
    CHECK(large.parts[ARM].rings[0].at == was.parts[ARM].rings[0].at);

    /* the ring near 18 percent, counted from the bone: its own place in front of it and its width */
    const auto front = [](const Part &p) {
        return p.shift_front + p.rings[0].fore;
    };

    CHECK(front(fat.parts[BELLY]) == doctest::Approx(2 * front(was.parts[BELLY])).epsilon(0.01));
    CHECK(fat.parts[BELLY].rings[0].back == was.parts[BELLY].rings[0].back);
    CHECK(fat.parts[BREAST] == was.parts[BREAST]);
}

TEST_CASE("what hangs falls straight from his belly, and what does not hang follows him in below it")
{
    Part skirt = ball(Bone::Hips, Side::Middle, 0, 3), stiff, cape;

    skirt.rings = {{-130, 5, 3, 4}, {0, 5, 3, 4}};
    cape = stiff = skirt;
    skirt.hang = Hang::Closed;
    cape.place = Place::Back; /* the upper half of a cloak: it has to meet the lower one at the waist */
    cape.bone = Bone::Torso;
    cape.rings = {{0, 5, 3, 4}, {60, 5, 3, 4}, {90, 5, 3, 4}};
    Figure f = plain_figure({skirt, stiff, cape});

    f.shape[(size_t)Shape::Belly] = 200;
    const Figure fat = shaped(f);
    const double wide = 5 * std::sqrt(2);

    for (const Ring &r : fat.parts[0].rings) {
        CAPTURE(r.at);
        CHECK(r.wide == doctest::Approx(wide));
        CHECK(r.fore == doctest::Approx(6));
        CHECK(r.back == doctest::Approx(4));
    }
    CHECK(fat.parts[1].rings[0] == stiff.rings[0]);
    CHECK(fat.parts[1].rings[1].wide > 5);
    CHECK(fat.parts[1].rings[1].wide < wide);
    CHECK(fat.parts[2].rings[0].wide == doctest::Approx(wide));
    CHECK_MESSAGE(fat.parts[2].rings[2] == cape.rings[2], "over his shoulders it is as it was");
}

/* a stout man in a cuirass that ends below his waist, `apart` pixels from his trunk; what else he wears comes last */
Figure armoured(std::vector<Part> more = {})
{
    Part trunk = ball(Bone::Torso, Side::Middle, 0, 4), cuirass = trunk, thigh = ball(Bone::Thigh, Side::Both, 0, 2);

    trunk.rings = {{-10, 4, 3, 3}, {20, 4, 3, 3}, {60, 4, 3, 3}};
    cuirass.rings = {{-20, 5, 4, 5}, {20, 5, 4, 5}, {60, 5, 4, 5}};
    cuirass.place = Place::Top;
    cuirass.shift_front = 0.5;
    thigh.rings = {{0, 2, 2.5, 1.5}, {100, 2, 2, 2}};
    thigh.shift_out = 0.5;
    more.insert(more.begin(), {trunk, cuirass, thigh});
    Figure f = plain_figure(more);

    f.shape[(size_t)Shape::Belly] = 200;
    f.shape[(size_t)Shape::Hips] = 130;
    f.shape[(size_t)Shape::Build] = 120;
    return f;
}

TEST_CASE("the lower rim of an armour stands out over his legs as far as without a belly and broad hips")
{
    const Figure stout = armoured();
    const auto over_legs = [](const Figure &f) {
        const Part &rim = f.parts[1], &thigh = f.parts[2];

        return std::array{rim.rings[0].wide - f.body.hip - thigh.shift_out - thigh.rings[0].wide,
                          rim.shift_front + rim.rings[0].fore - thigh.shift_front - thigh.rings[0].fore,
                          rim.rings[0].back - rim.shift_front - thigh.rings[0].back + thigh.shift_front};
    };
    Figure slim = stout, belly = stout;

    slim.shape[(size_t)Shape::Belly] = slim.shape[(size_t)Shape::Hips] = 100;
    const Figure f = shaped(stout);
    const auto was = over_legs(shaped(slim)), is = over_legs(f);

    CHECK(is[0] == doctest::Approx(was[0]));
    CHECK(is[2] == doctest::Approx(was[2]));
    CHECK_MESSAGE(over_legs(shaped(slim)) != over_legs(stout), "a broad build is left alone: it is all of him");

    /* the belly alone, one so large that it is still there at the rim in front */
    belly.shape = AS_HE_IS;
    belly.shape[(size_t)Shape::Belly] = 300;
    CHECK(over_legs(shaped(belly))[1] == doctest::Approx(over_legs(stout)[1]));

    /* broad hips alone; and nothing is drawn out to where it was if he is slimmer */
    Figure hips = slim, lean = slim;

    hips.shape[(size_t)Shape::Hips] = 130;
    lean.shape[(size_t)Shape::Belly] = 50;
    CHECK(over_legs(shaped(hips))[0] == doctest::Approx(was[0]));
    CHECK(over_legs(shaped(lean))[0] < was[0] - 0.01);

    /* what ends higher up is not the rim, whatever comes first */
    Part coat = stout.parts[1];

    coat.rings = {{-5, 7, 6, 7}, {30, 7, 6, 7}};
    CHECK(over_legs(shaped(armoured({coat})))[0] == doctest::Approx(was[0]));

    /* it narrows little by little from his belly down, and stays around his trunk */
    Figure high = stout;

    high.parts[1].rings[0].at = 0;
    CHECK(f.parts[1].rings[1].wide > f.parts[1].rings[0].wide);
    CHECK(f.parts[1].rings[1].wide < shaped(high).parts[1].rings[1].wide);
    CHECK(f.parts[1].rings[2] == shaped(high).parts[1].rings[2]);
    CHECK(f.parts[0].rings[1].wide / 4 == doctest::Approx(f.parts[1].rings[1].wide / 5));
}

TEST_CASE("only an armour that ends below his waist is drawn in, and nothing that hangs")
{
    Part cape = ball(Bone::Hips, Side::Middle, 0, 5), upper = cape;

    cape.place = upper.place = Place::Back;
    cape.hang = Hang::Open;
    cape.rings = {{-120, 6, 1, 5}, {0, 6, 1, 5}};
    upper.bone = Bone::Torso;
    upper.rings = {{0, 6, 1, 5}, {90, 6, 1, 5}};
    const Figure with_cape = shaped(armoured({cape, upper}));
    Figure bare = armoured({cape, upper}), high = armoured(), slim = armoured();

    bare.parts.erase(bare.parts.begin() + 1); /* the same without the cuirass */
    CHECK(with_cape.parts[3] == shaped(bare).parts[2]);
    CHECK(with_cape.parts[4] == shaped(bare).parts[3]);
    CHECK(shaped(bare).parts[0].rings[0].wide > with_cape.parts[0].rings[0].wide);

    high.parts[1].rings[0].at = 0;
    CHECK(shaped(high).parts[0].rings[0] == shaped(bare).parts[0].rings[0]);

    /* legs that grow more than his trunk do not pull it out */
    slim.shape = AS_HE_IS;
    slim.shape[(size_t)Shape::LegWidth] = 180;
    CHECK(shaped(slim).parts[1] == slim.parts[1]);
}

TEST_CASE("broad hips have thighs that begin as broad, and knees as they were; a lizard's stay")
{
    Part thigh = ball(Bone::Thigh, Side::Both, 0, 2);

    thigh.rings = {{0, 2, 3, 4}, {50, 2, 3, 4}, {100, 2, 3, 4}};
    Figure f = plain_figure({thigh});

    f.shape[(size_t)Shape::Hips] = 150;
    const Part broad = shaped(f).parts[0];

    CHECK(broad.rings[0] == Ring{0, 3, 3, 6}); /* not in front, where they would go through what he wears */
    CHECK(broad.rings[1].wide > 2);
    CHECK(broad.rings[1].wide < 3);
    CHECK(broad.rings[2] == thigh.rings[2]);
    f.kind = BodyKind::Lizard;
    CHECK(shaped(f).parts[0] == thigh);
}

TEST_CASE("a tail gives way to a body that grows, so that its tip stays where it was")
{
    Part trunk = ball(Bone::Torso, Side::Middle, 50, 5), root = ball(Bone::Hips, Side::Middle, -20, 2),
         tip = ball(Bone::Hips, Side::Middle, -100, 1);

    root.place = tip.place = Place::Tail;
    root.shift_front = -2;
    tip.shift_front = -18;
    Figure f = plain_figure({trunk, root, tip});

    for (const Shape slider : {Shape::Build, Shape::Hips, Shape::Belly, Shape::Size}) {
        CAPTURE(SHAPE_SLIDERS[(size_t)slider].name);
        f.shape = AS_HE_IS;
        f.shape[(size_t)slider] = 130;
        const Figure big = shaped(f);

        CHECK(big.parts[2].shift_front == doctest::Approx(-18));
        CHECK(big.parts[1].shift_front <= -2); /* the root goes out with the body, never in */
    }
    f.shape = AS_HE_IS;
    f.shape[(size_t)Shape::Build] = 130;
    CHECK(shaped(f).parts[1].shift_front == doctest::Approx(-2.6));
    /* neither the belly nor the seat takes hold of it */
    f.shape = AS_HE_IS;
    f.shape[(size_t)Shape::Belly] = 200;
    f.shape[(size_t)Shape::Hips] = 150;
    CHECK(shaped(f).parts[1].rings == root.rings);
    /* a smaller one has a smaller tail */
    f.shape = AS_HE_IS;
    f.shape[(size_t)Shape::Size] = 70;
    CHECK(shaped(f).parts[2].shift_front == doctest::Approx(-12.6));
    /* and it keeps its height over the ground: with the legs, not with the upper body */
    f.shape = AS_HE_IS;
    f.shape[(size_t)Shape::Torso] = 125;
    CHECK(shaped(f).parts[2].rings[0].at == doctest::Approx(tip.rings[0].at / 1.25));
    f.shape = AS_HE_IS;
    f.shape[(size_t)Shape::Legs] = 120;
    CHECK(shaped(f).parts[2].rings[0].at == doctest::Approx(tip.rings[0].at * 1.2));
}

TEST_CASE("a part that ends behind its bone does not jump at the first touch of a slider")
{
    Figure f = whole_figure();

    f.parts[BREAST].rings[0].fore = -2;
    f.shape[(size_t)Shape::Chest] = 101;
    CHECK(shaped(f).parts[BREAST].rings[0].fore == doctest::Approx(-2).epsilon(0.02));
}

TEST_CASE("whatever the sliders say can be written to a file and read again")
{
    for (const bool most : {false, true}) {
        ShapeValues v;
        Figure read;
        std::string err;

        for (size_t i = 0; i < v.size(); i++) {
            v[i] = most ? SHAPE_SLIDERS[i].most : SHAPE_SLIDERS[i].least;
        }
        Figure big = whole_figure();

        big.body.torso = 55;
        big.parts[BREAST].rings[1].wide = 55;
        big.parts[BREAST].rings[1].fore = -55;
        big.parts[BREAST].rings[1].back = 56;
        big.parts[HEAD].shift_front = -55;
        big.parts[HEAD].round_end = 55;
        big.parts[HIPS].shift_out = 55;
        big.shape = v;
        const Figure f = shaped(big);

        CHECK_MESSAGE(figure_from_toml(figure_toml(f), read, err), err);
        CHECK(f.parts.size() == big.parts.size());
        CHECK(f.materials == big.materials);
    }
}

TEST_CASE("whatever the sliders say of a spider can be written to a file and read again")
{
    ShapeValues v;
    Figure big = plain_figure({ball(Bone::Hips, Side::Middle, 50, 55), ball(Bone::Lower2, Side::Both, 50, 55)}), read;
    std::string err;

    big.kind = BodyKind::Spider;
    for (const SpiderMeasure &m : SPIDER_MEASURES) {
        big.spider.*m.value = m.most - 5;
    }
    REQUIRE_MESSAGE(figure_from_toml(figure_toml(big), read, err), err);
    for (size_t i = 0; i < v.size(); i++) {
        v[i] = SHAPE_SLIDERS[i].most;
    }
    big.shape = v;
    const Figure f = shaped(big);

    CHECK_MESSAGE(figure_from_toml(figure_toml(f), read, err), err);
    CHECK(f.spider.foot_out1 == LONGEST);
    CHECK(f.spider.angle1 == big.spider.angle1);
}

TEST_CASE("a change can be undone and done again, a dragged slider as one step")
{
    Folder f;
    Document &d = f.d;
    const Figure was = d.figure();

    CHECK_FALSE(d.can_undo());
    CHECK_FALSE(d.dirty());
    d.set_shape(Shape::Build, 110);
    d.set_shape(Shape::Build, 125);
    d.set_shape(Shape::Build, 140);
    d.settle();
    d.set_shape(Shape::Build, 150);
    d.set_shape(Shape::Head, 120); /* another slider is another step, let go or not */
    CHECK(d.dirty());
    d.undo();
    CHECK(d.shape(Shape::Head) == 100);
    CHECK(d.shape(Shape::Build) == 150);
    d.undo();
    CHECK(d.shape(Shape::Build) == 140);
    d.undo();
    CHECK(d.shape(Shape::Build) == 100);
    CHECK(d.figure() == was);
    CHECK_FALSE(d.can_undo());
    CHECK_FALSE(d.dirty());
    d.undo();
    d.redo();
    CHECK(d.shape(Shape::Build) == 140);
    CHECK(shaped(d.figure()) == with(Shape::Build, 140));
    d.set_shape(Shape::Legs, 90); /* what was undone is gone */
    CHECK_FALSE(d.can_redo());
    d.redo();
    CHECK(d.shape(Shape::Legs) == 90);
    d.set_shape(Shape::Legs, 90);
    d.undo();
    CHECK_MESSAGE(d.shape(Shape::Legs) == 100, "nothing changed was no step");
}

TEST_CASE("colours change with the sliders where they are, and all sliders go back at once")
{
    Folder f;
    Document &d = f.d;
    Material blue = d.figure().materials[1];

    blue.colour = {0, 0, 200};
    d.set_shape(Shape::Size, 80);
    d.set_shape(Shape::Head, 120);
    d.set_material(1, blue);
    CHECK(d.figure().materials[1] == blue);
    CHECK(d.figure().materials[0] == whole_figure().materials[0]);
    d.reset_shape();
    CHECK(d.shape(Shape::Size) == 100);
    CHECK(d.shape(Shape::Head) == 100);
    CHECK(d.figure().body == whole_figure().body);
    CHECK(d.figure().materials[1] == blue);
    d.undo();
    CHECK(d.shape(Shape::Size) == 80);
    CHECK(d.shape(Shape::Head) == 120);
}

TEST_CASE("putting something on and taking a whole look are a step each")
{
    Folder f;
    Document &d = f.d;
    Figure look = plain_figure({ball(Bone::Head, Side::Middle, 100, 4)});

    look.parts[0].place = Place::Hat;
    look.worn = {{Place::Hat, "Hat", {}, {}}};
    look.shape[(size_t)Shape::Belly] = 150;
    d.wear(look, Place::Hat);
    CHECK(worn_at(d.figure(), Place::Hat));
    CHECK(d.shape(Shape::Belly) == 100);
    d.wear(look, Place::Hat); /* he has it on already */
    d.take(look, {.clothes = false});
    CHECK(d.shape(Shape::Belly) == 150);
    d.undo();
    CHECK(d.shape(Shape::Belly) == 100);
    CHECK(worn_at(d.figure(), Place::Hat));
    d.undo();
    CHECK_FALSE(worn_at(d.figure(), Place::Hat));
    CHECK_FALSE(d.can_undo());
}

TEST_CASE("tearing what he wears is one step, however long the slider is dragged")
{
    Folder f;
    Document &d = f.d;
    Figure look = plain_figure({ball(Bone::Head, Side::Middle, 100, 4)});

    look.parts[0].place = Place::Hat;
    look.worn = {{Place::Hat, "Hat", {}, {}}};
    d.wear(look, Place::Hat);
    d.tear(Place::Hat, 20);
    d.tear(Place::Hat, 45);
    CHECK(worn_at(d.figure(), Place::Hat)->torn == 45);
    d.undo();
    CHECK(worn_at(d.figure(), Place::Hat)->torn == 0);
}

TEST_CASE("an emblem is moved in one step, and only the one that is meant")
{
    Folder f;
    Document &d = f.d;
    Figure look = plain_figure({});
    Drawing to;

    look.worn = {{Place::OnChest, "Star"}};
    look.worn[0].drawing.materials = {1};
    look.worn[0].drawing.rows = {"1"};
    d.wear(look, Place::OnChest);
    d.wear(look, Place::OnBack);
    for (const double way : {1., 2.}) {
        to.wide = 10 * way;
        to.up = way;
        to.aside = -way;
        d.move_emblem(Place::OnBack, to);
    }
    const Drawing moved = worn_at(d.figure(), Place::OnBack)->drawing;

    CHECK(moved.wide == 20);
    CHECK(moved.up == 2);
    CHECK(moved.aside == -2);
    CHECK_MESSAGE(moved.rows == look.worn[0].drawing.rows, "its picture stays");
    CHECK(worn_at(d.figure(), Place::OnChest)->drawing.wide == 8);
    d.undo();
    CHECK(worn_at(d.figure(), Place::OnBack)->drawing.wide == 8);
}

TEST_CASE("every change has another number, looking has not")
{
    Folder f;
    std::set<unsigned> seen = {f.d.revision()};

    f.d.set_shape(Shape::Size, 90);
    CHECK(seen.insert(f.d.revision()).second);
    f.d.set_shape(Shape::Size, 90);
    CHECK(seen.contains(f.d.revision()));
    f.d.undo();
    CHECK(seen.insert(f.d.revision()).second);
    f.d.redo();
    CHECK(seen.insert(f.d.revision()).second);
}

TEST_CASE("a character is saved as it looks, and the poses others share are not touched")
{
    Folder f;
    const std::string poses = text_of(f.poses);

    f.d.set_shape(Shape::Build, 150);
    REQUIRE_MESSAGE(f.d.save(f.err), f.err);
    CHECK_FALSE(f.d.dirty());
    CHECK(f.d.shape(Shape::Build) == 150);
    CHECK(text_of(f.path) == figure_toml(f.d.figure()));
    CHECK(text_of(f.poses) == poses);

    /* opened again that is how it is */
    Document again;

    REQUIRE(again.open(f.path, f.err));
    CHECK_MESSAGE(again.shape(Shape::Build) == 150, "the sliders are where they were left");
    CHECK(again.figure() == f.d.figure());

    /* the same slider moved on is another change, and what is opened again is as in its file */
    f.d.set_shape(Shape::Build, 160);
    CHECK(f.d.dirty());
    REQUIRE(f.d.open(f.path, f.err));
    CHECK_FALSE(f.d.dirty());
    CHECK_FALSE(f.d.can_undo());
    f.d.set_shape(Shape::Build, 120);
    REQUIRE(f.d.save(f.err));

    /* away from what is in the file by the way back, by the way on, and by another way */
    f.d.undo();
    CHECK(f.d.dirty());
    f.d.redo();
    CHECK_FALSE(f.d.dirty());
    f.d.undo();
    f.d.set_shape(Shape::Head, 110);
    CHECK(f.d.dirty());
    f.d.undo();
    CHECK(f.d.dirty());
    f.d.set_shape(Shape::Head, 120);
    CHECK_MESSAGE(f.d.dirty(), "as many steps as when it was saved, but others");
}

TEST_CASE("a new character begins as the open one looks and gets a file of its own")
{
    Folder f;
    const std::string was = text_of(f.path);

    f.d.set_shape(Shape::Size, 80);
    CHECK_FALSE(f.d.save_as(" ?! ", f.err));
    CHECK(f.err.find("letter") != std::string::npos);
    CHECK_FALSE(f.d.save_as("Test", f.err));
    CHECK(f.err.find("already") != std::string::npos);
    CHECK(f.d.path() == f.path);
    REQUIRE_MESSAGE(f.d.save_as("Old Dwarf (2)", f.err), f.err);
    CHECK(f.d.path() == f.scratch.file("old_dwarf_2.toml"));
    CHECK(f.d.figure().name == "Old Dwarf (2)");
    CHECK_FALSE(f.d.dirty());
    CHECK(text_of(f.path) == was);
    CHECK(text_of(f.d.path()) == figure_toml(f.d.figure()));
    f.d.undo();
    CHECK(f.d.figure().name == "Old Dwarf (2)");
}

TEST_CASE("what can't be opened leaves the open character alone")
{
    Folder f;

    f.d.set_shape(Shape::Size, 80);
    CHECK_FALSE(f.d.open(f.scratch.file("nobody.toml"), f.err));
    CHECK_FALSE(f.err.empty());
    CHECK(f.d.path() == f.path);
    CHECK(f.d.shape(Shape::Size) == 80);
    CHECK(f.d.can_undo());
}

TEST_CASE("the characters in a folder are found by path, each with its own picture, without what is no character")
{
    Scratch s;
    const auto add = [&s](const std::string &file, double radius) {
        Figure f = plain_figure({ball(Bone::Torso, Side::Middle, 50, radius)});

        std::ofstream(s.file(file)) << figure_toml(f);
        return draw_figure(f, {}, facing_yaw(DX_UP));
    };

    CHECK(characters_in(s.file("nowhere")).empty());
    std::filesystem::create_directories(s.dir / "poses");
    std::ofstream(s.file("poses/test.toml")) << poses_toml(standing());
    const Picture stout = add("stout.toml", 9), slim = add("slim.toml", 4);

    std::ofstream(s.file("broken.toml")) << "name = ";
    std::ofstream(s.file("notes.txt")) << "not one of them";
    const std::vector<CharacterFile> found = characters_in(s.dir.string());

    REQUIRE(found.size() == 2);
    CHECK(found[0].path == s.file("slim.toml"));
    CHECK(found[0].picture == slim);
    CHECK(found[1].path == s.file("stout.toml"));
    CHECK(found[1].picture == stout);
}

TEST_CASE("the stage shows the pictures of the motion asked for, from the side asked for")
{
    std::map<int, SetPicture> all;

    for (const SetPicture &p : set_pictures(PoseSet::still({}))) {
        all.emplace(p.offset, p);
    }
    const std::map<std::string, std::string> motions = {{"Stand", "stand"},     {"Walk", "walk"},
                                                        {"Turn round", "turn"}, {"Attack", "attack"},
                                                        {"Pick up", "pick_up"}, {"Attack around", "attack_around"},
                                                        {"Bow", "bow"},         {"Other attack", "attack_other"},
                                                        {"Wave", "wave"},       {"Give", "give"},
                                                        {"Use skill", "skill"}};

    for (int motion = 0; motion < STAGE_IN_CHAINS; motion++) {
        const std::string name = STAGE_MOTIONS[motion].name;

        CAPTURE(name);
        for (const int way : STAGE_FACINGS) {
            const std::vector<int> pictures = motion_pictures(motion, way);

            CHECK(pictures.size() == (name == "Stand" ? 1 : name == "Turn round" ? 32 : 8));
            for (const int p : pictures) {
                REQUIRE(all.contains(p));
                CHECK(all.at(p).motion == motions.at(name));
            }
            if (has_facing(motion, way)) {
                CHECK(all.at(pictures[0]).yaw == facing_yaw(way));
            } else {
                /* at most an eighth beside it */
                CHECK(std::abs(std::remainder(all.at(pictures[0]).yaw - facing_yaw(way), 360)) == 45);
            }
        }
    }
    CHECK(has_facing(1, DX_LEFTUP));
    CHECK_FALSE(has_facing(3, DX_LEFTUP));
    CHECK(has_facing(3, DX_LEFT));
}

TEST_CASE("turning round goes one way and ends where it began")
{
    std::map<int, double> yaw;
    double gone = 0;

    for (const SetPicture &p : set_pictures(PoseSet::still({}))) {
        yaw[p.offset] = p.yaw;
    }
    const std::vector<int> round = motion_pictures(2, DX_UP);

    CHECK(yaw[round[0]] == facing_yaw(DX_UP));
    for (size_t i = 0; i < round.size(); i++) {
        const double step = std::remainder(yaw[round[(i + 1) % round.size()]] - yaw[round[i]], 360);

        CHECK(std::abs(step) > 5);
        CHECK(std::abs(step) < 20);
        gone += step;
    }
    CHECK(std::abs(gone) == doctest::Approx(360));
}

TEST_CASE("the stage plays, stops and goes picture by picture")
{
    Stage s;

    s.motion = 1;
    s.facing = DX_UP;
    const std::vector<int> walk = motion_pictures(1, DX_UP);

    CHECK(s.picture() == walk[0]);
    s.pass(2.5 / Stage::PICTURES_A_SECOND);
    CHECK(s.picture() == walk[2]);
    CHECK(s.picture(DX_DOWN) == motion_pictures(1, DX_DOWN)[2]);
    s.speed = 2;
    s.pass(3.0 / Stage::PICTURES_A_SECOND);
    CHECK_MESSAGE(s.picture() == walk[0], "8.5: round again");
    s.step(-1);
    CHECK_FALSE(s.playing);
    CHECK(s.picture() == walk[7]);
    s.pass(1);
    CHECK(s.picture() == walk[7]);
    s.step(1);
    s.step(1);
    CHECK(s.picture() == walk[1]);
    for (int i = 0; i < 10; i++) {
        s.step(-1);
    }
    CHECK_MESSAGE(s.picture() == walk[7], "before the first picture ever shown");
}

TEST_CASE("the pictures follow the character")
{
    Folder f;
    Pictures p;
    const auto drawn = [&](int facing) {
        return draw_figure(f.d.figure(), f.d.poses().stand, facing_yaw(facing));
    };

    p.follow(f.d);
    CHECK(p.at(0) == drawn(DX_UP));
    p.want({8, 16, 8, 1023});
    CHECK(p.at(8) == drawn(DX_DOWN));
    const Picture before = p.at(0);

    f.d.set_shape(Shape::Size, 60);
    CHECK_MESSAGE(p.at(0) == before, "not before it is told");
    p.follow(f.d);
    CHECK_FALSE(p.at(0) == before);
    CHECK(p.at(0) == drawn(DX_UP));
}

TEST_CASE("the window shows a motion as the whole set has it, its arms going along with each other")
{
    const Scratch scratch;
    Document d;
    Pictures p;
    std::string err;
    std::vector<Part> parts = {ball(Bone::Hips, Side::Middle, 0, 1)};
    PoseSet poses = standing();

    parts[0].rings = {{-100, 8, 8, 8}, {100, 8, 8, 8}}; /* in the way of a hand */
    for (const Bone b : {Bone::UpperArm, Bone::Forearm, Bone::Hand}) {
        parts.push_back(ball(b, Side::Both, 0, 1, 1));
        parts.back().rings = {{0, 1, 1, 1}, {100, 1, 1, 1}};
    }
    for (size_t i = 0; i < poses.walk.size(); i++) {
        poses.walk[i].left_arm_out = i % 2 ? 40 : 0;
    }
    std::filesystem::create_directories(scratch.dir / "poses");
    REQUIRE(save_text(poses_toml(poses), scratch.file("poses/test.toml"), err));
    REQUIRE(save_text(figure_toml(plain_figure(parts)), scratch.file("wide.toml"), err));
    REQUIRE_MESSAGE(d.open(scratch.file("wide.toml"), err), err);
    p.follow(d);
    const PictureSet all = draw_set(d.figure(), d.poses());
    int alone = 0;

    for (int i = 64; i < 72; i++) {
        CHECK(p.at(i) == all.at(i));
        alone += p.at(i) == draw_figure(d.figure(), d.poses().walk[(size_t)i - 64], facing_yaw(DX_UP));
    }
    CHECK(alone < 8);
}

TEST_CASE("a spider's sliders change its own parts, and a person's do nothing to it")
{
    Figure spider = plain_figure({ball(Bone::Head, Side::Middle, 50, 2), ball(Bone::Abdomen, Side::Middle, 50, 2)});

    spider.kind = BodyKind::Spider;

    const auto moved = [&spider](Shape s, double percent) {
        Figure f = spider;

        f.shape[(size_t)s] = percent;
        return shaped(f);
    };
    const Figure head = moved(Shape::Head, 150), rear = moved(Shape::Abdomen, 200), legs = moved(Shape::Legs, 120);

    CHECK(head.parts[0].rings[0].wide == doctest::Approx(3));
    CHECK(head.parts[1].rings[0].wide == doctest::Approx(2));
    CHECK(rear.parts[0].rings[0].wide == doctest::Approx(2));
    CHECK(rear.parts[1].rings[0].wide == doctest::Approx(4));
    CHECK(rear.spider.abdomen == doctest::Approx(2 * spider.spider.abdomen));
    CHECK(legs.spider.foot_out1 == doctest::Approx(1.2 * spider.spider.foot_out1));
    CHECK(legs.spider.angle1 == spider.spider.angle1);
    for (const SpiderMeasure &m : SPIDER_MEASURES) { /* all of what a leg goes out and up by, nothing else */
        const std::string name = m.name;
        const bool of_length = name.find("knee") != std::string::npos || name.find("foot") != std::string::npos;

        INFO(name);
        CHECK(legs.spider.*m.value == doctest::Approx((of_length ? 1.2 : 1) * spider.spider.*m.value));
    }
    CHECK(legs.parts == spider.parts);
    CHECK(moved(Shape::LegWidth, 150).spider == spider.spider);
    CHECK(moved(Shape::LegWidth, 150).parts == spider.parts); /* (it has no leg here) */
    CHECK(moved(Shape::Belly, 200).parts == spider.parts);
    CHECK(moved(Shape::Belly, 200).spider == spider.spider);

    /* the middle grows with the places of the legs and the head on it */
    spider.parts = {ball(Bone::Hips, Side::Middle, 50, 2), ball(Bone::Upper1, Side::Both, 50, 2),
                    ball(Bone::Lower4, Side::Both, 50, 2), ball(Bone::Spit, Side::Middle, 50, 2)};
    const auto widths = [&moved](Shape s) {
        std::vector<int> all;

        for (const Part &p : moved(s, 150).parts) {
            all.push_back((int)std::lround(10 * p.rings[0].wide));
        }
        return all;
    };
    CHECK(widths(Shape::Body) == std::vector<int>{30, 20, 20, 20});
    CHECK(widths(Shape::LegWidth) == std::vector<int>{20, 30, 30, 20});
    CHECK(widths(Shape::Size) == std::vector<int>{30, 30, 30, 30});
    const SpiderBody wide = moved(Shape::Body, 150).spider;
    CHECK(wide.trunk == doctest::Approx(1.5));
    CHECK(wide.front == doctest::Approx(1.5 * spider.spider.front));
    CHECK(wide.leg_root == doctest::Approx(1.5 * spider.spider.leg_root));
    CHECK(wide.foot_out1 == spider.spider.foot_out1);
    CHECK(moved(Shape::Head, 150).spider.head == doctest::Approx(1.5));

    /* half as large: every point of it is half as far from the floor under it */
    const Figure small = moved(Shape::Size, 50);
    const Vec3 full = place_spider(spider.spider, {}).bone(Bone::Lower2, Side::Left).point(100);
    const Vec3 half = place_spider(small.spider, {}).bone(Bone::Lower2, Side::Left).point(100);

    CHECK(half.x == doctest::Approx(full.x / 2));
    CHECK(half.y == doctest::Approx(full.y / 2));
    CHECK(half.z == doctest::Approx(full.z));
}
