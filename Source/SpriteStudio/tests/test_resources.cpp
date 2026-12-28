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

#include "Common/ask_folder.h"
#include "Common/tests/ui_screen.h"
#include "edit/resources.h"

namespace fs = std::filesystem;

namespace {

/* openMerc's folders, with one character */
struct Checkout {
    Scratch scratch;
    fs::path top = fs::canonical(scratch.dir), resources = top / "Resources";
    Resources its{(resources / "Figures").string(), (resources / "Sprites").string()};
    std::string err;

    Checkout()
    {
        fs::create_directories(resources / "Figures" / "wardrobe");
        fs::create_directories(resources / "Sprites");
        fs::create_directories(top / "elsewhere");
        character("zoe.toml");
    }
    void character(const std::string &name) const
    {
        std::ofstream(resources / "Figures" / name) << "name";
    }
};

/* the question on a screen that isn't there */
struct Question : Checkout {
    std::optional<Resources> found;
    AskFolder ask{nullptr, "Where?", "it could not be found", [this](const std::string &folder, std::string &why) {
                      found = resources_in(folder, why);
                      return found.has_value();
                  }};
    UiScreen screen{UiScreen::WHOLE, [this] { ask.frame(); }, 1000, 600};
};

} // namespace

TEST_CASE("the Resources folder is known by itself, by the folder it is in and by those in it")
{
    Checkout c;

    for (const fs::path &p : {c.resources, c.top, c.resources / "Figures", c.resources / "Sprites"}) {
        CAPTURE(p.string());
        const std::optional<Resources> found = resources_in(p.string(), c.err);

        REQUIRE(found);
        CHECK(*found == c.its);
    }
}

TEST_CASE("the Resources folder stays itself when what is in it is a link")
{
    Checkout c;

    fs::rename(c.resources / "Figures", c.top / "elsewhere" / "people");
    fs::create_directory_symlink(c.top / "elsewhere" / "people", c.resources / "Figures");
    REQUIRE(resources_in(c.top.string(), c.err));
    CHECK(*resources_in(c.top.string(), c.err) == c.its);
}

TEST_CASE("a folder that is not the Resources folder is refused, with the reason")
{
    Checkout c;

    CHECK_FALSE(resources_in((c.top / "elsewhere").string(), c.err));
    CHECK(c.err == "The folders Figures and Sprites are not in " + (c.top / "elsewhere").string());
    CHECK_FALSE(resources_in((c.top / "nowhere").string(), c.err));
    CHECK(c.err == "There is no folder " + (c.top / "nowhere").string());
    CHECK_FALSE(resources_in("", c.err));

    fs::remove(c.resources / "Figures" / "zoe.toml");
    CHECK_FALSE(resources_in(c.top.string(), c.err));
    CHECK(c.err == "There are no characters in " + c.its.figures);

    c.character("zoe.toml");
    for (const char *missing : {"Sprites", "Figures"}) {
        CAPTURE(missing);
        fs::rename(c.resources / missing, c.top / "away");
        CHECK_FALSE(resources_in(c.top.string(), c.err));
        CHECK(c.err == "The folders Figures and Sprites are not in " + c.top.string());
        fs::rename(c.top / "away", c.resources / missing);
    }
}

TEST_CASE("a program finds the folder beside it first, then its checkout's, then where it was started, then the chosen "
          "one")
{
    const Checkout package, checkout, started, chosen;
    const fs::path bin = checkout.top / "Source" / "SpriteStudio" / "build" / "linux";

    fs::create_directories(bin);
    const Elsewhere there(started.top);

    CHECK(find_resources(package.top.string(), chosen.top.string()) == package.its);
    CHECK(find_resources(bin.string(), chosen.top.string()) == checkout.its);
    fs::copy(package.resources, bin / "Resources", fs::copy_options::recursive);
    CHECK(find_resources(bin.string(), "").figures == (bin / "Resources" / "Figures").string());
    CHECK(find_resources((chosen.top / "elsewhere").string(), chosen.top.string()) == started.its);
    fs::current_path(started.top / "elsewhere");
    CHECK(find_resources((chosen.top / "elsewhere").string(), chosen.top.string()) == chosen.its);
    CHECK(find_resources((chosen.top / "elsewhere").string(), "") == Resources{});
}

TEST_CASE("it begins with the mercenary, else with the first character by name")
{
    Checkout c;

    for (const char *name : {"mia.toml", "carl.toml", "adam.toml", "bob.toml", "yan.toml", "aaron.txt"}) {
        c.character(name);
    }
    CHECK(fs::path(first_character(c.its.figures)).filename() == "adam.toml");
    c.character("mercenary.toml");
    CHECK(fs::path(first_character(c.its.figures)).filename() == "mercenary.toml");
    CHECK(first_character((c.top / "elsewhere").string()).empty());
    CHECK(first_character((c.top / "nowhere").string()).empty());
}

TEST_CASE("the chosen folder is remembered, whatever its name")
{
    const Scratch s;
    const std::string file = s.file("settings.toml");
    std::string err;

    CHECK(remembered_folder(file).empty());
    for (const std::string folder :
         {"/home/me/openMerc/Resources", "C:\\Games\\my \"merc\"\\Resources", "/home/J\xc3\xb6rg/x"}) {
        CAPTURE(folder);
        REQUIRE(remember_folder(file, folder, err));
        CHECK(remembered_folder(file) == folder);
    }
    std::ofstream(file) << "resources = 3";
    CHECK(remembered_folder(file).empty());
    std::ofstream(file) << "resources = \"half";
    CHECK(remembered_folder(file).empty());
    CHECK_FALSE(remember_folder(s.file("no folder/settings.toml"), "x", err));
    CHECK_FALSE(err.empty());
}

TEST_CASE("the question: a wrong folder is refused and he may try again, a right one is the answer")
{
    Question q;

    CHECK(q.screen.shows("it could not be found"));
    q.screen.type("##folder", (q.top / "elsewhere").string());
    CHECK_FALSE(q.ask.answered);
    CHECK(q.screen.shows("The folders Figures and Sprites are not in"));
    q.screen.type("##folder", q.top.string());
    REQUIRE(q.ask.answered);
    CHECK(*q.found == q.its);
    CHECK_FALSE(q.ask.quit);
}

TEST_CASE("the question: a folder chosen in the system's dialog is the answer at once")
{
    Question q;
    const std::string wrong = (q.top / "elsewhere").string(), right = q.resources.string();
    const char *const first[] = {wrong.c_str(), nullptr}, *const second[] = {right.c_str(), nullptr};

    FileDialog::done(q.ask.dialog.new_ticket(), first, 0);
    q.screen.frame();
    q.screen.frame();
    CHECK_FALSE(q.ask.answered);
    CHECK(q.screen.shows("The folders Figures and Sprites are not in"));
    FileDialog::done(q.ask.dialog.new_ticket(), second, 0);
    q.screen.frame();
    REQUIRE(q.ask.answered);
    CHECK(*q.found == q.its);
}

TEST_CASE("the question: the button looks at the folder again")
{
    Question q;

    q.screen.type("##folder", (q.top / "elsewhere").string());
    q.screen.click("Use this folder");
    CHECK_FALSE(q.ask.answered);
    fs::rename(q.resources, q.top / "elsewhere" / "Resources"); /* he puts it there */
    q.screen.click("Use this folder");
    REQUIRE(q.ask.answered);
    CHECK(q.found->figures == (q.top / "elsewhere" / "Resources" / "Figures").string());
}

TEST_CASE("the question can be left")
{
    Question q;

    CHECK_FALSE(q.ask.quit);
    q.screen.click("Quit");
    CHECK(q.ask.quit);
    CHECK_FALSE(q.ask.answered);
}
