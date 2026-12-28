/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* File > Push to the server: what is saved, what merc-server is asked, and what is said of its answer. */

#include <filesystem>
#include <fstream>
#include <sstream>

#include "sitting.h"

namespace {

const char *const LOADED =
        "Loaded /a: b/content: 2 templates changed or added, 0 deleted; 0 map chunks changed; 3 placed "
        "items changed or added, 1 removed; 0 quests changed; 0 files of tables changed.";

/* an item is moved, and a merc-server writes down what it is asked and answers with the case's own words */
struct AtFile : Sitting {
    Scratch dir{"studio-push"};

    explicit AtFile(const std::string &answer) : Sitting(Workspace::Items)
    {
        dir.write("merc-server",
                  "cd \"$(dirname \"$0\")\"; printf '%s|' \"$@\" >> asked; ls content/items >> seen 2>&1\n" + answer +
                          "\n");
        desk->server.program = "/bin/sh " + (dir.dir / "merc-server").string();
        desk->server.world = "/some/world";
        project.content = (dir.dir / "content").string();
        std::filesystem::create_directories(project.content);
        std::string err;
        REQUIRE_MESSAGE(project.files.scan(GFX, err, VILLAGE_SPRITES), err); /* a save says the sprites' names */
    }
    void move_the_fire()
    {
        look_at(808, 791);
        click(808, 791);
        drag(808, 791, 806, 789);
        REQUIRE(desk->editor.history.dirty());
    }
    void push()
    {
        screen->press(ImGuiMod_Ctrl, ImGuiKey_P);
        for (int n = 0; desk->server.busy() && n < 2000; n++) {
            SDL_Delay(1);
            screen->frame();
        }
        REQUIRE_FALSE(desk->server.busy());
        screen->frame();
    }
    std::string text(const char *file) const
    {
        std::ifstream in(dir.dir / file);
        std::stringstream s;

        s << in.rdbuf();
        return s.str();
    }
    bool said(const std::string &part) const
    {
        return desk->message.find(part) != std::string::npos;
    }
};

} // namespace

TEST_CASE("push: what is not saved is saved first, then the server is asked to load the folder")
{
    AtFile s("echo '" + std::string(LOADED) + "'");

    s.move_the_fire();
    s.push();
    CHECK_FALSE(s.desk->editor.history.dirty());
    CHECK(s.text("asked") == "--data-dir|/some/world|load-content|" + s.project.content + "|--yes|");
    CHECK(s.text("seen").find(".toml") != std::string::npos); /* the file was there when it was asked */
    CHECK(s.desk->message == "Pushed to the server: 2 templates changed or added, 0 deleted; 3 placed items changed or "
                             "added, 1 removed");
    CHECK_FALSE(s.desk->pushing());
    s.push(); /* once more, with nothing to save */
    CHECK(s.said("Pushed to the server"));
    CHECK(s.desk->players.note.empty()); /* it is no answer about a player */
}

TEST_CASE("push: when the save fails the server is not asked")
{
    AtFile s("echo '" + std::string(LOADED) + "'");

    std::filesystem::remove_all(s.project.content);
    s.dir.write("content", "a file, not a folder");
    s.move_the_fire();
    s.push();
    CHECK(s.said("Cannot save"));
    CHECK(s.text("asked").empty());
    CHECK(s.desk->editor.history.dirty());
}

TEST_CASE("push: nothing is pushed while something is left out of the save, because the server would refuse it")
{
    AtFile s("echo '" + std::string(LOADED) + "'");
    Quest fresh;

    fresh.number = 5;
    fresh.title = "New quest";
    s.desk->editor.put_quest(fresh);
    s.push();
    CHECK(s.said("Not pushed: the server would refuse quest 5"));
    CHECK(s.text("asked").empty());
}

TEST_CASE("push: the server's reason is told, and a server too old to know how is told from one that did it")
{
    {
        AtFile s("echo loading >&2; echo 'content/quests/0001-x.toml: the giver is nobody' >&2; exit 1");

        s.push();
        CHECK(s.desk->message == "Not pushed: content/quests/0001-x.toml: the giver is nobody");
        CHECK_FALSE(s.desk->pushing());
    }
    {
        AtFile s("echo 'Unknown command \"load-content\" (type help).'");

        s.push();
        CHECK(s.said("Not pushed: "));
        CHECK(s.said("restart it"));
    }
}

TEST_CASE("push: a server on another machine is not asked, it does not have the files")
{
    AtFile s("echo '" + std::string(LOADED) + "'");

    s.desk->server.program = "ssh me@example.org /srv/merc/merc-server";
    s.push();
    CHECK(s.said("on another machine"));
    s.desk->server.program = "";
    s.push();
    CHECK(s.said("Server"));
    CHECK(s.text("asked").empty());
}

TEST_CASE("push: only the kinds of which something changed are told")
{
    CHECK(what_was_loaded("Loaded c: 0 templates changed or added, 0 deleted; 0 zones changed.") ==
          "nothing had changed");
    CHECK(what_was_loaded("Loaded c: 0 templates changed or added, 1 deleted; 10 zones changed.") ==
          "0 templates changed or added, 1 deleted; 10 zones changed");
}
