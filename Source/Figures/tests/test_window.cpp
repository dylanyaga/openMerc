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

#include "Common/tests/ui_screen.h"
#include "app/window.h"
#include "figure/figure_text.h"

namespace {

/* the program on a screen that isn't there, with two characters in its folder and one of the game's */
struct Program {
    Scratch scratch;
    Window window{nullptr, scratch.dir.string(), scratch.file("graphics")};
    std::string err;
    double seconds = 0; /* that go by from one picture of the screen to the next */
    std::unique_ptr<UiScreen> screen;

    Program()
    {
        std::filesystem::create_directories(scratch.dir / "poses");
        std::filesystem::create_directories(scratch.dir / "graphics");
        std::ofstream(scratch.file("poses/test.toml")) << poses_toml(standing());
        for (const char *name : {"One", "Two"}) {
            Figure f = plain_figure({ball(Bone::Torso, Side::Middle, 50, 5), ball(Bone::Shin, Side::Both, 100, 3)});

            f.name = name;
            std::ofstream(scratch.file(file_name(name) + ".toml")) << figure_toml(f);
            REQUIRE(save_png(draw_figure(f, {}, 0), scratch.file("graphics/02000.png"), err));
        }
        REQUIRE_MESSAGE(window.open(scratch.file("one.toml"), err), err);
        screen = std::make_unique<UiScreen>(UiScreen::WHOLE, [this] { window.frame(seconds); }, 1400.f, 900.f);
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
    CHECK(std::string(STAGE_MOTIONS[p.window.stage.motion]) == "Bow");
    CHECK_MESSAGE(!p.screen->has("way " + std::to_string(DX_LEFTUP)), "an action has four sides");
    p.screen->click("way " + std::to_string(DX_RIGHT));
    CHECK(p.window.stage.facing == DX_RIGHT);
    p.screen->click("Stand");
    p.screen->click("way " + std::to_string(DX_LEFTUP));
    CHECK(p.window.stage.facing == DX_LEFTUP);
    p.screen->click("Pause");
    CHECK_FALSE(p.window.stage.playing);
    p.screen->press(ImGuiKey_Space);
    CHECK(p.window.stage.playing);
    p.screen->press(ImGuiKey_RightArrow);
    CHECK_FALSE(p.window.stage.playing);
    p.screen->click("Play");
    CHECK(p.window.stage.playing);
}

TEST_CASE("the window: he moves as time goes by")
{
    Program p;

    p.screen->click("Walk");
    const int first = p.window.stage.picture();

    p.screen->frame();
    CHECK(p.window.stage.picture() == first);
    p.seconds = 1.0 / Stage::PICTURES_A_SECOND;
    p.screen->frame();
    CHECK(p.window.stage.picture() != first);
}

TEST_CASE("the window: keys typed into a field are not the window's")
{
    Program p;

    p.screen->hold_key(ImGuiMod_Ctrl, true);
    p.screen->click("##speed");
    p.screen->hold_key(ImGuiMod_Ctrl, false);
    p.screen->press(ImGuiKey_Space);
    CHECK(p.window.stage.playing);
    p.screen->press(ImGuiKey_Escape);
    p.screen->press(ImGuiKey_Space);
    CHECK_FALSE(p.window.stage.playing);
}

TEST_CASE("the window: a slider changes the character, and undo takes the whole drag back")
{
    Program p;
    Document &d = p.window.document;

    p.drag("Build", 40);
    const double build = d.shape(Shape::Build);

    CHECK(build > 120);
    CHECK(build < 180);
    CHECK(p.screen->shows("(changed)"));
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

TEST_CASE("the window: a surface is chosen by its name")
{
    Program p;

    /* the list has no words of its own: it is left of the button for the numbers */
    const ImVec2 numbers = p.screen->place_of("...", 1);

    p.screen->move_to(numbers.x - 40, numbers.y);
    p.screen->hold(true);
    p.screen->hold(false);
    p.wait();
    p.screen->click("Metal");
    const Material &m = p.window.document.figure().materials[1];

    CHECK(m.name == "green");
    CHECK(m.shine > 50);
    CHECK(m.colour == Colour{0, 200, 0});
    CHECK(p.window.document.figure().materials[0].shine == 0);
}

TEST_CASE("the window: saving, a new character, and opening another")
{
    Program p;
    Document &d = p.window.document;

    p.drag("Head", 30);
    p.screen->press(ImGuiMod_Ctrl, ImGuiKey_S);
    CHECK_FALSE(d.dirty());
    p.menu("File", "New from this one...");
    p.screen->type("name", "Two");
    CHECK(p.screen->shows("already"));
    p.screen->type("name", "Three");
    CHECK(d.figure().name == "Three");
    CHECK(std::filesystem::exists(p.scratch.file("three.toml")));
    CHECK_FALSE(p.screen->has("Make it"));

    p.menu("File", "Open...");
    p.screen->click(p.scratch.file("two.toml"));
    CHECK(d.figure().name == "Two");
}

TEST_CASE("the window: nothing is lost without a question")
{
    Program p;
    Document &d = p.window.document;

    p.drag("Head", 30);
    p.window.quit();
    p.wait();
    CHECK(p.window.running);
    p.screen->click("Cancel");
    CHECK(p.window.running);
    CHECK(d.dirty());

    p.menu("File", "Open...");
    p.screen->click(p.scratch.file("two.toml"));
    CHECK(d.figure().name == "One");
    p.wait();
    p.screen->click("Throw them away");
    CHECK(d.figure().name == "Two");
    CHECK_FALSE(d.dirty());

    p.drag("Head", 30);
    p.menu("File", "Quit");
    p.screen->click("Save");
    CHECK_FALSE(p.window.running);
    CHECK_FALSE(d.dirty());
}

TEST_CASE("the window: with nothing changed it closes at once")
{
    Program p;

    p.window.quit();
    CHECK_FALSE(p.window.running);
}

TEST_CASE("the window: a character of the game stands beside ours")
{
    Program p;

    CHECK_FALSE(p.screen->shows("the game's"));
    CHECK_FALSE(p.window.compare_with(3024, p.err));
    REQUIRE_MESSAGE(p.window.compare_with(2000, p.err), p.err);
    p.screen->frame();
    CHECK(p.screen->shows("character 2000"));
    p.screen->click("Nobody");
    CHECK_FALSE(p.screen->shows("character 2000"));
}
