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

#include <fstream>
#include <memory>

#include "Common/sprite_numbers.h"
#include "Common/tests/sprite_folder.h"
#include "Common/tests/ui_screen.h"
#include "app/window.h"
#include "figure/figure_text.h"
#include "figure/worn.h"
#include "fit/compare.h"

namespace {

/* the program on a screen that isn't there, with two characters in its folder and one of the game's */
struct Program {
    Scratch scratch;
    std::unique_ptr<Window> window; /* it reads the wardrobe as it begins */
    std::string err;
    Picture guard;      /* the game's one character */
    double seconds = 0; /* that go by from one picture of the screen to the next */
    std::unique_ptr<UiScreen> screen;

    Program()
    {
        std::filesystem::create_directories(scratch.dir / "poses");
        std::filesystem::create_directories(scratch.dir / "graphics");
        std::ofstream(scratch.file("poses/test.toml")) << poses_toml(standing());
        for (const char *name : {"One", "Two"}) {
            Figure f = plain_figure({ball(Bone::Torso, Side::Middle, 50, 5), ball(Bone::Shin, Side::Both, 100, 3, 1)});

            f.name = name;
            std::ofstream(scratch.file(file_name(name) + ".toml")) << figure_toml(f);
            guard = draw_figure(f, {}, 0);
        }
        REQUIRE(save_png(guard, new_sprite(scratch.dir / "graphics", 2000, "characters/guard/stand/up"), err));
        std::ofstream(scratch.file("graphics/characters/guard/guard.toml")) << "title = \"Guard\"\n";
        for (const char *dir : {"wardrobe", "presets"}) {
            Figure look = plain_figure({ball(Bone::Weapon, Side::Right, 50, 2)});

            look.name = dir == std::string("presets") ? "Janitor" : "Broom";
            look.parts[0].place = Place::Weapon;
            look.worn = {{Place::Weapon, "Broom", {}, {}}};
            look.shape[(size_t)Shape::Belly] = 150;
            std::filesystem::create_directories(scratch.dir / dir);
            std::ofstream(scratch.dir / dir / "broom.toml") << look_toml(look);
        }
        Figure bones = plain_figure({ball(Bone::Shin, Side::Both, 50, 1)}), rot;

        bones.parts[0].place = Place::RightLeg;
        bones.name = "Bare leg";
        bones.worn = {{Place::RightLeg, "Bare leg", {}, {}}};
        rot = bones;
        rot.name = "Rotting leg";
        rot.worn = {{Place::RightLeg, "Rotting leg", {{"Shin", 0}}, {}, 40}};
        std::ofstream(scratch.file("wardrobe/bones.toml")) << look_toml(bones);
        std::ofstream(scratch.file("wardrobe/rot.toml")) << look_toml(rot);
        Figure star = plain_figure({});

        star.name = "Star";
        star.worn = {{Place::OnChest, "Star"}};
        star.worn[0].drawing.materials = {1};
        star.worn[0].drawing.rows = {"1"};
        std::ofstream(scratch.file("wardrobe/star.toml")) << look_toml(star);
        begin();
    }
    /* started with One; anew if there are more things in its folder */
    void begin()
    {
        screen.reset();
        window = std::make_unique<Window>(nullptr, scratch.dir.string(), scratch.file("graphics"));
        REQUIRE_MESSAGE(window->open(scratch.file("one.toml"), err), err);
        screen = std::make_unique<UiScreen>(UiScreen::WHOLE, [this] { window->frame(seconds); }, 1400.f, 900.f);
    }
    /* the mark of a slider, dragged from the middle by so many pixels */
    void drag(const std::string &slider, float by)
    {
        /* place_of is 20 pixels from its left end */
        const ImVec2 name = screen->place_of("##" + slider + " slider");

        screen->move_to(name.x + 58, name.y);
        screen->hold(true);
        screen->move_to(name.x + 58 + by / 2, name.y);
        screen->move_to(name.x + 58 + by, name.y);
        screen->hold(false);
        screen->frame();
    }
    /* a list has no words of its own: it is found by how many rows it is above the numbers */
    void open_list(int rows_up)
    {
        const ImVec2 numbers = screen->place_of("Advanced");

        screen->move_to(numbers.x + 60, numbers.y - 23.0 * rows_up);
        screen->hold(true);
        screen->hold(false);
        wait();
    }
    void make_metal()
    {
        open_list(2);
        screen->click("Metal");
    }
    /* a question is in its place in the second picture after it was asked for */
    void wait()
    {
        screen->frame();
        screen->frame();
    }
    void menu(const std::string &name, const std::string &item)
    {
        screen->click(name);
        screen->click(item);
        wait();
    }
};

} // namespace

TEST_CASE("the window: a motion is chosen by its button, a side by its picture")
{
    Program p;

    p.screen->click("Bow");
    CHECK(std::string(STAGE_MOTIONS[p.window->stage.motion].name) == "Bow");
    CHECK_MESSAGE(!p.screen->has("way " + std::to_string(DX_LEFTUP)), "an action has four sides");
    p.screen->click("way " + std::to_string(DX_RIGHT));
    CHECK(p.window->stage.facing == DX_RIGHT);
    p.screen->click("Stand");
    p.screen->click("way " + std::to_string(DX_LEFTUP));
    CHECK(p.window->stage.facing == DX_LEFTUP);
    p.screen->click("Pause");
    CHECK_FALSE(p.window->stage.playing);
    p.screen->press(ImGuiKey_Space);
    CHECK(p.window->stage.playing);
    p.screen->press(ImGuiKey_RightArrow);
    CHECK_FALSE(p.window->stage.playing);
    p.screen->click("Play");
    CHECK(p.window->stage.playing);
}

TEST_CASE("the window: he moves as time goes by")
{
    Program p;

    p.screen->click("Walk");
    const int first = p.window->stage.picture();

    p.screen->frame();
    CHECK(p.window->stage.picture() == first);
    p.seconds = 1.0 / Stage::PICTURES_A_SECOND;
    p.screen->frame();
    CHECK(p.window->stage.picture() != first);
}

TEST_CASE("the window: keys typed into a field are not the window's")
{
    Program p;

    p.screen->hold_key(ImGuiMod_Ctrl, true);
    p.screen->click("##speed");
    p.screen->hold_key(ImGuiMod_Ctrl, false);
    p.screen->press(ImGuiKey_Space);
    CHECK(p.window->stage.playing);
    p.screen->press(ImGuiKey_Escape);
    p.screen->press(ImGuiKey_Space);
    CHECK_FALSE(p.window->stage.playing);
}

TEST_CASE("the window: a slider changes the character, and undo takes the whole drag back")
{
    Program p;
    Document &d = p.window->document;

    p.drag("Build", 40);
    const double build = d.shape(Shape::Build);

    CHECK(build > 120);
    CHECK(build < 180);
    CHECK(p.screen->shows("(unsaved)"));
    p.drag("Build", -20);
    CHECK(d.shape(Shape::Build) < 100);
    p.menu("Edit", "Undo");
    CHECK_MESSAGE(d.shape(Shape::Build) == build, "let go and dragged again is another step");
    p.drag("Leg length", -30);
    CHECK(d.shape(Shape::Legs) < 90);
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);
    CHECK(d.shape(Shape::Legs) == 100);
    CHECK(d.shape(Shape::Build) == build);
    p.menu("Edit", "Undo");
    CHECK(d.shape(Shape::Build) == 100);
    CHECK_FALSE(d.can_undo());
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_Y);
    CHECK(d.shape(Shape::Build) == build);
    p.screen->click("x");
    CHECK(d.shape(Shape::Build) == 100);
}

TEST_CASE("the window: a colour says what it is on, and a surface is chosen by its name")
{
    Program p;

    CHECK(p.screen->shows("Body"));
    CHECK_FALSE_MESSAGE(p.screen->shows("Surface"), "only when it is asked for");
    p.screen->click("green");
    p.wait();
    p.make_metal();
    const Material &m = p.window->document.figure().materials[1];

    CHECK(m.name == "green");
    CHECK(m.shine > 50);
    CHECK(m.colour == Colour{0, 200, 0});
    CHECK(p.window->document.figure().materials[0].shine == 0);

    p.open_list(1);
    p.screen->click("Spots");
    p.wait();
    const Material &marked = p.window->document.figure().materials[1];

    CHECK(marked.pattern == Pattern::Spots);
    CHECK(marked.marked > 0); /* so that it shows at once */
    CHECK(p.screen->has("Strength"));
}

TEST_CASE("the window: saving, a new character, and opening another")
{
    Program p;
    Document &d = p.window->document;

    p.drag("Head", 30);
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_S);
    CHECK_FALSE(d.dirty());
    p.menu("File", "Save as new character...");
    p.screen->type("Name", "Two");
    CHECK(p.screen->shows("already"));
    p.screen->type("Name", "Three");
    CHECK(d.figure().name == "Three");
    CHECK(std::filesystem::exists(p.scratch.file("three.toml")));
    CHECK_FALSE(p.screen->has("Create"));

    p.menu("File", "Open...");
    p.screen->click(p.scratch.file("two.toml"));
    CHECK(d.figure().name == "Two");
}

TEST_CASE("the window: nothing is lost without a question")
{
    Program p;
    Document &d = p.window->document;

    p.drag("Head", 30);
    p.window->quit();
    p.wait();
    CHECK(p.window->running);
    p.screen->click("Cancel");
    CHECK(p.window->running);
    CHECK(d.dirty());

    p.menu("File", "Open...");
    p.screen->click(p.scratch.file("two.toml"));
    CHECK(d.figure().name == "One");
    p.wait();
    p.screen->click("Discard");
    CHECK(d.figure().name == "Two");
    CHECK_FALSE(d.dirty());

    p.drag("Head", 30);
    p.menu("File", "Quit");
    p.screen->click("Save");
    CHECK_FALSE(p.window->running);
    CHECK_FALSE(d.dirty());
}

TEST_CASE("the window: the question about changes says why they can't be saved, and goes on asking")
{
    Program p;
    const std::string file = p.scratch.file("one.toml");
    const std::string in_question = "to One?\nCannot write " + file; /* the bar at the top says it too */

    p.drag("Head", 30);
    std::filesystem::remove(file);
    std::filesystem::create_directory(file); /* nothing can be written there */
    p.window->quit();
    p.wait();
    CHECK_FALSE(p.screen->shows(file));
    p.screen->click("Save");
    p.wait();
    CHECK(p.window->running);
    CHECK(p.screen->shows(in_question));
    p.screen->click("Cancel");
    p.wait();
    p.window->quit();
    p.wait();
    CHECK_FALSE_MESSAGE(p.screen->shows(in_question), "it is asked anew");
}

TEST_CASE("the window: with nothing changed it closes at once")
{
    Program p;

    p.window->quit();
    CHECK_FALSE(p.window->running);
}

TEST_CASE("the window: a character of the game stands beside ours")
{
    Program p;

    CHECK_FALSE(p.screen->shows("Picture 2000"));
    CHECK_FALSE(p.window->compare_with(3024, p.err));
    REQUIRE_MESSAGE(p.window->compare_with(2000, p.err), p.err);
    p.screen->frame();
    CHECK(p.screen->shows("Picture 2000"));
    p.screen->click("None");
    CHECK_FALSE(p.screen->shows("Picture 2000"));
}

TEST_CASE("the window: only what the game calls a character can stand beside ours")
{
    Program p;
    const std::string dialog = "There are no characters in ";
    const std::filesystem::path graphics = p.scratch.dir / "graphics", numbers = graphics / SPRITE_NUMBERS_FILE;

    std::filesystem::remove(numbers);
    REQUIRE(save_png(p.guard, new_sprite(graphics, 3024), p.err));
    p.screen->click("Choose a game character...");
    CHECK(p.screen->shows(dialog));
    p.screen->click("Cancel");

    std::ofstream(numbers, std::ios::app) << "2000 = \"characters/guard\"\n";
    p.screen->click("Choose a game character...");
    CHECK_FALSE(p.screen->shows(dialog));
    CHECK_FALSE_MESSAGE(p.screen->has("3024"), "a set could begin there, but it is a wall");
    p.screen->click("2000");
    CHECK(p.screen->shows("Guard"));
    CHECK(p.screen->shows("Picture 2000"));
}

TEST_CASE("the window: sprites that can't be read are told where a character is chosen")
{
    Program p;

    std::ofstream(p.scratch.file("graphics/numbers.toml")) << "2000 = ";
    p.screen->click("Choose a game character...");
    CHECK(p.screen->shows("numbers.toml"));
}

TEST_CASE("the window: something is put on by its picture and taken off again")
{
    Program p;
    const Document &d = p.window->document;

    CHECK_FALSE(p.screen->has("Broom"));
    p.screen->click("Clothes");
    CHECK_FALSE_MESSAGE(p.screen->has("Build"), "the sliders make room");
    p.screen->click("Weapon");
    p.screen->click("Broom");
    REQUIRE(worn_at(d.figure(), Place::Weapon));
    CHECK(worn_at(d.figure(), Place::Weapon)->name == "Broom");
    CHECK(d.shape(Shape::Belly) == 100);
    p.screen->click("None");
    CHECK_FALSE(worn_at(d.figure(), Place::Weapon));
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);
    CHECK(worn_at(d.figure(), Place::Weapon));
    p.screen->click("Hat");
    CHECK_FALSE_MESSAGE(p.screen->has("Broom"), "that is no hat");
    p.screen->click("Top");
    CHECK_FALSE_MESSAGE(p.screen->has("None"), "there is always something on the body");
}

TEST_CASE("the window: each limb is flesh, rotten or bones, and what can be torn has a slider for it")
{
    Program p;
    const Document &d = p.window->document;

    p.screen->click("Limbs");
    p.screen->click("Left leg");
    p.screen->click("Bare leg");
    REQUIRE(worn_at(d.figure(), Place::LeftLeg));
    CHECK_FALSE(worn_at(d.figure(), Place::RightLeg));
    CHECK_FALSE_MESSAGE(p.screen->has("##torn"), "bones are not torn");
    p.screen->click("Rotting leg");
    CHECK(worn_at(d.figure(), Place::LeftLeg)->torn == 40);
    p.screen->click("##torn");
    CHECK_MESSAGE(worn_at(d.figure(), Place::LeftLeg)->torn < 40, "near its left end");
    p.screen->click("Flesh");
    CHECK_FALSE(worn_at(d.figure(), Place::LeftLeg));
    CHECK_FALSE(p.screen->has("##torn"));
    p.screen->click("Head");
    CHECK_FALSE_MESSAGE(p.screen->has("Bare leg"), "that is no head");

    /* the clothes have their own place */
    p.screen->click("Clothes");
    p.screen->click("Broom");
    CHECK_FALSE_MESSAGE(p.screen->has("##torn"), "nor is what he holds");
}

TEST_CASE("the window: a lizard is offered what is a lizard's and all weapons, and nobody else its parts")
{
    Program p;
    Figure lizard = plain_figure({ball(Bone::Torso, Side::Middle, 50, 5)}), tail, claws;

    lizard.kind = tail.kind = claws.kind = BodyKind::Lizard;
    lizard.name = "Scaly";
    tail.name = "Tail of his";
    tail.worn = {{Place::Tail, "Tail of his", {}, {}}};
    std::ofstream(p.scratch.file("scaly.toml")) << figure_toml(lizard);
    std::ofstream(p.scratch.file("wardrobe/tail.toml")) << look_toml(tail);
    claws.name = "Claws of his";
    claws.worn = {{Place::Arms, "Claws of his", {}, {}}};
    std::ofstream(p.scratch.file("wardrobe/claws.toml")) << look_toml(claws);
    std::ofstream(p.scratch.file("presets/tail.toml")) << look_toml(tail);
    p.begin();
    const Document &d = p.window->document;

    p.screen->click("Clothes");
    CHECK(p.screen->has("Cloak"));
    CHECK_FALSE(p.screen->has("Tail"));
    p.screen->click("Presets");
    CHECK(p.screen->has("Janitor"));
    CHECK_FALSE(p.screen->has("Tail of his"));

    REQUIRE_MESSAGE(p.window->open(p.scratch.file("scaly.toml"), p.err), p.err);
    p.wait();
    CHECK_FALSE(p.screen->has("Janitor"));
    CHECK(p.screen->has("Tail of his"));
    p.screen->click("Limbs");
    CHECK_FALSE_MESSAGE(p.screen->has("Bare leg"), "that is a man's");
    CHECK_FALSE(p.screen->has("Left leg"));
    p.screen->click("Emblems");
    CHECK(p.screen->has("Chest"));
    p.screen->click("Clothes");
    CHECK_FALSE_MESSAGE(p.screen->has("Cloak"), "there is none for a lizard");
    p.screen->click("Arms");
    CHECK(p.screen->has("Claws of his"));
    p.screen->click("Weapon");
    p.screen->click("Broom");
    p.screen->click("Tail");
    p.screen->click("Tail of his");
    CHECK(worn_at(d.figure(), Place::Weapon));
    CHECK(worn_at(d.figure(), Place::Tail));

    /* the place he had chosen is not there for the next one */
    REQUIRE_MESSAGE(p.window->open(p.scratch.file("one.toml"), p.err), p.err);
    p.wait();
    CHECK_FALSE(p.screen->has("Tail"));
    CHECK_FALSE(p.screen->has("Tail of his"));
    CHECK(p.screen->has("Broom"));
}

TEST_CASE("the window: an emblem drawn on a lizard is for everybody")
{
    Program p;
    Figure lizard = plain_figure({ball(Bone::Torso, Side::Middle, 50, 5)});

    lizard.kind = BodyKind::Lizard;
    lizard.name = "Scaly";
    std::ofstream(p.scratch.file("scaly.toml")) << figure_toml(lizard);
    REQUIRE_MESSAGE(p.window->open(p.scratch.file("scaly.toml"), p.err), p.err);
    p.wait();
    p.screen->click("Emblems");
    p.screen->click("Draw your own...");
    p.wait();
    const ImVec2 left = p.screen->place_of("##grid");

    p.screen->move_to(left.x + 100, left.y);
    p.screen->hold(true);
    p.screen->hold(false);
    p.screen->type("##name", "Bar");
    p.wait();
    REQUIRE(worn_at(p.window->document.figure(), Place::OnChest));
    REQUIRE_MESSAGE(p.window->open(p.scratch.file("one.toml"), p.err), p.err);
    p.wait();
    CHECK(p.screen->has("Bar"));
}

TEST_CASE("the window: a spider's marking can be taken off again")
{
    Program p;
    Figure spider = plain_figure({ball(Bone::Abdomen, Side::Middle, 50, 5)}), cross;

    spider.kind = cross.kind = BodyKind::Spider;
    spider.name = "Spinner";
    cross.name = "Cross";
    cross.materials = {spider.materials[0]};
    cross.worn = {{Place::OnBack, "Cross"}};
    cross.worn[0].drawing.materials = {0};
    cross.worn[0].drawing.rows = {"1"};
    std::ofstream(p.scratch.file("spinner.toml")) << figure_toml(spider);
    std::ofstream(p.scratch.file("wardrobe/cross.toml")) << look_toml(cross);
    p.begin();
    const Document &d = p.window->document;
    REQUIRE_MESSAGE(p.window->open(p.scratch.file("spinner.toml"), p.err), p.err);
    p.wait();
    p.screen->click("Markings");
    p.screen->click("Cross");
    CHECK(worn_at(d.figure(), Place::OnBack));
    p.screen->click("None");
    CHECK_FALSE(worn_at(d.figure(), Place::OnBack));
}

TEST_CASE("the window: an emblem goes on a sleeve, and its sliders move it")
{
    Program p;
    const Document &d = p.window->document;

    p.screen->click("Emblems");
    CHECK_FALSE_MESSAGE(p.screen->has("##Size"), "there is none yet");
    p.screen->click("Left sleeve");
    CHECK_FALSE(p.screen->has("Broom"));
    p.screen->click("Star");
    REQUIRE(worn_at(d.figure(), Place::OnLeftSleeve));
    CHECK_FALSE(worn_at(d.figure(), Place::OnChest));
    CHECK_FALSE_MESSAGE(p.screen->has("##torn"), "it is torn with what it is on");
    const Drawing before = worn_at(d.figure(), Place::OnLeftSleeve)->drawing;

    /* a click is near a slider's left end */
    p.screen->click("##Size");
    p.screen->click("##Vertical");
    p.screen->click("##Horizontal");
    const Drawing after = worn_at(d.figure(), Place::OnLeftSleeve)->drawing;

    CHECK(after.wide != before.wide);
    CHECK(after.up < -5);
    CHECK(after.aside < -4);
    p.screen->click("None");
    CHECK_FALSE(worn_at(d.figure(), Place::OnLeftSleeve));
}

TEST_CASE("the window: an emblem is drawn on the grid, saved under a name and worn")
{
    Program p;
    const Document &d = p.window->document;

    p.screen->click("Emblems");
    p.screen->click("Back");
    CHECK_FALSE(p.screen->has("Edit..."));
    p.screen->click("Draw your own...");
    p.wait();
    CHECK(p.screen->shows("Draw something first."));

    /* from the middle to the right, then the right button takes the last square away */
    constexpr float SQUARE = 416 / 16.f;
    const ImVec2 left = p.screen->place_of("##grid"), middle(left.x - 20 + 8 * SQUARE, left.y);

    p.screen->click("Mirror");
    p.screen->move_to(middle.x + SQUARE / 2, middle.y + SQUARE / 2);
    p.screen->hold(true);
    p.screen->move_to(middle.x + 3.5 * SQUARE, middle.y + SQUARE / 2);
    p.screen->hold(false);
    p.screen->hold(true, 1);
    p.screen->hold(false, 1);
    p.screen->frame();
    CHECK(p.screen->shows("Enter a name."));

    /* one more colour; the click on its name closes the colours */
    p.screen->click("+");
    p.wait();
    p.make_metal();
    p.screen->click("##name");
    p.wait();
    p.screen->click("Fill");
    p.screen->move_to(middle.x + SQUARE / 2, middle.y + SQUARE / 2);
    p.screen->hold(true);
    p.screen->hold(false);
    p.screen->type("##name", "Bar");
    p.wait();

    REQUIRE(worn_at(d.figure(), Place::OnBack));
    const Worn &bar = *worn_at(d.figure(), Place::OnBack);

    CHECK(bar.name == "Bar");
    CHECK(bar.drawing.rows[8] == ".....222222.....");
    CHECK_MESSAGE(d.figure().materials[bar.drawing.materials[1]].shine == 61, "it shines like metal");
    CHECK(d.figure().materials[bar.drawing.materials[0]].shine == 8);
    CHECK_FALSE_MESSAGE(p.screen->has("##grid"), "it is done");
    CHECK_MESSAGE(p.screen->has("Bar"), "it is among the others");

    /* once more, with what he has; the name is taken */
    p.screen->click("Edit...");
    p.wait();
    CHECK(p.screen->shows("An emblem with this name already exists."));
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);
    CHECK_MESSAGE(worn_at(d.figure(), Place::OnBack), "the grid has a way back of its own");
    p.screen->click("Erase");
    p.screen->move_to(middle.x + SQUARE / 2, middle.y + SQUARE / 2);
    p.screen->hold(true);
    p.screen->hold(false);
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_Y);
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);
    p.screen->hold_key(ImGuiMod_Shift, true);
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);
    p.screen->hold_key(ImGuiMod_Shift, false);
    p.screen->click("Replace");
    p.wait();
    CHECK(worn_at(d.figure(), Place::OnBack)->drawing.rows[8] == ".....22..22.....");

    p.screen->click("Draw your own...");
    p.wait();
    p.screen->click("Cancel");
    p.wait();
    CHECK(worn_at(d.figure(), Place::OnBack)->name == "Bar");
}

TEST_CASE("the window: each stroke on the grid is a step of its own, and goes where the mouse goes")
{
    Program p;
    const Document &d = p.window->document;
    constexpr float SQUARE = 416 / 16.f;

    p.screen->click("Emblems");
    p.screen->click("Draw your own...");
    p.wait();
    const ImVec2 left = p.screen->place_of("##grid"), middle(left.x - 20 + 8 * SQUARE, left.y);
    const auto move = [&](int x, int y) {
        p.screen->move_to(middle.x + (x + 0.5) * SQUARE, middle.y + (y + 0.5) * SQUARE);
    };

    /* a name is not enough */
    p.screen->type("##name", "Hook");
    p.wait();
    CHECK(p.screen->has("##grid"));
    CHECK_FALSE(worn_at(d.figure(), Place::OnChest));

    move(0, 0);
    p.screen->hold(true);
    move(3, 0);
    move(3, 3);
    p.screen->hold(false);
    move(-3, 0);
    p.screen->hold(true);
    p.screen->hold(false);
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_Z);

    /* a colour that goes back is not drawn with any more */
    p.screen->click("+");
    p.wait();
    p.screen->click("##name");
    p.wait();
    p.screen->click("Undo");
    move(0, 2);
    p.screen->hold(true);
    p.screen->hold(false);
    p.screen->click("Save");
    p.wait();

    REQUIRE(worn_at(d.figure(), Place::OnChest));
    const Drawing &hook = worn_at(d.figure(), Place::OnChest)->drawing;

    CHECK(hook.rows[8] == "........1111....");
    CHECK_MESSAGE(hook.rows[9] == "...........1....", "not straight from where it began, and not the one undone");
    CHECK(hook.rows[10] == "........1..1....");
    CHECK(hook.materials.size() == 1);
}

TEST_CASE("the window: a preset leaves him his bones if it is asked to")
{
    Program p;
    const Document &d = p.window->document;

    p.screen->click("Limbs");
    p.screen->click("Right leg");
    p.screen->click("Bare leg");
    p.screen->click("Presets");
    p.screen->click("Flesh and bones");
    p.screen->click("Janitor");
    CHECK(worn_at(d.figure(), Place::Weapon));
    CHECK(worn_at(d.figure(), Place::RightLeg));
    p.screen->click("Flesh and bones");
    p.screen->click("Janitor");
    CHECK_FALSE(worn_at(d.figure(), Place::RightLeg));
}

TEST_CASE("the window: a preset gives all of it, or only what is asked for")
{
    Program p;
    const Document &d = p.window->document;

    p.screen->click("Presets");
    p.screen->click("Body shape");
    p.screen->click("Janitor");
    CHECK(worn_at(d.figure(), Place::Weapon));
    CHECK(d.shape(Shape::Belly) == 100);
    p.screen->click("Body shape");
    p.screen->click("Clothes and colours");
    p.menu("Edit", "Undo");
    p.screen->click("Janitor");
    CHECK_FALSE(worn_at(d.figure(), Place::Weapon));
    CHECK(d.shape(Shape::Belly) == 150);
}

TEST_CASE("the window: a look is saved as a preset, and one of that name only replaced when asked to")
{
    Program p;

    p.drag("Head", 40);
    p.screen->click("Presets");
    p.screen->click("Save as preset...");
    p.wait();
    p.screen->type("Name", "Big Head");
    CHECK_FALSE(p.screen->has("Save"));
    CHECK(p.screen->has("Big Head"));
    CHECK(std::filesystem::exists(p.scratch.file("presets/big_head.toml")));

    const auto size = [&p] {
        return std::filesystem::file_size(p.scratch.file("presets/broom.toml"));
    };
    const auto was = size();

    std::filesystem::rename(p.scratch.file("presets/broom.toml"), p.scratch.file("presets/janitor.toml"));
    p.screen->click("Save as preset...");
    p.wait();
    p.screen->type("Name", "Janitor");
    CHECK(p.screen->shows("A preset with this name already exists"));
    CHECK(std::filesystem::file_size(p.scratch.file("presets/janitor.toml")) == was);
    p.screen->click("Replace");
    CHECK_FALSE(p.screen->has("Replace"));
    CHECK(std::filesystem::file_size(p.scratch.file("presets/janitor.toml")) != was);
}

TEST_CASE("the window: a ready colour brings the surface that goes with it")
{
    Program p;
    const Document &d = p.window->document;
    const Material was = d.figure().materials[0];

    ImGui::GetStyle().HoverDelayNormal = 0;
    /* the squares have no names but what they say when the mouse is over them */
    const auto choose = [&p](const std::string &name) {
        p.screen->click("red");
        p.wait();
        const ImVec2 below = p.screen->place_of("Advanced");

        for (float y = below.y - 420; y < below.y; y += 11) {
            for (float x = below.x; x < below.x + 260; x += 11) {
                p.screen->move_to(x, y);
                p.wait();
                if (p.screen->shows(name)) {
                    p.screen->hold(true);
                    p.screen->hold(false);
                    p.screen->move_to(700, 300); /* a click beside them closes them */
                    p.screen->hold(true);
                    p.screen->hold(false);
                    p.wait();
                    return;
                }
            }
        }
        FAIL("there is no " << name);
    };

    choose("Purple");
    CHECK(d.figure().materials[0].colour == Colour{110, 60, 150});
    CHECK_MESSAGE(d.figure().materials[0].diffuse == was.diffuse, "cloth can be anything");
    choose("Gold");
    CHECK(d.figure().materials[0].colour == Colour{222, 178, 70});
    CHECK(d.figure().materials[0].shine > 50);
    CHECK(d.figure().materials[0].name == was.name);
}

namespace {

/* until the question on the screen has all its pictures */
void until_drawn(Program &p)
{
    for (int i = 0; i < 3000 && !p.screen->shows("pictures are ready"); i++) {
        SDL_Delay(10);
        p.screen->frame();
    }
}

} // namespace

TEST_CASE("the window: a character is put into the game, changed, and put there again")
{
    Program p;
    Document &d = p.window->document;
    const std::string graphics = p.scratch.file("graphics");
    InGame place;
    PictureSet first, second;

    p.menu("File", "Export to game...");
    CHECK(p.screen->shows("One will be added to the game as a character"));
    until_drawn(p);
    p.screen->click("Export");
    CHECK(p.screen->shows("One is in the game."));
    p.wait();
    p.screen->click("OK");
    p.wait();
    CHECK_FALSE(p.screen->has("OK"));
    REQUIRE(find_in_game(graphics, "one", CastAs::Character, place, p.err));
    CHECK(place.name == "One");
    REQUIRE(load_original(graphics, place.first, first, p.err));
    CHECK(first == draw_set(d.figure(), d.poses()));

    p.drag("Belly", 60);
    REQUIRE(d.dirty());
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_E);
    p.wait();
    CHECK(p.screen->shows("One is already in the game"));
    CHECK(p.screen->shows("Your unsaved changes will be saved too."));
    until_drawn(p);
    p.screen->click("Cancel");
    p.wait();
    CHECK(d.dirty());
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_E);
    p.wait();
    until_drawn(p);
    p.screen->click("Update");
    CHECK_FALSE(d.dirty());
    REQUIRE(load_original(graphics, place.first, second, p.err));
    CHECK(second == draw_set(d.figure(), d.poses()));
    CHECK_FALSE(second == first);
    CHECK(characters_of_game(graphics, p.err).size() == 2); /* he and the guard */
}

TEST_CASE("the window: who can be in chains is shown so, and is put into the game as a thing")
{
    Program p;
    PoseSet file = PoseSet::still({.lean = 30});
    InGame place;

    file.name = "In chains";
    CHECK_FALSE(p.screen->has("In chains")); /* there is no such pose */
    std::ofstream(p.scratch.file("poses/in_chains.toml")) << poses_toml(file);
    REQUIRE_MESSAGE(p.window->open(p.scratch.file("two.toml"), p.err), p.err);
    p.screen->frame();
    p.screen->click("In chains");
    CHECK(p.window->stage.motion == STAGE_IN_CHAINS);
    CHECK_FALSE(p.screen->has("way " + std::to_string(DX_DOWN)));
    p.screen->click("way " + std::to_string(DX_RIGHT));
    CHECK(p.window->stage.picture() == FIRST_CHAINED);

    p.menu("File", "Export to game in chains...");
    CHECK(p.screen->shows("Two in chains will be added to the game as an object"));
    until_drawn(p);
    p.screen->click("Export");
    CHECK(p.screen->shows("chained/two is in the game.")); /* what Studio calls it */
    p.wait();
    p.screen->click("OK");
    p.wait();
    REQUIRE(find_in_game(p.scratch.file("graphics"), "two", CastAs::InChains, place, p.err));
    CHECK(place.first == FIRST_NEW_SPRITE);

    std::filesystem::remove(p.scratch.file("poses/in_chains.toml")); /* now somebody who can't be */
    REQUIRE_MESSAGE(p.window->open(p.scratch.file("one.toml"), p.err), p.err);
    p.screen->frame();
    CHECK(p.window->stage.motion == 0);
    p.screen->frame();
    CHECK_FALSE(p.screen->has("In chains"));
}

TEST_CASE("the window: a character that is too large says so before it is put into the game")
{
    Program p;

    p.window->document.set_shape(Shape::Size, 900);
    p.menu("File", "Export to game...");
    until_drawn(p);
    CHECK(p.screen->shows("Anything outside the picture is cut off:"));
    CHECK(p.screen->shows("Walk: 64 pictures, up to "));
    CHECK(p.screen->has("Export"));
}

TEST_CASE("the window: sprites that can't be read matter to the game, not to a folder")
{
    Program p;

    std::ofstream(p.scratch.file("graphics/numbers.toml")) << "2000 = ";
    p.menu("File", "Export to game...");
    CHECK(p.screen->shows("numbers.toml"));
    p.screen->click("Cancel");
    p.wait();
    p.menu("File", "Export pictures to folder...");
    CHECK_FALSE(p.screen->shows("numbers.toml"));
}

TEST_CASE("the window: the pictures are saved to a folder, and only replaced when asked to")
{
    Program p;
    const std::string folder = p.scratch.file("pictures");
    PictureSet other;

    p.menu("File", "Export pictures to folder...");
    until_drawn(p);
    p.screen->click("Export"); /* where? */
    CHECK_FALSE(p.screen->shows("The pictures were saved in"));
    p.screen->type("##folder", folder);
    p.screen->click("Export");
    CHECK(p.screen->shows("The pictures were saved in"));
    p.wait();
    p.screen->click("OK");
    p.wait();
    CHECK(std::distance(std::filesystem::directory_iterator(folder), {}) == 392);
    CHECK(characters_of_game(p.scratch.file("graphics"), p.err).size() == 1); /* the game has nothing of it */

    p.menu("File", "Export pictures to folder...");
    until_drawn(p);
    CHECK(p.screen->shows("This folder already contains character pictures."));
    std::filesystem::remove(folder + "/000.png"); /* it does not look like one now, but the others are still there */
    p.screen->frame();
    p.screen->click("Export");
    CHECK(p.screen->shows("008.png: already exists"));
    std::ofstream(folder + "/000.png") << "one";
    std::filesystem::remove(folder + "/008.png");
    p.wait();
    p.screen->click("Replace");
    CHECK(p.screen->shows("The pictures were saved in"));
    CHECK(std::filesystem::exists(folder + "/008.png"));
}
