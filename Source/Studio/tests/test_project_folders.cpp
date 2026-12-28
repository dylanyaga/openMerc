/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* Where Studio's two folders are found, and the question for them. */
#include "studio_test.h"

#include "Common/tests/ui_screen.h"
#include "app/project.h"
#include "app/project_folders.h"
#include "sitting.h"

namespace {

const std::string ONE_CHUNK = layer("sprite", 7) + layer("fsprite", 0) + layer("flags", 0);

/* a small openMerc: one chunk of map, one picture; and another folder beside it */
struct Checkout {
    Scratch scratch{"studio-test-folders"};
    fs::path top = fs::canonical(scratch.dir) / "openMerc", content = top / "Source" / "Server" / "content",
             gfx = top / "Resources" / "Sprites", elsewhere = fs::canonical(scratch.dir) / "elsewhere";
    Folders both{content.string(), gfx.string()};

    Checkout()
    {
        for (const fs::path &p : {content / "map", gfx, top / "Source" / "Studio", elsewhere}) {
            fs::create_directories(p);
        }
        std::ofstream(content / "map" / "00-00.toml") << ONE_CHUNK;
        std::ofstream(content / "map" / MAP_LEGEND_FILE) << legend_toml({{7, "things/lamp"}});
        std::ofstream(new_sprite(gfx, "things/lamp")) << "a picture";
    }
};

/* the question on a screen that isn't there */
struct Question : Checkout {
    Project project;
    AskProject question;
    UiScreen screen{UiScreen::WHOLE, [this] { question.ask.frame(); }, 1000, 600};

    explicit Question(const Folders &known = {}) : question(project, known, nullptr)
    {}
    /* true if this folder was the last that was missing */
    bool named(const fs::path &folder)
    {
        screen.type("##folder", folder.string());
        screen.frame();
        return question.ask.answered;
    }
};

} // namespace

TEST_CASE("any folder of an openMerc leads to the content and the pictures")
{
    Checkout c;

    for (const fs::path &p : {c.top, c.top / "Source", c.top / "Source" / "Studio", c.content.parent_path(), c.content,
                              c.content / "map", c.gfx.parent_path(), c.gfx}) {
        CAPTURE(p.string());
        CHECK(folders_in(p.string()) == c.both);
    }
    CHECK(folders_in(c.elsewhere.string()) == Folders{});
    CHECK(folders_in((c.elsewhere / "nowhere").string()) == Folders{});
}

TEST_CASE("content and pictures of their own are known by what is in them")
{
    Checkout c;

    fs::rename(c.content, c.elsewhere / "world");
    CHECK(folders_in((c.elsewhere / "world").string()) == Folders{(c.elsewhere / "world").string(), ""});
    CHECK(folders_in(c.top.string()) == Folders{"", c.both.gfx});
    fs::rename(c.gfx, c.elsewhere / "art");
    CHECK(folders_in((c.elsewhere / "art").string()) == Folders{"", (c.elsewhere / "art").string()});
    CHECK(folders_in(c.top.string()) == Folders{});
}

TEST_CASE("the nearest content and pictures count")
{
    Checkout c;
    const fs::path copy = c.top / "copy";

    fs::create_directories(copy / "content" / "map");
    CHECK(folders_in(copy.string()) == Folders{(copy / "content").string(), c.both.gfx});
    std::ofstream(new_sprite(copy / "Sprites", "things/lamp")) << "a picture";
    CHECK(folders_in(copy.string()) == Folders{(copy / "content").string(), (copy / "Sprites").string()});
    fs::remove_all(copy / "content");
    CHECK(folders_in(copy.string()) == Folders{c.both.content, (copy / "Sprites").string()});
    CHECK(folders_in(c.top.string()) == c.both);
}

TEST_CASE("Studio's icons are found with the content or the pictures of an openMerc")
{
    Checkout c;
    const fs::path icons = c.top / "Source" / "Studio" / "icons";

    CHECK(icons_above(c.both.content).empty());
    fs::create_directories(icons);
    CHECK(icons_above(c.both.content) == icons.string());
    CHECK(icons_above(c.both.gfx) == icons.string());
    CHECK(icons_above(c.elsewhere.string()).empty());
    CHECK(icons_above("").empty());
}

TEST_CASE("a folder that was named before counts only while it is there")
{
    Checkout c;

    CHECK(still_there(c.both) == c.both);
    fs::remove_all(c.content);
    CHECK(still_there(c.both) == Folders{"", c.both.gfx});
    fs::remove_all(c.gfx / "things");
    CHECK(still_there(c.both) == Folders{});
}

TEST_CASE("Studio writes the folders that had to be asked for into its settings, and leaves the others")
{
    Checkout c;
    Sitting s;
    const std::string file = (c.elsewhere / "settings.toml").string();

    s.studio = std::make_unique<Studio>(*s.desk, file);
    s.studio->remember("the content", "");
    s.screen->frame();
    CHECK(load_settings(file).content == "the content");
    CHECK(load_settings(file).gfx.empty());

    s.studio = std::make_unique<Studio>(*s.desk, file);
    s.studio->remember("", "the pictures");
    s.screen->frame();
    CHECK(load_settings(file).content == "the content");
    CHECK(load_settings(file).gfx == "the pictures");

    s.studio = std::make_unique<Studio>(*s.desk, file);
    s.studio->remember("another content", "");
    s.screen->frame();
    CHECK(load_settings(file).content == "another content");
    CHECK(load_settings(file).gfx == "the pictures");
}

TEST_CASE("the question: the top folder is the answer to both, and the project is read")
{
    Question q;

    CHECK(q.screen.shows("cannot find the game's files"));
    CHECK_FALSE(q.named(q.elsewhere));
    CHECK(q.screen.shows("Neither the content nor the pictures are in " + q.elsewhere.string()));
    CHECK_FALSE(q.named(q.elsewhere / "nowhere"));
    CHECK(q.screen.shows("There is no folder"));
    REQUIRE(q.named(q.top));
    CHECK(Folders{q.project.content, q.project.gfx} == q.both);
    CHECK(q.project.map.chunk_files == 1);
    CHECK(q.project.files.all().size() == 1);
}

TEST_CASE("the question: the two folders may be named one after the other, and changed on the way")
{
    Question q;

    fs::create_directories(q.elsewhere / "old" / "map");
    fs::rename(q.gfx, q.elsewhere / "art");
    CHECK_FALSE(q.named(q.elsewhere / "old"));
    CHECK(q.screen.shows("The content is there. Where are the pictures?"));
    CHECK_FALSE(q.named(q.content)); /* rather this one */
    CHECK_FALSE(q.named(q.elsewhere));
    CHECK(q.screen.shows("Neither the content nor the pictures"));
    REQUIRE(q.named(q.elsewhere / "art"));
    CHECK(q.project.content == q.both.content);
    CHECK(q.project.gfx == (q.elsewhere / "art").string());
}

TEST_CASE("the question: a folder that leads to both takes the place of the one named before")
{
    Question q;

    fs::create_directories(q.elsewhere / "old" / "map");
    CHECK_FALSE(q.named(q.elsewhere / "old"));
    REQUIRE(q.named(q.top));
    CHECK(q.project.content == q.both.content);
}

TEST_CASE("the question: the pictures first")
{
    Question q;

    fs::rename(q.content, q.elsewhere / "world");
    CHECK_FALSE(q.named(q.gfx));
    CHECK(q.screen.shows("The pictures are there. Where is the content?"));
    REQUIRE(q.named(q.elsewhere / "world"));
    CHECK(q.project.content == (q.elsewhere / "world").string());
}

TEST_CASE("the question: a folder that was given stays, whatever is found beside the other")
{
    Checkout given;
    Folders known{(given.elsewhere / "world").string(), ""};
    Project project;
    std::string err;

    fs::create_directories(given.elsewhere / "world" / "map");
    std::ofstream(given.elsewhere / "world" / "map" / MAP_LEGEND_FILE) << legend_toml({{7, "things/lamp"}});
    std::ofstream(given.elsewhere / "world" / "map" / "00-00.toml") << ONE_CHUNK;

    AskProject question(project, known, nullptr);
    UiScreen screen(UiScreen::WHOLE, [&] { question.ask.frame(); }, 1000, 600);

    screen.type("##folder", given.top.string());
    REQUIRE(question.ask.answered);
    CHECK(Folders{project.content, project.gfx} == Folders{known.content, given.both.gfx});
}

TEST_CASE("the question: a project that can't be read is refused with the reason, and both are asked again")
{
    Question q;

    fs::create_directories(q.elsewhere / "broken" / "map");
    std::ofstream(q.elsewhere / "broken" / "map" / MAP_LEGEND_FILE) << legend_toml({{7, "things/lamp"}});
    std::ofstream(q.elsewhere / "broken" / "map" / "00-00.toml") << layer("sprite", 7, 32, 31);
    q.project.content = "as before";
    CHECK_FALSE(q.named(q.elsewhere / "broken"));
    fs::rename(q.gfx, q.elsewhere / "art");
    CHECK_FALSE(q.named(q.elsewhere / "art"));
    CHECK(q.screen.shows("00-00.toml"));
    CHECK(q.project.content == "as before");
    CHECK_FALSE(q.named(q.elsewhere / "art"));
    CHECK(q.screen.shows("Where is the content?"));
    REQUIRE(q.named(q.content));
    CHECK(q.project.gfx == (q.elsewhere / "art").string());
}
