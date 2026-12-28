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
#include "open_sprites.h"
#include "sitting.h"

TEST_CASE("the sprite files are found and a sprite's size and colour are read")
{
    SpriteFiles files;
    std::string err;

    REQUIRE(files.scan(GFX, err));
    CHECK(files.all().size() > 10000);
    CHECK(files.path(0) == "");
    CHECK(files.path(99999) == "");
    const SpriteInfo floor = read_sprite_info(files.path(files.sprites().number_of("ground/plain")));

    REQUIRE(floor.ok);
    CHECK(floor.w == 32);
    CHECK(floor.h == 32);
    CHECK(floor.coverage > 0.2f); /* the diamond: a quarter of the box */
    CHECK(floor.coverage < 0.3f);
    const SpriteInfo tall = read_sprite_info(files.path(files.sprites().number_of("scenery/walls/marble")));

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
    /* the ratling's pictures in the game are exactly these */
    SpriteFiles files;
    std::string err;

    REQUIRE(files.scan(GFX, err));
    const int ratling = files.sprites().number_of("characters/ratling");
    std::vector<int> have;

    REQUIRE(ratling);
    for (int k = 0; k < CHARACTER_PLACES; k++) {
        if (files.has_file(ratling + k)) {
            have.push_back(k);
        }
    }
    CHECK(have == offsets);
}

TEST_CASE("the art library: a sprite is an asset with the numbers its pictures have, wherever those are, by name")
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
    f.sprite(790, "ground/moss.2");
    f.sprite(795, "things/wall.low"); /* what is left of a wall that is gone */
    f.sprite(720 - 5, "things/chest.shut");
    f.sprite(720 - 8, "things/chest.open");
    f.sprite(720 - 6, "things/chest.broken");
    f.facts("things/chest", "shows = \"shut\"\n");
    f.sprite(796, "icons/spell");
    f.sprite(64464, "characters/dwarf/stand/up");
    f.facts("characters/dwarf/dwarf", "title = \"Old Dwarf\"\nfigure = \"old_dwarf\"\n");
    const Opened o(f);
    Names names;

    for (const Art &a : o.library.entries) {
        names.push_back(a.name);
    }
    CHECK(names == Names{"brick", "chest", "fire", "gate", "lamps/old", "moss", "Old Dwarf", "ring", "spell", "wall"});
    CHECK(o.art("brick").kind == ArtKind::Wall);
    CHECK(o.art("brick").numbers == Numbers{720, 721});
    CHECK(o.art("brick").upright() == 1);
    CHECK(o.art("brick").blocks == MF_MOVEBLOCK);
    CHECK(o.art("fire").status == 2);
    CHECK(o.art("fire").numbers == Numbers{750, 752, 754, 756, 751, 753, 755, 757}); /* the lowered ones last */
    CHECK(o.art("fire").upright() == 4);
    CHECK(o.art("gate").status == ART_PAIR);
    CHECK(o.art("gate").numbers == Numbers{710, 711});
    CHECK(o.art("chest").numbers == Numbers{715, 714, 712}); /* the one it shows first */
    CHECK(o.art("chest").status == 0);
    CHECK(o.art("gate").light.form == ArtForm::DoorX);
    CHECK(o.art("lamps/old").kind == ArtKind::Object);
    CHECK(o.art("lamps/old").light.flame == 12);
    CHECK(o.art("lamps/old").sprite == "things/lamps/old");
    CHECK(o.art("moss").kind == ArtKind::Floor);
    CHECK(o.art("moss").numbers == Numbers{780, 790});
    CHECK(o.art("Old Dwarf").kind == ArtKind::Character);
    CHECK(o.art("Old Dwarf").first() == 64464);
    CHECK(o.art("Old Dwarf").numbers.size() == (size_t)CHARACTER_PLACES);
    CHECK(o.art("Old Dwarf").figure == "old_dwarf");
    CHECK(o.art("ring").numbers == Numbers{760, 770, 771});
    CHECK(o.art("wall").numbers == Numbers{795});
    CHECK(o.art("wall").upright() == 1); /* it stands for the sprite */
    CHECK(o.library.at(711) == &o.art("gate"));
    CHECK(o.library.at(64464 + 447) == &o.art("Old Dwarf"));
    CHECK_FALSE(o.library.at(64464 + 448));
    CHECK(o.art("spell").kind == ArtKind::Screen);
}

TEST_CASE("a picture keeps its number as long as Studio runs, and nobody else gets it")
{
    const SpriteFolder f("studio-test-art-numbers");

    f.picture("things/rug");
    f.picture("things/vase");
    f.picture("characters/ghost/stand/up");
    Opened o(f);
    const auto number = [&o](const char *name) {
        return o.files.sprites().number_of(name);
    };
    const int rug = number("things/rug"), vase = number("things/vase"), ghost = number("characters/ghost");

    f.picture("things/lamp"); /* before both of them by its name */
    f.picture("characters/dwarf/stand/up");
    REQUIRE_MESSAGE(o.files.scan(f.dir.string(), o.err), o.err);
    CHECK(number("things/rug") == rug);
    CHECK(number("things/vase") == vase);
    CHECK(number("characters/ghost") == ghost);
    const int lamp = number("things/lamp"), dwarf = number("characters/dwarf");

    CHECK(std::set<int>{rug, vase, ghost, lamp, dwarf}.size() == 5);
    CHECK(std::abs(dwarf - ghost) >= CHARACTER_PLACES);

    REQUIRE_MESSAGE(o.files.rename("things/rug", "things/old/carpet", o.err), o.err);
    CHECK(number("things/old/carpet") == rug);
    REQUIRE_MESSAGE(o.files.remove("things/vase", o.err), o.err);
    REQUIRE_MESSAGE(o.files.remove("characters/dwarf", o.err), o.err);
    CHECK_FALSE(o.files.has_file(vase)); /* a tile of the map may still have it */
    f.picture("things/urn");
    f.picture("characters/elf/stand/up");
    REQUIRE_MESSAGE(o.files.scan(f.dir.string(), o.err), o.err);
    CHECK_FALSE(o.files.has_file(vase));
    CHECK_FALSE(o.files.has_file(dwarf));
    f.picture("things/vase"); /* it is back */
    REQUIRE_MESSAGE(o.files.scan(f.dir.string(), o.err), o.err);
    CHECK(number("things/vase") == vase);
    CHECK(number("things/lamp") == lamp);
}

TEST_CASE("Studio tells which numbers have another picture now, or none")
{
    const SpriteFolder f("studio-test-art-others");

    f.sprite(700, "things/lamp");
    f.sprite(701, "things/rug");
    f.sprite(702, "things/vase");
    f.sprite(5000, "characters/dwarf/stand/up");
    Opened o(f);

    CHECK(o.files.take_others().empty()); /* the first time there was nothing before it */
    REQUIRE(o.files.scan(f.dir.string(), o.err));
    CHECK_FALSE(o.files.has_others());
    f.picture("things/lamp", 32, 32, 90);
    f.picture("characters/dwarf/walk/up.1");
    fs::remove(f.dir / "things/vase.png");
    f.picture("things/urn");
    REQUIRE(o.files.scan(f.dir.string(), o.err));
    CHECK(o.files.has_others());
    CHECK(o.files.take_others() ==
          Numbers{700, 702, 5000 + 64, o.files.sprites().number_of("things/urn")}); /* and not the rug */
    CHECK_FALSE(o.files.has_others());                                              /* once is enough */
}

TEST_CASE("Studio knows when another program has changed the sprites, and changes nothing by what it knew before")
{
    const SpriteFolder f("studio-test-art-changed");

    f.sprite(700, "things/lamp");
    Opened o(f);

    CHECK_FALSE(SpriteFiles().changed()); /* none was read */
    CHECK_FALSE(o.files.changed(true));
    f.picture("things/rug");
    CHECK(o.files.changed());
    CHECK_FALSE(rename_art(o.files, o.library, o.art("lamp"), "lantern", o.err));
    CHECK(o.err.find("Another program") != std::string::npos);
    CHECK(f.files() == Names{"things/lamp.png", "things/rug.png"});
    REQUIRE(o.files.scan(f.dir.string(), o.err));
    o.library.read(o.files.sprites());
    CHECK_FALSE(o.files.changed(true));
    CHECK(rename_art(o.files, o.library, o.art("lamp"), "lantern", o.err));
    CHECK_FALSE(o.files.changed(true)); /* its own writing is no news */

    f.picture("things/rug", 32, 32, 90); /* painted over in its file: its folder says nothing of it */
    CHECK_FALSE(o.files.changed());
    CHECK(o.files.changed(true));
    o.files.known();
    CHECK_FALSE(o.files.changed(true));

    fs::create_directories(f.dir / ".removed/things"); /* no sprites */
    o.files.known();
    f.picture(".removed/things/old");
    CHECK_FALSE(o.files.changed(true));
    f.picture("scenery/trees/fir"); /* a folder that was not there */
    CHECK(o.files.changed());
}

TEST_CASE("another program that is still writing is waited for")
{
    const SpriteFolder f("studio-test-art-quiet");

    f.picture("things/lamp");
    Opened o(f);

    o.files.quiet();
    CHECK(o.files.quiet());
    f.picture("things/rug");
    CHECK_FALSE(o.files.quiet());
    f.picture("things/rug", 64, 32);
    CHECK_FALSE(o.files.quiet());
    CHECK(o.files.quiet());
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

TEST_CASE("added art gets the name that was typed, and can be taken out again")
{
    const SpriteFolder f("studio-test-art-add"), from("studio-test-art-add-from");

    f.sprite(1, "things/rug");
    f.sprite(2, "things/vase");
    write_test_png(from.dir / "sheet.png", 64, 32, 90); /* two 32 x 32 cells */
    Opened o(f);
    std::vector<SDL_Surface *> pics = read_sheet((from.dir / "sheet.png").string(), 2, 1, o.err);

    REQUIRE(pics.size() == 2);
    Art art;

    art.name = "Lamps/Old Lamp!";
    art.status = ART_PAIR;
    const int lamp = add_art(o.files, o.library, art, pics, o.err);

    REQUIRE_MESSAGE(lamp > 2, o.err);
    CHECK(o.art("lamps/old_lamp").first() == lamp);
    REQUIRE(o.art("lamps/old_lamp").numbers.size() == 2);
    CHECK(o.name_of(lamp) == "things/lamps/old_lamp");
    CHECK(o.name_of(o.art("lamps/old_lamp").numbers[1]) == "things/lamps/old_lamp.active");
    CHECK(o.art("lamps/old_lamp").status == ART_PAIR);
    CHECK_FALSE(fs::exists(f.dir / "things/lamps/old_lamp.toml")); /* it is what every thing is */
    const int second = add_art(o.files, o.library, art, pics, o.err);

    CHECK(o.name_of(second) == "things/lamps/old_lamp_2"); /* the name is taken */
    REQUIRE(remove_art(o.files, o.library, o.art("lamps/old_lamp"), o.err));
    CHECK(o.library.entries.size() == 3);
    CHECK_FALSE(o.files.has_file(lamp));
    CHECK(o.files.has_file(second));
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
    CHECK(added({"Oak", ArtKind::Wall, {}, 0, 0, MF_MOVEBLOCK}, 2) == Names{"scenery/oak", "scenery/oak.low"});
    CHECK(f.text("scenery/oak") == "blocks = \"way\"\n");
    CHECK(added({"Hedge", ArtKind::Wall, {}, 0, 0, MF_SIGHTBLOCK}, 4) ==
          Names{"scenery/hedge_1", "scenery/hedge_1.low", "scenery/hedge_2", "scenery/hedge_2.low"});
    CHECK(f.text("scenery/hedge_1") == "blocks = \"sight\"\n");
    CHECK(f.text("scenery/hedge_2") == "blocks = \"sight\"\n");

    const int table = add_art(o.files, o.library, {"Desk", ArtKind::Wall}, {pics[0], pics[1]}, o.err, 1);
    CHECK(o.name_of(table) == "scenery/desk_1");
    CHECK(o.name_of(table + 1) == "scenery/desk_2");
    CHECK(o.files.sprites().low(table) == table);
    CHECK(o.name_of(add_art(o.files, o.library, {"Bench", ArtKind::Wall}, {pics[0]}, o.err, 1)) == "scenery/bench");
    CHECK(added({"Fire", ArtKind::Object, {}, 0, 2, 0, {ArtForm::Thing, 9}}, 4) ==
          Names{"things/fire.1", "things/fire.2", "things/fire.3", "things/fire.4"});
    CHECK(f.text("things/fire") == "flame = 9\nplays = 2\n");
    CHECK(o.art("fire").status == 2);
    CHECK(added({"Gate", ArtKind::Object, {}, 0, ART_PAIR, 0, {ArtForm::DoorY}}, 2) ==
          Names{"things/gate", "things/gate.active"});
    CHECK(f.text("things/gate") == "light = \"door west-east\"\nactive.light = \"thing\"\n"); /* open it is none */
    free_frames(pics);
}

TEST_CASE("what a sprite is, is changed in its file and nowhere else")
{
    const SpriteFolder f("studio-test-art-facts");

    f.sprite(700, "things/gate.shut");
    f.sprite(701, "things/gate.open");
    f.sprite(720, "things/gate.broken");
    f.facts("things/gate", "shows = \"shut\"\nlight = \"wall\"\nbroken.light = \"arch\"\n");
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
    REQUIRE(save_art(o.files, o.library, gate, gate.first(), o.err));
    CHECK(light(700).form == ArtForm::DoorX);
    CHECK(light(701).form == ArtForm::Thing); /* the open one */
    CHECK(light(720).form == ArtForm::Arch);  /* it was another thing before, and stays that */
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
    CHECK(light(720).form == ArtForm::Arch);
    Art fire = o.art("fire");

    REQUIRE(fire.first() == 710);
    fire.light.flame = 7;
    REQUIRE(save_art(o.files, o.library, fire, fire.first(), o.err));
    CHECK(light(710).flame == 7);
    CHECK(light(711).flame == 7);
    CHECK(light(730).flame == 7);
    fire.light = ArtLight();
    REQUIRE(save_art(o.files, o.library, fire, fire.first(), o.err)); /* nothing to say: no file */
    CHECK_FALSE(fs::exists(f.dir / "things/fire.toml"));
    CHECK(f.files().size() == 8);
    REQUIRE(rename_art(o.files, o.library, o.art("dwarf"), "Old Dwarf", o.err)); /* a character has a title */
    CHECK(o.name_of(740) == "characters/dwarf");
    CHECK(f.text("characters/dwarf/dwarf") == "title = \"Old Dwarf\"\n");
    CHECK(o.art("Old Dwarf").first() == 740);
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
    REQUIRE_MESSAGE(at.project.files.scan(f.dir.string(), err, f.numbers), err);
    at.project.art.read(at.project.files.sprites());
    at.project.content = s.dir.string();
    at.map().tables.special_armor = {{1, "things/lamp.lit"}, {2, "things/lamp_post"}};
    const auto art = [&at](int first) {
        return *at.project.art.at(first);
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
    CHECK(o.art("trees/old_oak").first() == 700);
    CHECK(o.art("trees/old_oak").blocks == MF_MOVEBLOCK);
    CHECK_FALSE(rename_art(o.files, o.library, o.art("elm"), "trees/old oak", o.err)); /* there is one */
    CHECK(o.err.find("already") != std::string::npos);
    CHECK_FALSE(rename_art(o.files, o.library, o.art("elm"), "", o.err));
    CHECK(rename_art(o.files, o.library, o.art("elm"), "Elm", o.err)); /* it is called so */
    CHECK(o.name_of(710) == "scenery/elm");
}

TEST_CASE("a character: the folder of one of the game's added as another, the same pictures")
{
    const SpriteFolder f("studio-test-art-character");
    std::string err;

    f.sprite(1, "things/rug");
    Opened o(f);
    const std::map<int, std::string> at =
            offset_files(character_pictures((fs::path(GFX) / "characters/ratling").string()), err);

    REQUIRE_MESSAGE(at.size() == 392, err);
    CHECK(at.at(64).ends_with("walk/up.1.png"));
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
    const int rat = add_character(o.files, o.library, "Big Rat", pics, err);

    REQUIRE_MESSAGE(rat > 0, err);
    CHECK_FALSE(o.files.has_file(rat + 447));
    CHECK(o.files.all().size() == 392);
    CHECK(o.name_of(rat) == "characters/big_rat");
    CHECK(fs::exists(f.dir / "characters/big_rat/stand/up.png")); /* it does not move while it stands */
    CHECK(o.art("Big Rat").numbers.size() == (size_t)CHARACTER_PLACES);
    for (const int offset : {0, 66, 446}) {
        const std::vector<SDL_Surface *> back = read_pictures({o.files.path(rat + offset)}, err);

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
    const int bat = add_character(o.files, o.library, "Bat", pics, err);

    REQUIRE_MESSAGE(bat > 0, err);
    CHECK(std::abs(bat - rat) >= CHARACTER_PLACES);
    CHECK(fs::exists(f.dir / "characters/bat/stand/up.1.png"));
    CHECK(fs::exists(f.dir / "characters/bat/stand/up.2.png"));
    CHECK(fs::exists(f.dir / "characters/bat/stand/down.png"));
    for (auto &[offset, surface] : pics) {
        SDL_DestroySurface(surface);
    }
    REQUIRE(remove_art(o.files, o.library, o.art("Bat"), err));
    REQUIRE(remove_art(o.files, o.library, o.art("Big Rat"), err));
    CHECK(o.files.all().size() == 1);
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

    /* called as in the game's folder: the folder counts, a number in the name is part of it */
    err.clear();
    at = offset_files({"rat/stand/up.png", "rat/walk/up.8.png", "rat/attack/up.1.png", "rat/notes.png"}, err);
    CHECK(at ==
          std::map<int, std::string>{{0, "rat/stand/up.png"}, {71, "rat/walk/up.8.png"}, {192, "rat/attack/up.1.png"}});
    CHECK(err.empty());
    CHECK(offset_files({"rat/stand/up.png", "rat/stand/up.1.png"}, err).empty());
    CHECK(err == "Two files are the same picture: rat/stand/up.png and rat/stand/up.1.png");
    CHECK(offset_files({"desktop/up.8.png"}, err).empty()); /* of standing, walking or a blow? */
    CHECK(err == "up.8.png must lie in a folder that says what it shows: stand, walk, turn, attack ...");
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

    art.numbers = {40000, 40007};
    apply_art(fields, art);
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 0});
    CHECK(numbers(fields, "status") == std::vector<int64_t>{0, 0});
    art.status = 8;
    apply_art(fields, art); /* the draft's second picture stays empty */
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 0});
    CHECK(numbers(fields, "status") == std::vector<int64_t>{8, 8});
    art.status = ART_PAIR;
    apply_art(fields, art);
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 40007});
    CHECK(numbers(fields, "status") == std::vector<int64_t>{0, 0});
    art.status = 0;
    apply_art(fields, art); /* a second picture the draft had follows the first */
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 40000});
}

TEST_CASE("imported pictures are sprites of their own, called like their files")
{
    const SpriteFolder f("studio-test-import"), from("studio-test-import-from");

    f.sprite(1, "things/rug", 4, 4);
    f.sprite(2, "things/lamp", 4, 4, 20);
    Opened o(f);
    std::vector<int> made;

    write_test_png(from.dir / "picture.png", 20, 30, 200);
    std::vector<SDL_Surface *> pics = read_pictures({(from.dir / "picture.png").string()}, o.err);

    REQUIRE(pics.size() == 1);
    SDL_Surface *const pic = pics[0], *const huge = blank(NEW_SPRITE_SIZE_MAX + 1, 8);

    REQUIRE(add_things(o.files, {{"Lamp", pic}, {"lamp", pic}, {"items/Potions/Blue", pic}, {"rug", pic}}, made,
                       o.err));
    REQUIRE(made.size() == 4);
    CHECK(o.name_of(made[0]) == "things/lamp_2");
    CHECK(o.name_of(made[1]) != o.name_of(made[0]));
    CHECK(o.name_of(made[2]) == "items/potions/blue");
    CHECK(o.name_of(made[3]) == "things/rug_2");
    const SpriteInfo info = read_sprite_info(o.files.path(made[0]));

    CHECK(info.ok);
    CHECK(info.w == 32); /* padded to whole 32 pixel blocks */
    CHECK(info.h == 32);
    CHECK(info.r == 200);
    CHECK(Opened(f).files.all().size() == 6); /* the folder holds all there is to know */

    /* refusals leave everything as it was */
    const Names before = f.files();

    CHECK_FALSE(add_things(o.files, {{"a", pic}, {"b", huge}}, made, o.err));
    CHECK(o.err.find("the limit is") != std::string::npos);
    CHECK(made.empty());
    CHECK_FALSE(add_things(o.files, {{"a", pic}, {"...", pic}}, made, o.err));
    CHECK_FALSE(add_things(o.files, {}, made, o.err));
    CHECK(f.files() == before);
    CHECK(o.files.all().size() == 6);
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
    /* what some of its numbers are called today: the first ones are from its later part, pnglib */
    const std::map<int, const char *> names = {{16882, "things/chests/barrel"},
                                               {16994, "things/lamps/campfire_flames.9"},
                                               {17022, "things/lamps/campfire_flames.37"},
                                               {32720, "characters/minor_god_m"},
                                               {37, "items/money/silver_1"},
                                               {186, "items/rings/golden_sapphire_medium"},
                                               {308, "items/necklaces/lizard_teeth.9"},
                                               {480, "things/water/small_pool"},
                                               {558, "ground/earth"},
                                               {761, "things/pentagrams/clan.grey"},
                                               {1156, "scenery/walls/marble"},
                                               {1226, "things/doors/dark_sockets.shut"},
                                               {1481, "items/weapons/crystal_sword.2"},
                                               {14288, "characters/ratling"},
                                               {16391, "things/mine_walls/black.2"},
                                               {17069, "items/rings/prophets.active.3"}};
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
        const auto named = names.find(e.number);

        if (named == names.end()) {
            continue;
        }
        CAPTURE(named->second);
        SDL_Surface *a = lp.load(e, err);
        SDL_Surface *b = SDL_LoadPNG(converted.path(converted.sprites().number_of(named->second)).c_str());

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
    CHECK(compared == (int)names.size());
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
static void some_ground(const SpriteFolder &folder, NumberedSprites &sprites)
{
    std::string err;
    const auto put = [&](const char *name, std::initializer_list<int> numbers, const char *paint) {
        int n = 1;

        for (int nr : numbers) {
            folder.sprite(nr, name + ("." + std::to_string(n++)));
        }
        if (*paint) {
            std::ofstream(folder.dir / (std::string(name) + ".toml")) << "paint = \"" << paint << "\"\n";
        }
    };

    put("ground/jungle", {1003, 1005, 1006, 700}, "random");
    put("ground/tiles", {959, 960, 961, 962, 963, 964, 965, 966, 967}, "pattern");
    put("ground/marble", {40, 41, 42}, "");
    REQUIRE_MESSAGE(sprites.load(folder.dir.string(), err, folder.numbers), err);
}

TEST_CASE("ground families: painting the first picture puts down any of them, painting another one itself")
{
    const SpriteFolder folder("studio-ground");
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
    const SpriteFolder folder("studio-ground");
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
