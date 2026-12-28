/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Other pictures for a sprite that is there, and variants of one: the files, and the Art page's windows for them. */
#include "gfx/art_update.h"
#include "open_sprites.h"
#include "sitting.h"

namespace {

using Pictures = std::map<int, SDL_Surface *>;

/* a picture in one colour that is freed by itself */
struct Plain {
    SDL_Surface *surface;

    explicit Plain(int w = 32, int h = 32, Uint8 r = 200) : surface(blank(w, h))
    {
        paint(surface, 0, 0, w, h, r, 40, 90);
    }
    ~Plain()
    {
        SDL_DestroySurface(surface);
    }
    Plain(const Plain &) = delete;
    Plain &operator=(const Plain &) = delete;
};

/* where pictures can be loaded to; never shown */
struct Painter {
    SDL_Surface *screen = blank(64, 64);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(screen);

    Painter()
    {
        REQUIRE(renderer);
    }
    ~Painter()
    {
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(screen);
    }
    Painter(const Painter &) = delete;
    Painter &operator=(const Painter &) = delete;
};

/* the red of a file's middle, which tells the pictures apart */
int red_of(const fs::path &file)
{
    SDL_Surface *s = SDL_LoadPNG(file.string().c_str());
    Uint8 r = 0, g, b, a;

    REQUIRE_MESSAGE(s, file.string());
    SDL_ReadSurfacePixel(s, s->w / 2, s->h - 8, &r, &g, &b, &a);
    SDL_DestroySurface(s);
    return r;
}

/* the files are chosen in the dialog the window has opened */
void choose(ArtReplace &ui, const std::vector<std::string> &files)
{
    std::vector<const char *> list;

    for (const std::string &f : files) {
        list.push_back(f.c_str());
    }
    list.push_back(nullptr);
    FileDialog::done(ui.dialog.new_ticket(), list.data(), 0);
}

} // namespace

TEST_CASE("a picture in the place of another: the sprite keeps its name, its facts and its number")
{
    const SpriteFolder f("studio-test-replace");
    const Plain big(40, 40), small(32, 32, 100), huge(NEW_SPRITE_SIZE_MAX + 1, 32);
    std::vector<int> others;

    f.sprite(700, "things/lamp");
    f.sprite(701, "things/rug");
    f.facts("things/lamp", "flame = 12\n");
    f.sprite(710, "scenery/brick");
    f.sprite(711, "scenery/brick.low");
    Opened o(f);
    const auto replace = [&](const std::string &name, const Pictures &pictures) {
        return replace_pictures(o.files, o.library, Art(o.art(name)), pictures, others, o.err);
    };

    REQUIRE_MESSAGE(replace("lamp", {{700, big.surface}}), o.err);
    CHECK(others == std::vector<int>{700});
    CHECK(f.files() == Names{".removed/things/lamp.png", "scenery/brick.low.png", "scenery/brick.png",
                             "things/lamp.png", "things/lamp.toml", "things/rug.png"});
    CHECK(red_of(f.dir / "things/lamp.png") == 200);
    CHECK(red_of(f.dir / ".removed/things/lamp.png") == 10);
    CHECK(read_sprite_info(o.files.path(700)).w == 64); /* whole blocks, as a new one */
    CHECK(o.art("lamp").light.flame == 12);
    CHECK(o.name_of(700) == "things/lamp");
    CHECK_FALSE(o.files.changed());

    REQUIRE_MESSAGE(replace("lamp", {{700, small.surface}}), o.err); /* the one before is kept too */
    CHECK(red_of(f.dir / ".removed/things/lamp.png") == 10);
    CHECK(red_of(f.dir / ".removed/things/lamp.png.2") == 200);

    const auto long_ago = fs::file_time_type::clock::now() - std::chrono::hours(1);

    fs::last_write_time(f.dir / SPRITE_NUMBERS_FILE, long_ago);
    o.files.known();

    REQUIRE_MESSAGE(replace("brick", {{711, small.surface}}), o.err); /* one of several */
    CHECK(others == std::vector<int>{711});
    CHECK(fs::last_write_time(f.dir / SPRITE_NUMBERS_FILE) > long_ago); /* another program sees it by that */
    CHECK(red_of(f.dir / "scenery/brick.png") == 10);
    CHECK(red_of(f.dir / "scenery/brick.low.png") == 100);

    const Names before = f.files();

    CHECK_FALSE(replace("rug", {{701, huge.surface}}));
    CHECK(o.err.find("the limit is") != std::string::npos);
    CHECK(others.empty());
    CHECK(f.files() == before);
}

TEST_CASE("another picture of the ground is cut to the tile, and one of another size is refused")
{
    const SpriteFolder f("studio-test-replace-ground");
    const Plain square, wide(64, 32);
    std::vector<int> others;

    f.sprite(700, "ground/moss.1");
    f.sprite(701, "ground/moss.2");
    Opened o(f);
    const Art moss = o.art("moss");

    CHECK_FALSE(
            replace_pictures(o.files, o.library, moss, {{700, square.surface}, {701, wide.surface}}, others, o.err));
    CHECK(o.err.starts_with("A floor picture must be 32 x 32"));
    CHECK(f.files() == Names{"ground/moss.1.png", "ground/moss.2.png"});
    REQUIRE_MESSAGE(replace_pictures(o.files, o.library, moss, {{701, square.surface}}, others, o.err), o.err);
    CHECK(read_sprite_info(o.files.path(701)).coverage < 0.3f);
    CHECK(read_sprite_info(o.files.path(700)).coverage == 1);
}

TEST_CASE("a character's pictures by the numbers in their files' names: one it has, one it lacks, one without a place")
{
    const SpriteFolder f("studio-test-replace-character");
    const Plain picture;
    std::vector<int> others;

    f.sprite(64464, "characters/dwarf/stand/up");
    fs::create_directories(f.dir / "characters/dwarf/walk");
    write_test_png(f.dir / "characters/dwarf/walk/up.1.png", 32, 32, 10);
    Opened o(f);
    const Art dwarf = o.library.entries.at(0);
    const auto files = numbered_files(dwarf, {"/tmp/dwarf 064.png", "/tmp/065.png", "/tmp/notes.png"}, o.err);

    CHECK(files == std::map<int, std::string>{{64464 + 64, "/tmp/dwarf 064.png"}, {64464 + 65, "/tmp/065.png"}});
    REQUIRE_MESSAGE(replace_pictures(o.files, o.library, dwarf,
                                     {{64464 + 64, picture.surface}, {64464 + 65, picture.surface}}, others, o.err),
                    o.err);
    CHECK(others == std::vector<int>{64464 + 64, 64464 + 65});
    CHECK(f.files() == Names{".removed/characters/dwarf/walk/up.1.png", "characters/dwarf/stand/up.png",
                             "characters/dwarf/walk/up.1.png", "characters/dwarf/walk/up.2.png"});
    CHECK(o.files.has_file(64464 + 65));
    CHECK_FALSE(replace_pictures(o.files, o.library, dwarf, {{64464 + 3, picture.surface}}, others, o.err));
    CHECK(o.err.starts_with("Picture 3 has no place"));
    REQUIRE(replace_pictures(o.files, o.library, dwarf, {{64464, picture.surface}}, others, o.err));
    CHECK(red_of(f.dir / "characters/dwarf/stand/up.png") == 200);
}

TEST_CASE("a variant has the pictures and the facts of its base, and new ones of its own leave the base as it is")
{
    const SpriteFolder f("studio-test-variant");
    const Plain red, dark(32, 32, 100);
    std::vector<int> others;

    f.sprite(700, "scenery/brick");
    f.sprite(701, "scenery/brick.low");
    f.facts("scenery/brick", "blocks = \"way\"\n");
    Opened o(f);

    CHECK(variant_name(o.files, o.art("brick")) == "brick_2");
    CHECK(add_variant(o.files, o.library, Art(o.art("brick")), "Brick", o.err) == -1);
    CHECK(o.err == "There is already a sprite scenery/brick.");
    CHECK(add_variant(o.files, o.library, Art(o.art("brick")), " ", o.err) == -1);
    CHECK(o.err == "Enter a name.");
    const int first = add_variant(o.files, o.library, Art(o.art("brick")), "Old/Snowy brick", o.err);

    REQUIRE_MESSAGE(first > 0, o.err);
    CHECK(f.files() ==
          Names{"scenery/brick.low.png", "scenery/brick.png", "scenery/brick.toml", "scenery/old/snowy_brick.toml"});
    CHECK(f.text("scenery/old/snowy_brick") == "variant_of = \"scenery/brick\"\n");
    CHECK(o.name_of(first) == "scenery/old/snowy_brick");
    CHECK(o.files.sprites().low(first) == first + 1);
    CHECK(o.files.sprites().file(first + 1) == "scenery/brick.low");
    CHECK(o.art("old/snowy_brick").blocks == MF_MOVEBLOCK);

    REQUIRE_MESSAGE(
            replace_pictures(o.files, o.library, Art(o.art("old/snowy_brick")), {{first, red.surface}}, others, o.err),
            o.err);
    CHECK(others == std::vector<int>{first});
    CHECK(red_of(f.dir / "scenery/old/snowy_brick.png") == 200);
    CHECK(red_of(f.dir / "scenery/brick.png") == 10);
    CHECK_FALSE(fs::exists(f.dir / ".removed"));

    /* what it has from its base changes with it */
    REQUIRE(replace_pictures(o.files, o.library, Art(o.art("brick")), {{700, dark.surface}, {701, dark.surface}},
                             others, o.err));
    CHECK(others == std::vector<int>{700, 701, first + 1});

    Art own = o.art("old/snowy_brick");

    own.blocks = MF_MOVEBLOCK | MF_SIGHTBLOCK;
    REQUIRE_MESSAGE(save_art(o.files, o.library, own, first, o.err), o.err);
    CHECK(f.text("scenery/old/snowy_brick").starts_with("variant_of = \"scenery/brick\"\nblocks = "));
    CHECK(f.text("scenery/brick") == "blocks = \"way\"\n");

    REQUIRE_MESSAGE(rename_art(o.files, o.library, Art(o.art("brick")), "stone", o.err), o.err);
    CHECK(f.text("scenery/old/snowy_brick").starts_with("variant_of = \"scenery/stone\"\n"));
    CHECK_FALSE(remove_art(o.files, o.library, Art(o.art("stone")), o.err)); /* its variant needs it */
    REQUIRE_MESSAGE(remove_art(o.files, o.library, Art(o.art("old/snowy_brick")), o.err), o.err);
    CHECK(o.files.has_file(700));
    CHECK(o.files.has_file(701));
    CHECK_FALSE(o.files.has_file(first));
}

TEST_CASE("a character's variant is a character with a title of its own, and nothing Sprite Studio draws")
{
    const SpriteFolder f("studio-test-variant-character");
    const Plain red;
    std::vector<int> others;

    f.sprite(64464, "characters/dwarf/stand/up");
    f.facts("characters/dwarf/dwarf", "title = \"Old dwarf\"\nfigure = \"old_dwarf\"\n");
    Opened o(f);

    CHECK(variant_name(o.files, o.art("Old dwarf")) == "Old dwarf 2");
    const int first = add_variant(o.files, o.library, Art(o.art("Old dwarf")), "Old dwarf 2", o.err);

    REQUIRE_MESSAGE(first == 63440, o.err);
    CHECK(f.text("characters/old_dwarf_2/old_dwarf_2") ==
          "variant_of = \"characters/dwarf\"\ntitle = \"Old dwarf 2\"\n");
    CHECK(o.files.sprites().file(first) == "characters/dwarf/stand/up");
    CHECK(o.art("Old dwarf 2").figure.empty());
    CHECK(o.art("Old dwarf").figure == "old_dwarf");
    CHECK(variant_name(o.files, o.art("Old dwarf")) == "Old dwarf 3");
    REQUIRE(replace_pictures(o.files, o.library, Art(o.art("Old dwarf 2")), {{first, red.surface}}, others, o.err));
    CHECK(o.files.sprites().file(first) == "characters/old_dwarf_2/stand/up");
    CHECK(o.files.sprites().file(64464) == "characters/dwarf/stand/up");
}

TEST_CASE("the Art page: files are chosen for pictures, seen beside the old ones and only then replace them")
{
    const SpriteFolder f("studio-test-replace-page");
    const Scratch chosen("studio-test-replace-files");
    const std::string one = (chosen.dir / "a.png").string(), two = (chosen.dir / "b.png").string();
    const Painter painter;
    Sitting s(Workspace::Art, "", painter.renderer);
    std::string err;
    ArtReplace &window = s.desk->art.replace;

    f.sprite(700, "things/gate.shut");
    f.sprite(701, "things/gate.open");
    f.sprite(710, "things/rug");
    f.facts("things/gate", "shows = \"shut\"\n");
    write_test_png(one, 32, 32, 100);
    write_test_png(two, 64, 32, 200);
    s.project.gfx = f.dir.string();
    REQUIRE(s.project.load_art(err));
    s.screen->frame();
    REQUIRE(s.desk->store.get(701));
    CHECK(s.desk->store.get(701)->w == 32);
    s.screen->click("gate");
    s.screen->click("Replace pictures...");
    s.screen->frame();
    CHECK(s.screen->shows("things/gate.open"));
    window.choosing = 1;
    choose(window, {one, two});
    s.screen->frame();
    CHECK(s.screen->shows("2 files for 1 picture."));
    choose(window, {one});
    s.screen->frame();
    CHECK(s.screen->has("Replace 1 picture"));
    CHECK_FALSE(fs::exists(f.dir / ".removed")); /* nothing is written yet */
    window.choosing = 0;
    choose(window, {one, two});
    s.screen->frame();
    s.screen->click("Replace 2 pictures");
    s.screen->frame();
    CHECK(red_of(f.dir / "things/gate.shut.png") == 100);
    CHECK(red_of(f.dir / "things/gate.open.png") == 200);
    CHECK(s.desk->store.get(701)->w == 64); /* read again */
    CHECK_FALSE(s.screen->has("Cancel"));
    REQUIRE(s.desk->art.selected >= 0);
    CHECK(s.project.art.entries[(size_t)s.desk->art.selected].name == "gate");

    /* the dialog opened for one sprite answers when another one's window is open */
    void *const late = window.dialog.new_ticket();
    const char *const list[] = {one.c_str(), nullptr};

    s.screen->click("rug");
    s.screen->click("Replace pictures...");
    FileDialog::done(late, list, 0);
    s.screen->frame();
    CHECK_FALSE(s.screen->has("Replace 1 picture"));
    choose(window, {f.dir.string() + "/none.png"});
    s.screen->frame();
    CHECK(s.screen->shows("cannot be read as a PNG picture"));
    s.screen->click("Cancel");
    s.screen->frame();
    CHECK(window.rows.empty());
    CHECK(red_of(f.dir / "things/rug.png") == 10);
}

TEST_CASE("the Art page: a character's files go to the pictures their names tell")
{
    const SpriteFolder f("studio-test-replace-set");
    const Scratch chosen("studio-test-replace-set-files");
    Sitting s(Workspace::Art);
    std::string err;

    f.sprite(64464, "characters/dwarf/stand/up");
    f.facts("characters/dwarf/dwarf", "title = \"Dwarf\"\n");
    f.sprite(63440, "characters/elf/stand/up");
    f.facts("characters/elf/elf", "title = \"Elf\"\nfigure = \"elf\"\n");
    write_test_png(chosen.dir / "064.png", 32, 32, 200);
    s.project.gfx = f.dir.string();
    REQUIRE(s.project.load_art(err));
    s.screen->frame();
    s.screen->click("Elf");
    s.screen->click("Replace pictures..."); /* Sprite Studio draws it: its next export would take them back */
    s.screen->frame();
    CHECK_FALSE(s.screen->has("Choose files..."));
    s.screen->click("Dwarf");
    s.screen->click("Replace pictures...");
    s.screen->frame();
    CHECK(s.screen->has("Choose files..."));
    choose(s.desk->art.replace, {(chosen.dir / "064.png").string()});
    s.screen->frame();
    CHECK(s.screen->shows("walk/up.1"));
    s.screen->click("Replace 1 picture");
    s.screen->frame();
    CHECK(red_of(f.dir / "characters/dwarf/walk/up.1.png") == 200);
}

TEST_CASE("the Art page: a variant is made, chosen and offered for the map")
{
    const SpriteFolder f("studio-test-variant-page");
    Sitting s(Workspace::Art);
    std::string err;

    f.sprite(700, "things/lamp");
    s.project.gfx = f.dir.string();
    REQUIRE(s.project.load_art(err));
    s.screen->frame();
    s.screen->type("##artfilter", "lam");
    s.screen->click("lamp");
    s.screen->click("Create variant...");
    s.screen->frame();
    s.screen->type("##Name in things", "lamp");
    s.screen->click("Create");
    s.screen->frame();
    CHECK(s.screen->shows("There is already a sprite things/lamp."));
    s.screen->type("##Name in things", "Blue torch");
    s.screen->click("Create");
    s.screen->frame();
    REQUIRE(s.desk->art.selected >= 0);
    CHECK(s.project.art.entries[(size_t)s.desk->art.selected].name == "blue_torch");
    CHECK(s.screen->has("blue_torch")); /* in the list too, whatever was searched for */
    CHECK(s.screen->shows("A variant of things/lamp"));
    s.screen->click("Replace pictures...");
    s.screen->frame();
    CHECK(s.screen->shows("the pictures of things/lamp stay as they are"));
    s.screen->click("Cancel");
    s.screen->frame();
    CHECK(s.desk->panels.shelf.folder_of(FIRST_NEW_SPRITE) == "things"); /* the pickers have it */
    s.desk->art.uses_at = 0;                                             /* it looks twice a second */
    s.screen->click("lamp");
    s.screen->frame();
    CHECK(s.screen->shows("The sprite things/blue_torch, its variant"));
}

TEST_CASE("the Art page: a character is copied, and nothing there calls the copy a variant")
{
    const SpriteFolder f("studio-test-copy-page");
    Sitting s(Workspace::Art);
    std::string err;

    f.sprite(64464, "characters/dwarf/stand/up");
    f.facts("characters/dwarf/dwarf", "title = \"Dwarf\"\n");
    s.project.gfx = f.dir.string();
    REQUIRE(s.project.load_art(err));
    s.screen->frame();
    s.screen->click("Dwarf");
    CHECK_FALSE(s.screen->has("Create variant..."));
    s.screen->click("Copy character as...");
    s.screen->frame();
    CHECK(s.screen->shows("A character of its own that looks like Dwarf"));
    s.screen->click("Copy");
    s.screen->frame();
    REQUIRE(s.desk->art.selected >= 0);
    CHECK(s.project.art.entries[(size_t)s.desk->art.selected].name == "Dwarf 2");
    CHECK(s.screen->shows("A copy of characters/dwarf"));
    s.screen->click("Replace pictures...");
    s.screen->frame();
    CHECK(s.screen->shows("It is a copy: the pictures of characters/dwarf stay as they are"));
    s.screen->click("Cancel");
    s.desk->art.uses_at = 0;
    s.screen->click("Dwarf");
    s.screen->frame();
    CHECK(s.screen->shows("The sprite characters/dwarf_2, its copy"));
    CHECK_FALSE(s.screen->shows("variant"));
}

TEST_CASE("a replaced picture is drawn to the end of the frame, the new one from the next on")
{
    const SpriteFolder f("studio-test-replace-frame");
    const Painter painter;
    Project project;
    std::string err;

    f.sprite(700, "things/lamp");
    f.sprite(701, "things/rug");
    project.gfx = f.dir.string();
    REQUIRE(project.load_art(err));
    village(project.map);
    Desk desk(project, nullptr, painter.renderer);

    while (!desk.overview.done()) {
        SDL_Delay(1);
    }
    REQUIRE(desk.store.get(700)->w == 32);
    const SDL_Texture *const rug = desk.store.get(701)->texture;

    write_test_png(f.dir / "things/lamp.png", 64, 32, 10);
    desk.art_env().repainted({700});
    CHECK(desk.store.get(700)->w == 32);
    desk.follow_art();
    CHECK(desk.store.get(700)->w == 64);
    CHECK(desk.store.get(701)->texture == rug); /* the others are not read again */
    write_test_png(f.dir / "things/lamp.png", 32, 32, 10);
    desk.follow_art();
    CHECK(desk.store.get(700)->w == 64); /* nor is this one, once is enough */
}
