/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Pictures: the sprite files, imports, other clients' packs, the art library and fitting. */
#include "sitting.h"

TEST_CASE("the sprite files are found and a sprite's size and colour are read")
{
    SpriteFiles files;
    std::string err;

    REQUIRE(files.scan(GFX, err));
    CHECK(files.all().size() > 10000);
    CHECK(files.path(0) == "");
    CHECK(files.path(99999) == "");
    const SpriteInfo floor = read_sprite_info(files.path(1008));

    REQUIRE(floor.ok);
    CHECK(floor.w == 32);
    CHECK(floor.h == 32);
    CHECK(floor.coverage > 0.2f); /* the diamond: a quarter of the box */
    CHECK(floor.coverage < 0.3f);
    const SpriteInfo tall = read_sprite_info(files.path(1156));

    CHECK(tall.w == 32);
    CHECK(tall.h == 64);
    CHECK_FALSE(read_sprite_info("/nonexistent.png").ok);
}

TEST_CASE("sprite usage lists the sprites by how often the map uses them")
{
    MapData map;

    map.tiles[0].sprite = 7;
    map.tiles[1].sprite = 7;
    map.tiles[2].sprite = 3;
    map.tiles[3].fsprite = 9;
    std::vector<SpriteUse> floors, fsprites, decors;

    sprite_usage(map, floors, fsprites, decors);
    REQUIRE(floors.size() == 2);
    CHECK(floors[0].sprite == 7);
    CHECK(floors[0].count == 2);
    CHECK(floors[1].sprite == 3);
    REQUIRE(fsprites.size() == 1);
    CHECK(fsprites[0].sprite == 9);
}

TEST_CASE("the file name part of a record's name follows the server's rule")
{
    CHECK(record_slug("Fire in Bowl") == "fire-in-bowl");
    CHECK(record_slug("  Black Stronghold (iron) Door!! ") == "black-stronghold-iron-door");
    CHECK(record_slug("") == "unnamed");
    CHECK(record_slug("\xe4\xf6") == "unnamed");
    CHECK(record_slug("abcdefghijklmnopqrstuvwxyz0123456789").size() == 30);
}

TEST_CASE("moving a selection takes only the chosen part of each tile: the wall or the floor, not both")
{
    MapData map;
    std::string load_err;

    village(map);
    Editor ed(map);
    Tile &a = map.tiles[(size_t)(10 + 10 * MAP_SIZE)];

    a.sprite = 11;
    a.fsprite = 22;
    a.flags = 3 | 8; /* blocks the way and the sight, and one more flag that is not the wall's */
    a.zone = 4;
    map.tiles[(size_t)(11 + 10 * MAP_SIZE)].sprite = 99; /* the floor the wall moves onto */
    Selection sel;

    sel.tiles.insert(10 + 10 * MAP_SIZE);
    SelectMask mask;

    mask.items = mask.npcs = false;
    mask.parts = PART_FSPRITE;
    std::string err;

    REQUIRE(ed.move_selection(sel, 1, 0, err, mask));
    const Tile &from = map.at(10, 10), &to = map.at(11, 10);

    CHECK(from.fsprite == 0);
    CHECK(from.sprite == 11); /* the floor stays */
    CHECK(from.flags == 8);   /* the wall's blocking flags go with it, the other flag stays */
    CHECK(from.zone == 4);
    CHECK(to.fsprite == 22);
    CHECK(to.sprite == 99); /* the floor it landed on stays */
    CHECK((to.flags & 3) == 3);
    CHECK(ed.history.undo());
    CHECK(map.at(10, 10).fsprite == 22);
    CHECK(map.at(11, 10).fsprite == 0);
    /* the floor alone */
    mask.parts = PART_FLOOR;
    REQUIRE(ed.move_selection(sel, 1, 0, err, mask));
    CHECK(map.at(10, 10).sprite == 0);
    CHECK(map.at(10, 10).fsprite == 22);
    CHECK(map.at(11, 10).sprite == 11);
}

TEST_CASE("sprites are told apart: world sprites in use, interface sprites, character sheets")
{
    MapData map;

    village(map);
    SpriteKinds kinds;

    kinds.build(map);
    CHECK(kinds.of(1008) == SpriteKind::Used);   /* the grass */
    CHECK(kinds.of(1156) == SpriteKind::Used);   /* a wall */
    CHECK(kinds.of(16510) == SpriteKind::Used);  /* the fire in a bowl: an item */
    CHECK(kinds.of(130) == SpriteKind::Used);    /* the sword: only a template */
    CHECK(kinds.of(5) == SpriteKind::Interface); /* nothing in the village uses it */
    CHECK(kinds.of(2000) == SpriteKind::Character);
    CHECK(kinds.of(2000 + 800) == SpriteKind::Character);
    CHECK(kinds.of(FIRST_NEW_SPRITE + 1000) == SpriteKind::Spare);
    CHECK(kinds.of(FIRST_NEW_SPRITE - 1) == SpriteKind::Interface);
}

TEST_CASE("sprites of the game's content: the pickers offer the used ones, more on request, never all of the files")
{
    MapData map;
    SpriteFiles files;
    SpriteKinds kinds;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    REQUIRE(files.scan(GFX, err));
    kinds.build(map);
    const std::vector<int> used = kinds.used(files.all()), items = kinds.usable(files.all()),
                           every = kinds.not_character(files.all());

    CHECK_FALSE(used.empty());
    CHECK(items.size() >= used.size());
    CHECK(every.size() > items.size()); /* the interface pictures and the unused ones */
    CHECK(every.size() < files.all().size());
}

TEST_CASE("fitting art: whole blocks, a keyed background, one offset for every frame")
{
    std::string err;
    SDL_Surface *one = blank(100, 80), *two = blank(100, 80);

    for (SDL_Surface *s : {one, two}) {
        paint(s, 0, 0, 100, 80, 255, 0, 255); /* a flat background */
    }
    paint(one, 40, 20, 10, 40, 200, 10, 10);
    paint(two, 45, 20, 10, 40, 10, 200, 10); /* the second frame has moved 5 to the right */
    FitOptions opt;

    opt.key = true;
    opt.trim = true;
    std::vector<SDL_Surface *> out = fit_frames({one, two}, opt, 512, err);

    REQUIRE(out.size() == 2);
    CHECK(out[0]->w == 32);
    CHECK(out[0]->h == 64);
    CHECK(out[1]->w == out[0]->w);
    /* together they are 15 wide and stand on the bottom middle; the step between them stays */
    CHECK(alpha_at(out[0], 8, 63) == 255);
    CHECK(alpha_at(out[0], 7, 63) == 0);
    CHECK(alpha_at(out[1], 13, 63) == 255);
    CHECK(alpha_at(out[1], 12, 63) == 0);
    free_frames(out);

    opt.height = 20; /* half as high */
    out = fit_frames({one, two}, opt, 512, err);
    REQUIRE(out.size() == 2);
    CHECK(out[0]->h == 32);
    CHECK(alpha_at(out[0], 16, 31 - 19) + alpha_at(out[0], 13, 31 - 19) > 0);
    CHECK(alpha_at(out[0], 16, 31 - 21) == 0);
    free_frames(out);

    opt = FitOptions();
    opt.key = true;
    out = fit_frames({one}, opt, 512, err); /* not trimmed: it keeps its place from the bottom middle */
    REQUIRE(out.size() == 1);
    CHECK(out[0]->w == 32);
    CHECK(out[0]->h == 64);
    CHECK(alpha_at(out[0], 16 - 10, 64 - 80 + 20) == 255);
    free_frames(out);
    opt.tolerance = 255;
    CHECK(fit_frames({one}, opt, 512, err).empty()); /* everything is background */
    CHECK_FALSE(err.empty());
    SDL_DestroySurface(one);
    SDL_DestroySurface(two);
}

TEST_CASE("a floor tile keeps the game's diamond; a lowered wall keeps its foot")
{
    std::string err;
    SDL_Surface *square = blank(32, 32);

    paint(square, 0, 0, 32, 32, 90, 90, 90);
    SDL_Surface *floor = floor_tile(square, err);

    REQUIRE(floor);
    int lit = 0;

    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            lit += alpha_at(floor, x, y) != 0;
        }
    }
    CHECK(lit == 256); /* 4, 8 .. 32 .. 4 over rows 17 to 31 */
    CHECK(alpha_at(floor, 14, 17));
    CHECK_FALSE(alpha_at(floor, 13, 17));
    CHECK(alpha_at(floor, 0, 24));
    CHECK_FALSE(alpha_at(floor, 16, 16));
    SDL_Surface *wrong = blank(64, 64);

    CHECK_FALSE(floor_tile(wrong, err));
    SDL_Surface *wall = blank(64, 96);

    paint(wall, 0, 0, 64, 96, 1, 2, 3);
    SDL_Surface *low = lowered(wall, 20);

    REQUIRE(low);
    CHECK(low->w == 64);
    CHECK(low->h == 32);
    CHECK(alpha_at(low, 0, 31));
    CHECK(alpha_at(low, 0, 12));
    CHECK_FALSE(alpha_at(low, 0, 11));
    for (SDL_Surface *s : {square, floor, wrong, wall, low}) {
        SDL_DestroySurface(s);
    }
}

TEST_CASE("a character's frames: 392 pictures at the offsets the client draws")
{
    const std::vector<int> &offsets = character_offsets();

    REQUIRE(offsets.size() == 392);
    CHECK(offsets.back() == 447);
    CHECK(std::adjacent_find(offsets.begin(), offsets.end()) == offsets.end());
    /* the ratling warrior's pictures in the game are exactly these */
    SpriteFiles files;
    std::string err;

    REQUIRE(files.scan(GFX, err));
    std::vector<int> have;

    for (int k = 0; k < CHARACTER_BLOCK; k++) {
        if (files.has_file(14288 + k)) {
            have.push_back(k);
        }
    }
    CHECK(have == offsets);
}

namespace {

/* a folder of sprites, each picture a plain one unless a test paints it */
struct SpriteFolder : Scratch {
    explicit SpriteFolder(const char *name) : Scratch(name)
    {}
    void sprite(int number, const std::string &name, int w = 32, int h = 32, Uint8 r = 10) const
    {
        write_test_png(new_sprite(dir, number, name), w, h, r);
    }
    void facts(const std::string &name, const std::string &lines) const
    {
        std::ofstream(dir / (name + ".toml")) << lines;
    }
    std::string text(const std::string &name) const
    {
        return slurp(dir / (name + ".toml"));
    }
    /* every file of it but the numbers, sorted */
    std::vector<std::string> files() const
    {
        std::vector<std::string> out;

        for (const auto &e : fs::recursive_directory_iterator(dir)) {
            if (e.is_regular_file() && e.path().filename() != SPRITE_NUMBERS_FILE) {
                out.push_back(fs::relative(e.path(), dir).generic_string());
            }
        }
        std::ranges::sort(out);
        return out;
    }
};

/* Studio with such a folder open */
struct Opened {
    SpriteFiles files;
    ArtLibrary library;
    std::string err;

    explicit Opened(const SpriteFolder &folder)
    {
        REQUIRE_MESSAGE(files.scan(folder.dir.string(), err), err);
        library.read(files.sprites());
    }
    const Art &art(const std::string &name) const
    {
        const auto at = std::ranges::find(library.entries, name, &Art::name);

        REQUIRE_MESSAGE(at != library.entries.end(), name);
        return *at;
    }
    std::string name_of(int number) const
    {
        const SpritePicture *p = files.sprites().picture(number);

        return p ? p->name : "";
    }
};

using Names = std::vector<std::string>;

} // namespace

TEST_CASE("the art library: a sprite is an asset with the numbers its pictures have, by name")
{
    const SpriteFolder f("studio-test-art");

    f.sprite(700, "things/lamps/old");
    f.facts("things/lamps/old", "light = \"no shadow\"\nflame = 12\n");
    f.sprite(710, "things/gate.shut");
    f.sprite(711, "things/gate.open");
    f.facts("things/gate", "shows = \"shut\"\nlight = \"door north-south\"\nopen.light = \"thing\"\n");
    f.sprite(720, "scenery/brick");
    f.sprite(721, "scenery/brick.low");
    f.facts("scenery/brick", "blocks = \"way\"\n");
    for (int i = 0; i < 8; i++) {
        f.sprite(750 + i, std::string("things/fire") + (i % 2 ? ".low." : ".") + std::to_string(i / 2 + 1));
    }
    f.facts("things/fire", "plays = 2\n");
    f.sprite(760, "items/ring");
    f.sprite(770, "items/ring.active.1");
    f.sprite(771, "items/ring.active.2");
    f.sprite(780, "ground/moss.1");
    f.sprite(790, "ground/moss.2"); /* a later one of a row is no asset, nor is a lowered one */
    f.sprite(795, "things/wall.low");
    f.sprite(796, "icons/spell");
    f.sprite(64464, "characters/dwarf/stand/up");
    f.facts("characters/dwarf/dwarf", "title = \"Old Dwarf\"\nfigure = \"old_dwarf\"\n");
    const Opened o(f);
    Names names;

    for (const Art &a : o.library.entries) {
        names.push_back(a.name);
    }
    CHECK(names == Names{"brick", "fire", "gate", "lamps/old", "moss", "Old Dwarf", "ring", "ring.active"});
    CHECK(o.art("brick").kind == ArtKind::Wall);
    CHECK(o.art("brick").count == 2);
    CHECK(o.art("brick").blocks == MF_MOVEBLOCK);
    CHECK(o.art("fire").status == 2);
    CHECK(o.art("fire").count == 8);
    CHECK(o.art("gate").status == ART_PAIR);
    CHECK(o.art("gate").light.form == ArtForm::DoorX);
    CHECK(o.art("lamps/old").kind == ArtKind::Object);
    CHECK(o.art("lamps/old").light.flame == 12);
    CHECK(o.art("lamps/old").sprite == "things/lamps/old");
    CHECK(o.art("moss").kind == ArtKind::Floor);
    CHECK(o.art("moss").count == 1);
    CHECK(o.art("Old Dwarf").kind == ArtKind::Character);
    CHECK(o.art("Old Dwarf").count == CHARACTER_BLOCK);
    CHECK(o.art("Old Dwarf").figure == "old_dwarf");
    CHECK(o.art("ring").count == 1);
    CHECK(o.art("ring.active").first == 770);
    CHECK(o.art("ring.active").status == 0); /* its pictures are a row, not a pair */
    CHECK(o.library.at(711) == &o.art("gate"));
    CHECK(o.library.at(64464 + 1023) == &o.art("Old Dwarf"));
    CHECK_FALSE(o.library.at(796));
}

TEST_CASE("the numbers of the sprites that are there are not given out")
{
    const SpriteFolder f("studio-test-art-numbers");

    f.sprite(FIRST_NEW_SPRITE, "things/lamp");
    f.sprite(FIRST_NEW_SPRITE + 2, "things/rug"); /* a gap of one number is too small for two pictures */
    f.sprite(63440, "characters/ghost/stand/up");
    const Opened o(f);

    CHECK(o.files.next_run(1) == FIRST_NEW_SPRITE + 1);
    CHECK(o.files.next_run(2) == FIRST_NEW_SPRITE + 3);
    CHECK(o.files.next_character() == 64464);
    f.sprite(64464, "characters/golem/stand/up");
    CHECK(Opened(f).files.next_character() == 62416);
}

TEST_CASE("Studio knows when another program has changed the sprites, and changes nothing by what it knew before")
{
    const SpriteFolder f("studio-test-art-changed");
    int minutes = 0;
    const auto written = [&] { /* two writes at once can have the same time */
                               fs::last_write_time(f.dir / SPRITE_NUMBERS_FILE,
                                                   fs::file_time_type::clock::now() + std::chrono::minutes(++minutes));
    };

    f.sprite(700, "things/lamp");
    Opened o(f);

    CHECK_FALSE(SpriteFiles().changed()); /* none was read */
    CHECK_FALSE(o.files.changed());
    f.sprite(701, "things/rug");
    written();
    CHECK(o.files.changed());
    CHECK_FALSE(rename_art(o.files, o.library, o.art("lamp"), "lantern", o.err));
    CHECK(o.err.find("Another program") != std::string::npos);
    CHECK(f.files() == Names{"things/lamp.png", "things/rug.png"});
    REQUIRE(o.files.scan(f.dir.string(), o.err));
    CHECK_FALSE(o.files.changed());
    CHECK(rename_art(o.files, o.library, o.art("lamp"), "lantern", o.err)); /* its own writing is no news */
    CHECK_FALSE(o.files.changed());
    written();
    o.files.known();
    CHECK_FALSE(o.files.changed());
}

TEST_CASE("the sets of numbers that are free for a character")
{
    const std::vector<int> all = free_character_sets([](int) { return false; });

    CHECK(all.size() == 30);
    CHECK(all.front() == 64464);
    CHECK(all.back() == 34768); /* the first of the new numbers */
    CHECK(free_character_sets([](int nr) { return nr == 64464 + 1023 || nr == 62416; }) == [&] {
        std::vector<int> two_less = all;

        std::erase(two_less, 64464);
        std::erase(two_less, 62416);
        return two_less;
    }());
    CHECK(free_character_sets([](int) { return true; }).empty());
}

TEST_CASE("the game's scenery, doors and lamps are declared, so the light knows what they are")
{
    MapData map;
    SpriteFiles files;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    REQUIRE(files.scan(GFX, err));
    const auto light = [&files](int nr) {
        const SpritePicture *p = files.sprites().picture(nr);

        return p ? p->facts.light : ArtLight();
    };
    std::set<int> elsewhere;

    for (const Tile &t : map.tiles) {
        const SpritePicture *p = files.sprites().picture(t.fsprite);

        if (t.fsprite && (!p || !(p->name.starts_with("scenery/") || p->name.starts_with("things/")))) {
            elsewhere.insert(t.fsprite);
        }
    }
    CHECK(elsewhere == std::set<int>()); /* what stands on the map and is neither scenery nor a thing */
    std::set<int> doors, dark;

    for (const PlacedItem &it : map.items) {
        const auto number = [&it](const char *key, size_t i) {
            const TomlValue *v = toml_find(it.table, key); /* (its kind's fields are in it) */

            return !v                                  ? 0
                   : v->type != TomlValue::Type::array ? (int)v->integer
                   : i < v->array.size()               ? (int)v->array[i].integer
                                                       : 0;
        };
        const int shut = number("sprite", 0);

        /* (a barred one is a fence: the light falls through it) */
        if (number("driver", 0) == IDR_DOOR && number("flags", 0) & IF_SIGHTBLOCK &&
            light(shut).form == ArtForm::Thing) {
            doors.insert(shut);
        }
        for (size_t i = 0; i < 2; i++) {
            const int nr = number("sprite", i) ? number("sprite", i) : shut;

            if (number("light", i) > 0 && nr && light(nr).flame < 0) {
                dark.insert(nr);
            }
        }
    }
    CHECK(doors == std::set<int>()); /* doors that block the sight and are only a thing to the light */
    CHECK(dark == std::set<int>());  /* lamps whose flame has no place */
}

TEST_CASE("added art gets the name that was typed, numbers in a row, and can be taken out again")
{
    const SpriteFolder f("studio-test-art-add"), from("studio-test-art-add-from");

    f.sprite(1, "things/rug");
    f.sprite(FIRST_NEW_SPRITE + 1, "things/vase");      /* a gap of one number is too small for two pictures */
    write_test_png(from.dir / "sheet.png", 64, 32, 90); /* two 32 x 32 cells */
    Opened o(f);
    std::vector<SDL_Surface *> pics = read_sheet((from.dir / "sheet.png").string(), 2, 1, o.err);

    REQUIRE(pics.size() == 2);
    Art art;

    art.name = "Lamps/Old Lamp!";
    art.status = ART_PAIR;
    REQUIRE(add_art(o.files, o.library, art, pics, o.err) == FIRST_NEW_SPRITE + 2);
    CHECK(o.name_of(FIRST_NEW_SPRITE + 2) == "things/lamps/old_lamp");
    CHECK(o.name_of(FIRST_NEW_SPRITE + 3) == "things/lamps/old_lamp.active");
    CHECK(o.art("lamps/old_lamp").count == 2);
    CHECK(o.art("lamps/old_lamp").status == ART_PAIR);
    CHECK_FALSE(fs::exists(f.dir / "things/lamps/old_lamp.toml"));                  /* it is what every thing is */
    REQUIRE(add_art(o.files, o.library, art, pics, o.err) == FIRST_NEW_SPRITE + 4); /* the name is taken */
    CHECK(o.name_of(FIRST_NEW_SPRITE + 4) == "things/lamps/old_lamp_2");
    REQUIRE(remove_art(o.files, o.library, o.art("lamps/old_lamp"), o.err));
    CHECK(o.library.entries.size() == 3);
    CHECK_FALSE(o.files.has_file(FIRST_NEW_SPRITE + 2));
    CHECK(o.files.next_run(2) == FIRST_NEW_SPRITE + 2);
    CHECK(fs::exists(f.dir / ".removed/things/lamps/old_lamp.active.png"));
    CHECK(add_art(o.files, o.library, art, {}, o.err) == -1);
    art.name = "!?";
    CHECK(add_art(o.files, o.library, art, pics, o.err) == -1);
    CHECK(o.err == "Enter a name.");
    free_frames(pics);
}

TEST_CASE("what kind of art is added says what its pictures are called and what its file says")
{
    const SpriteFolder f("studio-test-art-kinds");

    f.sprite(1, "things/rug");
    Opened o(f);
    std::vector<SDL_Surface *> pics;

    for (int i = 0; i < 8; i++) {
        pics.push_back(blank(32, 32));
    }
    const auto added = [&](Art art, size_t count) {
        const int first = add_art(o.files, o.library, art, {pics.begin(), pics.begin() + (int)count}, o.err);
        Names names;

        REQUIRE_MESSAGE(first > 0, o.err);
        for (int i = 0; i < (int)count; i++) {
            names.push_back(o.name_of(first + i));
        }
        return names;
    };

    CHECK(added({"Moss", ArtKind::Floor}, 1) == Names{"ground/moss"});
    CHECK(added({"Mud", ArtKind::Floor}, 3) == Names{"ground/mud.1", "ground/mud.2", "ground/mud.3"});
    CHECK(added({"Oak", ArtKind::Wall, 0, 0, 0, MF_MOVEBLOCK}, 2) == Names{"scenery/oak", "scenery/oak.low"});
    CHECK(f.text("scenery/oak") == "blocks = \"way\"\n");
    CHECK(added({"Hedge", ArtKind::Wall, 0, 0, 0, MF_SIGHTBLOCK}, 4) ==
          Names{"scenery/hedge_1", "scenery/hedge_1.low", "scenery/hedge_2", "scenery/hedge_2.low"});
    CHECK(f.text("scenery/hedge_1") == "blocks = \"sight\"\n");
    CHECK(f.text("scenery/hedge_2") == "blocks = \"sight\"\n");

    const int table = add_art(o.files, o.library, {"Desk", ArtKind::Wall}, {pics[0], pics[1]}, o.err, 1);
    CHECK(o.name_of(table) == "scenery/desk_1");
    CHECK(o.name_of(table + 1) == "scenery/desk_2");
    CHECK(o.files.sprites().low(table) == table);
    CHECK(o.name_of(add_art(o.files, o.library, {"Bench", ArtKind::Wall}, {pics[0]}, o.err, 1)) == "scenery/bench");
    CHECK(added({"Fire", ArtKind::Object, 0, 0, 2, 0, {ArtForm::Thing, 9}}, 4) ==
          Names{"things/fire.1", "things/fire.2", "things/fire.3", "things/fire.4"});
    CHECK(f.text("things/fire") == "flame = 9\nplays = 2\n");
    CHECK(o.art("fire").status == 2);
    CHECK(added({"Gate", ArtKind::Object, 0, 0, ART_PAIR, 0, {ArtForm::DoorY}}, 2) ==
          Names{"things/gate", "things/gate.active"});
    CHECK(f.text("things/gate") == "light = \"door west-east\"\nactive.light = \"thing\"\n"); /* open it is none */
    free_frames(pics);
}

TEST_CASE("what a sprite is, is changed in its file and nowhere else")
{
    const SpriteFolder f("studio-test-art-facts");

    f.sprite(700, "things/gate.shut");
    f.sprite(701, "things/gate.open");
    f.sprite(720, "things/gate.broken"); /* its number is elsewhere: another asset */
    f.facts("things/gate", "shows = \"shut\"\nlight = \"wall\"\n");
    f.sprite(710, "things/fire.lit.1");
    f.sprite(711, "things/fire.lit.2");
    f.sprite(730, "things/fire.out");
    f.sprite(740, "characters/dwarf/stand/up");
    Opened o(f);
    const auto light = [&o](int number) {
        return o.files.sprites().picture(number)->facts.light;
    };
    Art gate = o.art("gate");

    gate.light.form = ArtForm::DoorX;
    REQUIRE(save_art(o.files, o.library, gate, gate.first, o.err));
    CHECK(light(700).form == ArtForm::DoorX);
    CHECK(light(701).form == ArtForm::Thing); /* the open one */
    CHECK(light(720).form == ArtForm::Wall);  /* as it was */
    CHECK(o.art("gate").light.form == ArtForm::DoorX);
    gate.light = {ArtForm::FenceY, -1, -10, 1};
    REQUIRE(save_art(o.files, o.library, gate, 701, o.err)); /* the open one is looked at: only that one */
    CHECK(light(700).form == ArtForm::DoorX);
    CHECK(light(701) == gate.light);
    gate.light = {ArtForm::DoorY};
    REQUIRE(save_art(o.files, o.library, gate, 700, o.err)); /* it is another thing by now, and stays that */
    CHECK(light(700).form == ArtForm::DoorY);
    CHECK(light(701).form == ArtForm::FenceY);
    CHECK(light(701).stand_x == -10);
    CHECK(light(720).form == ArtForm::Wall);
    Art fire = o.art("fire");

    REQUIRE(fire.first == 710);
    fire.light.flame = 7;
    REQUIRE(save_art(o.files, o.library, fire, fire.first, o.err));
    CHECK(light(710).flame == 7);
    CHECK(light(711).flame == 7);
    CHECK(light(730).flame == -1);
    fire.light = ArtLight();
    REQUIRE(save_art(o.files, o.library, fire, fire.first, o.err)); /* nothing to say: no file */
    CHECK_FALSE(fs::exists(f.dir / "things/fire.toml"));
    CHECK(f.files().size() == 8);
    REQUIRE(rename_art(o.files, o.library, o.art("dwarf"), "Old Dwarf", o.err)); /* a character has a title */
    CHECK(o.name_of(740) == "characters/dwarf");
    CHECK(f.text("characters/dwarf/dwarf") == "title = \"Old Dwarf\"\n");
    CHECK(o.art("Old Dwarf").first == 740);
}

TEST_CASE("a sprite that is renamed is called so in the content's files and their backups; what is not saved stays so")
{
    const SpriteFolder f("studio-test-content-rename");
    Scratch s("studio-test-content-rename-files");
    Sitting at;
    const auto named = [&s](const std::string &file) {
        return slurp(s.dir / file).find("things/lamps/lantern.lit") != std::string::npos;
    };
    std::string err;

    for (const char *folder : {"item_templates", "tables", ".studio-backup/1/items"}) {
        fs::create_directories(s.dir / folder);
    }
    f.sprite(700, "things/lamp.out");
    f.sprite(701, "things/lamp.lit");
    f.sprite(702, "things/lamp_post");
    f.sprite(703, "items/money/gold_1");
    s.legend({{3, "things/lamp.lit"}, {4, "things/lamp_post"}});
    s.write("item_templates/0001-lamp.toml",
            "used = 1\ndescription = \"A \\\"things/lamp\\\"\"\nsprite = [\"things/lamp.out\", \"things/lamp.lit\"]\n");
    s.write("tables/special-armor.toml", "special_armor = [[1, \"things/lamp.lit\"]]\n");
    s.write(".studio-backup/1/items/000001-lamp.toml", "sprite = [\"things/lamp.lit\", \"\"]\n");
    REQUIRE_MESSAGE(at.project.files.scan(f.dir.string(), err), err);
    at.project.art.read(at.project.files.sprites());
    at.project.content = s.dir.string();
    at.map().tables.special_armor = {{1, "things/lamp.lit"}, {2, "things/lamp_post"}};
    const auto art = [&at](int first) {
        return *std::ranges::find(at.project.art.entries, first, &Art::first);
    };

    REQUIRE_MESSAGE(at.desk->art_env().rename(art(700), "Lamps/Lantern", err), err);
    CHECK(slurp(s.dir / "item_templates/0001-lamp.toml") ==
          "used = 1\ndescription = \"A \\\"things/lamp\\\"\"\nsprite = [\"things/lamps/lantern.out\", "
          "\"things/lamps/lantern.lit\"]\n");
    CHECK(slurp(s.dir / "map/legend.toml") == legend_toml({{3, "things/lamps/lantern.lit"}, {4, "things/lamp_post"}}));
    CHECK(named("tables/special-armor.toml"));
    CHECK(named(".studio-backup/1/items/000001-lamp.toml"));
    CHECK(at.project.files.sprites().names().at(701) == "things/lamps/lantern.lit");
    CHECK(at.map().tables.special_armor[0].sprite == "things/lamps/lantern.lit");
    CHECK(at.map().tables.special_armor[1].sprite == "things/lamp_post");

    /* it cannot be: then nothing is called otherwise */
    CHECK_FALSE(at.desk->art_env().rename(art(700), "lamp_post", err));
    CHECK(err.find("already") != std::string::npos);
    CHECK(named("item_templates/0001-lamp.toml"));
    CHECK(named(".studio-backup/1/items/000001-lamp.toml"));
    CHECK(at.map().tables.special_armor[0].sprite == "things/lamps/lantern.lit");

    /* the server's code shows this one */
    CHECK_FALSE(at.desk->art_env().rename(art(703), "coins", err));
    CHECK(err == "The game itself draws items/money/gold_1 by this name. It cannot be renamed.");
    CHECK(at.desk->art_env().rename(art(703), "money/gold_1", err));
}

TEST_CASE("a sprite is renamed with all its files; its numbers stay, so what is drawn with it stays too")
{
    const SpriteFolder f("studio-test-art-rename");

    f.sprite(700, "scenery/oak");
    f.sprite(701, "scenery/oak.low");
    f.facts("scenery/oak", "blocks = \"way\"\n");
    f.sprite(710, "scenery/elm");
    Opened o(f);

    REQUIRE(rename_art(o.files, o.library, o.art("oak"), "Trees/Old Oak", o.err));
    CHECK(f.files() == Names{"scenery/elm.png", "scenery/trees/old_oak.low.png", "scenery/trees/old_oak.png",
                             "scenery/trees/old_oak.toml"});
    CHECK(o.name_of(701) == "scenery/trees/old_oak.low");
    CHECK(o.art("trees/old_oak").first == 700);
    CHECK(o.art("trees/old_oak").blocks == MF_MOVEBLOCK);
    CHECK_FALSE(rename_art(o.files, o.library, o.art("elm"), "trees/old oak", o.err)); /* there is one */
    CHECK(o.err.find("already") != std::string::npos);
    CHECK_FALSE(rename_art(o.files, o.library, o.art("elm"), "", o.err));
    CHECK(rename_art(o.files, o.library, o.art("elm"), "Elm", o.err)); /* it is called so */
    CHECK(o.name_of(710) == "scenery/elm");
}

TEST_CASE("a character: exported, added back into a block of its own, the same pictures")
{
    const SpriteFolder f("studio-test-art-character"), from("studio-test-art-set");
    const std::string set = (from.dir / "set").string();
    SpriteFiles real;
    std::string err;

    REQUIRE(real.scan(GFX, err));
    REQUIRE(export_character(real, 14288, set, err) == 392);
    CHECK(export_character(real, 14288, set, err) == -1); /* nothing is replaced */

    f.sprite(1, "things/rug");
    Opened o(f);

    CHECK(o.files.next_character() == 64464); /* a set of the game's: 2000 + n * 1024 */
    const std::map<int, std::string> at = offset_files(folder_pictures(set), err);

    REQUIRE(at.size() == 392);
    std::map<int, SDL_Surface *> pics;

    for (const auto &[offset, file] : at) {
        const std::vector<SDL_Surface *> one = read_pictures({file}, err);

        REQUIRE(one.size() == 1);
        pics[offset] = one[0];
    }
    CHECK(add_character(o.files, o.library, "Rat", {}, err) == -1);
    CHECK(add_character(o.files, o.library, "?", pics, err) == -1);
    SDL_DestroySurface(pics[447]); /* a set with one picture left out is taken as it is */
    pics.erase(447);
    REQUIRE_MESSAGE(add_character(o.files, o.library, "Big Rat", pics, err) == 64464, err);
    CHECK_FALSE(o.files.has_file(64464 + 447));
    CHECK(o.files.all().size() == 392);
    CHECK(o.name_of(64464) == "characters/big_rat");
    CHECK(fs::exists(f.dir / "characters/big_rat/stand/up.png")); /* it does not move while it stands */
    CHECK(o.art("Big Rat").count == CHARACTER_BLOCK);
    CHECK(o.files.next_character() == 63440);
    for (const int offset : {0, 66, 446}) {
        const std::vector<SDL_Surface *> back = read_pictures({o.files.path(64464 + offset)}, err);

        REQUIRE(back.size() == 1);
        REQUIRE(back[0]->w == pics[offset]->w);
        REQUIRE(back[0]->h == pics[offset]->h);
        bool same = true;

        for (int y = 0; y < back[0]->h; y++) {
            same = same && !SDL_memcmp((const Uint8 *)back[0]->pixels + (size_t)y * (size_t)back[0]->pitch,
                                       (const Uint8 *)pics[offset]->pixels + (size_t)y * (size_t)pics[offset]->pitch,
                                       (size_t)back[0]->w * 4);
        }
        CHECK(same);
        SDL_DestroySurface(back[0]);
    }
    SDL_Surface *second = blank(32, 32); /* one that moves while it stands has all eight */

    REQUIRE(pics.emplace(1, second).second);
    REQUIRE_MESSAGE(add_character(o.files, o.library, "Bat", pics, err) == 63440, err);
    CHECK(fs::exists(f.dir / "characters/bat/stand/up.1.png"));
    CHECK(fs::exists(f.dir / "characters/bat/stand/up.2.png"));
    CHECK(fs::exists(f.dir / "characters/bat/stand/down.png"));
    for (auto &[offset, surface] : pics) {
        SDL_DestroySurface(surface);
    }
    MapData map;
    SpriteKinds kinds;

    village(map);
    kinds.build(map, &o.library);
    CHECK(kinds.of(64464) == SpriteKind::Character);
    REQUIRE(remove_art(o.files, o.library, o.art("Bat"), err));
    REQUIRE(remove_art(o.files, o.library, o.art("Big Rat"), err));
    CHECK(o.files.all().size() == 1);
    CHECK(o.files.next_character() == 64464);
}

TEST_CASE("ground tiles from pictures of any width, keyed and cut to the diamond")
{
    std::string err;
    SDL_Surface *big = blank(64, 64), *odd = blank(32, 40);
    FitOptions opt;

    paint(big, 0, 0, 64, 64, 255, 0, 255);
    paint(big, 0, 32, 64, 32, 40, 120, 40);
    opt.key = true;
    std::vector<SDL_Surface *> out = floor_tiles({big, big}, opt, err);

    REQUIRE(out.size() == 2);
    CHECK(out[0]->w == 32);
    CHECK(out[0]->h == 32);
    CHECK(alpha_at(out[0], 16, 24));
    CHECK_FALSE(alpha_at(out[0], 0, 17));
    free_frames(out);
    CHECK(floor_tiles({big, odd}, opt, err).empty()); /* all or none */
    CHECK_FALSE(err.empty());
    SDL_DestroySurface(big);
    SDL_DestroySurface(odd);
}

TEST_CASE("the Terrain Builder's grid leads with the added ground or walls")
{
    ArtLibrary art;

    art.entries.push_back({"Moss", ArtKind::Floor, 40000, 2, 0});
    art.entries.push_back({"Brick", ArtKind::Wall, 40010, 4, 0});
    art.entries.push_back({"Lamp", ArtKind::Object, 40020, 1, 0});
    const std::vector<int> spare = {40000, 40001, 40010, 40011, 40012, 40013, 40020};

    CHECK(terrain_sprites(art, false, {1008, 40001}, spare) == std::vector<int>{40000, 40001, 1008, 40020});
    CHECK(terrain_sprites(art, true, {500}, spare) == std::vector<int>{40010, 40012, 500, 40020});
    art.entries.push_back({"Old Oak", ArtKind::Wall, 1238, 2, 0}); /* the game's own: with what the map uses */
    CHECK(terrain_sprites(art, true, {500, 1238}, spare) == std::vector<int>{40010, 40012, 500, 1238, 40020});
}

TEST_CASE("a character's files are matched by the last number in their names")
{
    std::string err;
    std::map<int, std::string> at = offset_files({"a/walk_000.png", "a/v2_066.png", "a/notes.png", "a/x500.png"}, err);

    CHECK(at.size() == 2); /* 500 is no picture of a character, notes has no number */
    CHECK(at[66] == "a/v2_066.png");
    at = offset_files({"14288.png", "14354.png"}, err); /* sprite numbers: counted from the smallest */
    CHECK(at[0] == "14288.png");
    CHECK(at[66] == "14354.png");
    at = offset_files({"14296.png", "14354.png"}, err); /* the set's first picture left out: nothing shifts */
    CHECK(at[8] == "14296.png");
    CHECK(at[66] == "14354.png");
    CHECK(offset_files({"8.png", "008.png"}, err).empty());
    CHECK(err.find("Two files") != std::string::npos);
}

TEST_CASE("fitting moves a picture by its own nudge")
{
    std::string err;
    SDL_Surface *one = blank(32, 32);

    paint(one, 16, 20, 1, 1, 9, 9, 9);
    const std::vector<SDL_Point> nudge = {{0, 0}, {3, -2}};
    std::vector<SDL_Surface *> out = fit_frames({one, one}, FitOptions(), 512, err, &nudge);

    REQUIRE(out.size() == 2);
    CHECK(alpha_at(out[0], 16, 20));
    CHECK(alpha_at(out[1], 19, 18));
    CHECK_FALSE(alpha_at(out[1], 16, 20));
    free_frames(out);
    SDL_DestroySurface(one);
}

TEST_CASE("added art on an item: the picture, the second one and the animation status")
{
    const auto numbers = [](const TomlTable &t, const char *key) {
        std::vector<int64_t> out;

        for (const TomlValue &v : toml_find(t, key)->array) {
            out.push_back(v.integer);
        }
        return out;
    };
    TomlTable fields;
    Art art;

    art.first = 40000;
    apply_art(fields, art);
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 0});
    CHECK(numbers(fields, "status") == std::vector<int64_t>{0, 0});
    art.status = 8;
    apply_art(fields, art); /* the draft's second picture stays empty */
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 0});
    CHECK(numbers(fields, "status") == std::vector<int64_t>{8, 8});
    art.status = ART_PAIR;
    apply_art(fields, art);
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 40001});
    CHECK(numbers(fields, "status") == std::vector<int64_t>{0, 0});
    art.status = 0;
    apply_art(fields, art); /* a second picture the draft had follows the first */
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 40000});
}

TEST_CASE("what uses added art")
{
    MapData map;
    std::string err;

    village(map);
    const SpriteFolder f("studio-test-art-uses");
    const int ground = map.at(0, 0).sprite;

    f.sprite(FIRST_NEW_SPRITE, "things/lamp");
    f.sprite(ground, "ground/moss.1");
    const Opened o(f);

    CHECK(art_uses(map, o.files.sprites(), "things/lamp").empty());
    REQUIRE(art_uses(map, o.files.sprites(), "ground/moss").size() == 1);
    map.tiles[0].decor = FIRST_NEW_SPRITE;
    CHECK(art_uses(map, o.files.sprites(), "things/lamp") == Names{"1 map tile"});
}

TEST_CASE("imported pictures are sprites of their own, called like their files")
{
    const SpriteFolder f("studio-test-import"), from("studio-test-import-from");

    f.sprite(1, "things/rug", 4, 4);
    f.sprite(FIRST_NEW_SPRITE, "things/lamp", 4, 4, 20); /* the first new number is taken, and a name */
    Opened o(f);
    std::vector<int> made;

    write_test_png(from.dir / "picture.png", 20, 30, 200);
    std::vector<SDL_Surface *> pics = read_pictures({(from.dir / "picture.png").string()}, o.err);

    REQUIRE(pics.size() == 1);
    SDL_Surface *const pic = pics[0], *const huge = blank(NEW_SPRITE_SIZE_MAX + 1, 8);

    REQUIRE(add_things(o.files, {{"Lamp", pic}, {"lamp", pic}, {"items/Potions/Blue", pic, 40000}, {"rug", pic, 1}},
                       made, o.err));
    CHECK(made == std::vector<int>{FIRST_NEW_SPRITE + 1, FIRST_NEW_SPRITE + 2, 40000, FIRST_NEW_SPRITE + 3});
    CHECK(o.name_of(made[0]) == "things/lamp_2");
    CHECK(o.name_of(made[1]) != o.name_of(made[0]));
    CHECK(o.name_of(made[2]) == "items/potions/blue");
    CHECK(o.name_of(made[3]) == "things/rug_2"); /* 1 is taken: the next free one */
    const SpriteInfo info = read_sprite_info(o.files.path(made[0]));

    CHECK(info.ok);
    CHECK(info.w == 32); /* padded to whole 32 pixel blocks */
    CHECK(info.h == 32);
    CHECK(info.r == 200);
    CHECK(Opened(f).files.all() == o.files.all()); /* the folder holds all there is to know */

    /* refusals leave everything as it was */
    const Names before = f.files();

    CHECK_FALSE(add_things(o.files, {{"a", pic}, {"b", huge}}, made, o.err));
    CHECK(o.err.find("the limit is") != std::string::npos);
    CHECK(made.empty());
    CHECK_FALSE(add_things(o.files, {{"a", pic}, {"...", pic}}, made, o.err));
    CHECK_FALSE(add_things(o.files, {}, made, o.err));
    CHECK(f.files() == before);
    CHECK(o.files.next_run(1) == FIRST_NEW_SPRITE + 4);
    free_frames(pics);
    SDL_DestroySurface(huge);
}

TEST_CASE("a picture that cannot be read is refused with its name")
{
    const SpriteFolder from("studio-test-import-bad");
    std::string err;

    CHECK(read_pictures({(from.dir / "missing.png").string()}, err).empty());
    CHECK(err.find("missing.png") != std::string::npos);
    std::ofstream(from.dir / "notpng.png") << "this is not a picture";
    CHECK(read_pictures({(from.dir / "notpng.png").string()}, err).empty());
    CHECK(err.find("notpng.png") != std::string::npos);
}

TEST_CASE("a sheet is cut into equal cells, refused when it does not divide")
{
    const SpriteFolder from("studio-test-sheet");
    const std::string sheet = (from.dir / "sheet.png").string();
    std::string err;

    write_test_png(sheet, 12, 4, 90); /* three 4 x 4 cells */
    CHECK(read_sheet(sheet, 5, 1, err).empty());
    CHECK(err.find("divide") != std::string::npos);
    CHECK(read_sheet(sheet, 0, 1, err).empty());
    std::vector<SDL_Surface *> cells = read_sheet(sheet, 3, 1, err);

    REQUIRE(cells.size() == 3);
    CHECK(cells[2]->w == 4);
    CHECK(cells[2]->h == 4);
    free_frames(cells);
}

TEST_CASE("the original packaged graphics are read and match the converted sprites")
{
    const fs::path pack = fs::path(STUDIO_SOURCE_DIR) / "../../Resources/Packaged Graphics";
    SpriteFiles converted;

    if (!fs::exists(pack / "gx00.idx") || !fs::exists(GFX)) {
        MESSAGE("no Resources checkout: skipped");
        return;
    }
    LegacyPack lp;
    std::string err;

    REQUIRE(converted.scan(GFX, err));
    REQUIRE(lp.open(pack.string(), err));
    int gx = 0, png = 0, compared = 0;

    for (const PackEntry &e : lp.entries()) {
        gx += e.kind == PackKind::Gx00;
        png += e.kind == PackKind::PngLib;
    }
    CHECK(gx == 13099);
    CHECK(png == 854);
    for (const PackEntry &e : lp.entries()) {
        if (e.number % 37 != 0 && e.kind == PackKind::Gx00) {
            continue; /* a sample of the gx00 sprites, every pnglib one */
        }
        if (!converted.has_file(e.number) || e.w > 600) {
            continue;
        }
        SDL_Surface *a = lp.load(e, err);
        SDL_Surface *b = SDL_LoadPNG(converted.path(e.number).c_str());

        REQUIRE(a);
        REQUIRE(b);
        SDL_Surface *b4 = SDL_ConvertSurface(b, SDL_PIXELFORMAT_RGBA32);

        SDL_DestroySurface(b);
        REQUIRE(b4);
        REQUIRE(a->w == b4->w);
        REQUIRE(a->h == b4->h);
        const int tolerance = e.kind == PackKind::Gx00 ? 9 : 3; /* gx00 is RGB565: the originals were 24 bit */
        int bad = 0;

        for (int y = 0; y < a->h; y++) {
            const unsigned char *p = (const unsigned char *)a->pixels + (size_t)y * (size_t)a->pitch;
            const unsigned char *q = (const unsigned char *)b4->pixels + (size_t)y * (size_t)b4->pitch;

            for (int x = 0; x < a->w; x++) {
                if (p[x * 4 + 3] != q[x * 4 + 3]) {
                    bad++;
                } else if (p[x * 4 + 3] > 0) {
                    for (int k = 0; k < 3; k++) {
                        bad += std::abs(p[x * 4 + k] - q[x * 4 + k]) > tolerance;
                    }
                }
            }
        }
        CHECK_MESSAGE(bad * 100 <= a->w * a->h, "Sprite ", e.number, " differs in ", bad, " values");
        SDL_DestroySurface(a);
        SDL_DestroySurface(b4);
        compared++;
    }
    CHECK(compared > 300);
}

TEST_CASE("a pack with a bad index or a cut-short file is read without harm")
{
    Scratch s("studio_pack_bad_test");
    std::string err;
    LegacyPack lp;

    CHECK_FALSE(lp.open((s.dir / "nothing").string(), err));
    CHECK_FALSE(lp.open(s.dir.string(), err)); /* empty folder */

    /* sprite 2: 2 x 1, magenta then red; sprite 3 claims more data than the file has; sprite 4 is 5000 wide */
    int idx[3 * 5] = {};
    const unsigned short px[2] = {0xF81F, 0xF800};

    idx[6] = 2, idx[7] = 1, idx[8] = 0;
    idx[9] = 2, idx[10] = 1, idx[11] = 100;
    idx[12] = 5000, idx[13] = 1, idx[14] = 0;
    std::ofstream(s.dir / "GX00.IDX", std::ios::binary).write((const char *)idx, sizeof(idx));
    std::ofstream(s.dir / "gx00.dat", std::ios::binary).write((const char *)px, sizeof(px));
    REQUIRE(lp.open(s.dir.string(), err));
    REQUIRE(lp.entries().size() == 1);
    SDL_Surface *a = lp.load(lp.entries()[0], err);

    REQUIRE(a);
    const unsigned *p = (const unsigned *)a->pixels;

    CHECK(p[0] == 0);          /* the colour key is clear */
    CHECK(p[1] == 0xff0000ff); /* red, opaque (RGBA32: R in the low byte) */
    SDL_DestroySurface(a);
}

/* three families of floors, numbered as they come */
static void some_ground(const Scratch &folder, NumberedSprites &sprites)
{
    std::string err;
    const auto put = [&](const char *name, std::initializer_list<int> numbers, const char *paint) {
        int n = 1;

        for (int nr : numbers) {
            std::ofstream(new_sprite(folder.dir, nr, name + ("." + std::to_string(n++)))) << "";
        }
        if (*paint) {
            std::ofstream(folder.dir / (std::string(name) + ".toml")) << "paint = \"" << paint << "\"\n";
        }
    };

    put("ground/jungle", {1003, 1005, 1006, 700}, "random");
    put("ground/tiles", {959, 960, 961, 962, 963, 964, 965, 966, 967}, "pattern");
    put("ground/marble", {40, 41, 42}, "");
    REQUIRE_MESSAGE(sprites.load(folder.dir.string(), err), err);
}

TEST_CASE("ground families: painting the first picture puts down any of them, painting another one itself")
{
    Scratch folder("studio-ground");
    NumberedSprites sprites;
    std::set<int> seen;

    some_ground(folder, sprites);
    for (int roll = 0; roll < 4; roll++) {
        const auto rolled = [roll](int n) {
            CHECK(n == 4);
            return roll;
        };
        seen.insert(ground_variant(sprites, 1003, 5, 5, rolled));
    }
    CHECK(seen == std::set<int>{700, 1003, 1005, 1006});

    const auto never = [](int) {
        FAIL("nothing to roll");
        return 0;
    };
    CHECK(ground_variant(sprites, 1005, 0, 0, never) == 1005);
    CHECK(ground_variant(sprites, 40, 0, 0, never) == 40); /* several pictures alone make no family */
    CHECK(ground_variant(sprites, 1234, 0, 0, never) == 1234);
    CHECK(ground_variant(sprites, 0, 0, 0, never) == 0);

    CHECK(ground_family_of(sprites, 1003).is_base);
    CHECK_FALSE(ground_family_of(sprites, 700).is_base);
    CHECK(ground_family_of(sprites, 700).base == 1003);
    CHECK(ground_family_of(sprites, 700).at_random);
    CHECK_FALSE(ground_family_of(sprites, 41));
    CHECK_FALSE(ground_family_of(sprites, 1234));
}

TEST_CASE("ground families: a pattern goes with the tile")
{
    Scratch folder("studio-ground");
    NumberedSprites sprites;
    const auto never = [](int) {
        FAIL("nothing to roll");
        return 0;
    };

    some_ground(folder, sprites);
    CHECK_FALSE(ground_family_of(sprites, 959).at_random);
    CHECK(ground_variant(sprites, 959, 3, 3, never) == 959);
    CHECK(ground_variant(sprites, 959, 3, 4, never) == 960);
    CHECK(ground_variant(sprites, 959, 4, 3, never) == 962);
    CHECK(ground_variant(sprites, 959, 4, 5, never) == 959 + 1 * 3 + 2);
    CHECK(ground_variant(sprites, 959, 5, 5, never) == 967);
}

TEST_CASE("sprite names: a sprite is called what the first template that uses it is called")
{
    MapData map;
    SpriteNames names;

    village(map);
    village_template(map, 900, "name = \"Another Fire\"\nsprite = [16510, 0]\n");
    names.build(map);
    CHECK(names.of(16510) == "Fire in Bowl");
    CHECK(names.of(130) == "Short Sword");
    CHECK(names.of(0).empty());
    CHECK(names.of(65535).empty());
}

TEST_CASE("add a new item: every type has templates to start from, and a draft of each can be placed")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    Editor ed(map);
    const std::vector<std::vector<int>> bases = item_type_bases(map);

    REQUIRE(bases.size() == item_types().size());
    for (size_t k = 0; k < bases.size(); k++) {
        const ItemType &type = item_types()[k];

        CAPTURE(type.name);
        REQUIRE_FALSE(bases[k].empty());
        for (int i : bases[k]) {
            CHECK(family_of(map.item_templates[(size_t)i].table) == ItemFamily::Plain);
        }
        for (const TypeField &f : type.fields) {
            CHECK(map.item_schema.index_of(f.key) >= 0);
        }
        TomlTable draft = plain_draft(map, bases[k][0]);

        set_draft_text(draft, "Odd Thing", "A thing.");
        CHECK(plain_problems(map, type, draft).empty());
        const int made = ed.add_item_template(draft, err);

        REQUIRE(made >= 0);
        CHECK(ed.add_item(made, 700 + (int)k, 700, err) >= 0);
    }
}

TEST_CASE("add a new NPC: every role has characters to start from, and the strength scales them")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    const std::vector<std::vector<int>> bases = npc_role_bases(map);

    REQUIRE(bases.size() == npc_roles().size());
    for (size_t k = 0; k < bases.size(); k++) {
        const NpcRole &role = npc_roles()[k];

        CAPTURE(role.name);
        REQUIRE_FALSE(bases[k].empty());
        for (const TypeField &f : role.fields) {
            CHECK(map.npc_schema.index_of(f.key) >= 0);
        }
        const TomlTable draft = npc_draft(map, bases[k][0]);

        CHECK_FALSE(table_find(draft, "x"));
        CHECK((table_int(draft, "flags") & 16) == 0);
        const int own = npc_level(draft);

        /* at its own level nothing changes */
        RecordFile unchanged, original;

        unchanged.table = scale_npc(draft, own);
        original.table = draft;
        CHECK(record_text(unchanged) == record_text(original));
        const TomlTable strong = scale_npc(draft, std::min(own * 2, MAX_NPC_LEVEL));

        CHECK(npc_level(strong) > own);
        CHECK(table_int(strong, "points_tot") >= table_int(draft, "points_tot"));
        const TomlValue *skills = table_find(draft, "skill"), *raised = table_find(strong, "skill");

        REQUIRE(skills);
        REQUIRE(raised);
        for (size_t s = 0; s < skills->array.size(); s++) {
            const long long was = (long long)skills->array[s].array[0].integer;
            const long long is = (long long)raised->array[s].array[0].integer;

            CHECK(is <= 250);
            CHECK((was == 0) == (is == 0));
        }
    }
}

TEST_CASE("loot: each kind names how it hands out items; the families stay apart")
{
    int count = 0;
    const LootKind *kinds = loot_kinds(count);

    CHECK(count == 7);
    for (int i = 0; i < count; i++) {
        CHECK(family_of_driver(kinds[i].driver) == ItemFamily::Loot);
    }
    CHECK(family_of_driver(IDR_SKULL) == ItemFamily::Spawner);
    CHECK(family_of_driver(IDR_TELEPORT) == ItemFamily::Portal);
    CHECK(family_of_driver(2) == ItemFamily::Plain); /* doors */
    CHECK(loot_kind(IDR_TREASURECHEST)->mode == LootMode::Pool);
    CHECK(loot_kind(IDR_WATERPOT)->needs_slot == 1);
    CHECK(loot_kind(IDR_PERSONALCHEST)->personal_slot == 1);
    CHECK(loot_kind(9) == nullptr);
}

TEST_CASE("graphics pack: a picture whose header claims a huge size is refused, not allocated")
{
    Scratch s("studio_pack_huge_test");
    std::string err;
    LegacyPack lp;
    unsigned char bmp[54] = {'B', 'M', 54, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0};
    const int wide = 26884, high = -65536;

    memcpy(bmp + 18, &wide, 4);
    memcpy(bmp + 22, &high, 4);
    bmp[26] = 1, bmp[28] = 24;
    std::ofstream(s.dir / "00001.bmp", std::ios::binary).write((const char *)bmp, sizeof(bmp));
    std::ofstream(s.dir / "00002.png", std::ios::binary) << "no png at all";
    REQUIRE(lp.open(s.dir.string(), err));
    REQUIRE(lp.entries().size() == 2);
    CHECK(lp.entries()[0].w == 26884);
    CHECK(lp.entries()[0].h == 65536);
    for (const PackEntry &e : lp.entries()) {
        CHECK(lp.load(e, err) == nullptr);
        CHECK(err.find("pixels a side") != std::string::npos);
    }
}
