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
#include "village.h"

TEST_CASE("the sprite files are found and a sprite's size and colour are read")
{
    SpriteFiles files;
    std::string err;

    REQUIRE(files.scan(GFX, err));
    CHECK(files.count() > 10000);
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

    REQUIRE(map.load(CONTENT, err));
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

    REQUIRE(files.scan(REPO + "/../Resources/Graphics", err));
    std::vector<int> have;

    for (int k = 0; k < CHARACTER_BLOCK; k++) {
        if (files.has_file(14288 + k)) {
            have.push_back(k);
        }
    }
    CHECK(have == offsets);
}

TEST_CASE("the art library is written and read back; its numbers are not given out")
{
    Scratch s("studio-test-art");
    ArtLibrary art;
    std::string err;

    CHECK(art.load(s.dir.string(), err));
    CHECK(art.entries.empty());
    art.entries.push_back({"A \"quoted\" lamp", ArtKind::Object, FIRST_NEW_SPRITE, 8, 2});
    art.entries.push_back({"Golem", ArtKind::Character, 64512, CHARACTER_BLOCK, 0});
    art.entries.push_back({"Bush", ArtKind::Wall, FIRST_NEW_SPRITE + 8, 2, 0, 0});
    art.entries.push_back({"Mist", ArtKind::Wall, FIRST_NEW_SPRITE + 10, 2, 0, MF_SIGHTBLOCK});
    art.entries.push_back({"Dwarf", ArtKind::Character, 63440, CHARACTER_BLOCK, 0, 0, {}, "old_dwarf"});
    art.entries.push_back({"Ghost", ArtKind::Character, 62416, CHARACTER_BLOCK, 0, 0, {ArtForm::NoShadow}});
    art.entries.push_back({"Prisoner", ArtKind::Object, FIRST_NEW_SPRITE + 12, 2, 0, 0, {}, "old_dwarf"});
    REQUIRE(art.save(s.dir.string(), err));
    ArtLibrary again;

    REQUIRE(again.load(s.dir.string(), err));
    REQUIRE(again.entries.size() == 7);
    CHECK(again.entries[6].figure == "old_dwarf"); /* an object that is somebody has one too */
    CHECK(again.entries[6].light == ArtLight{});
    CHECK(again.entries[0].figure.empty());
    CHECK(again.entries[1].figure.empty());
    CHECK(again.entries[4].figure == "old_dwarf"); /* what Sprite Studio draws it from */
    CHECK(again.entries[4].light.form == ArtForm::Thing);
    CHECK(again.entries[5].figure.empty());
    CHECK(again.entries[5].light.form == ArtForm::NoShadow);
    CHECK(again.entries[2].blocks == 0);
    CHECK(again.entries[3].blocks == MF_SIGHTBLOCK);
    CHECK(again.entries[3].light.form == ArtForm::Thing);
    CHECK(again.entries[3].light.flame == -1);
    CHECK(again.entries[0].name == "A \"quoted\" lamp");
    CHECK(again.entries[1].kind == ArtKind::Character);
    CHECK(again.at(FIRST_NEW_SPRITE + 7) == &again.entries[0]);
    CHECK_FALSE(again.at(FIRST_NEW_SPRITE + 14));
    s.write("art.toml", "art = [ [\"x\", \"nothing\", 1, 1, 0] ]\n");
    CHECK_FALSE(again.load(s.dir.string(), err));
    s.write("art.toml", "art = [ [\"x\", \"wall\", 1, 2, 0, \"wind\"] ]\n"); /* no such thing to block */
    CHECK_FALSE(again.load(s.dir.string(), err));
    s.write("art.toml", "art = [ [\"x\", \"character\", 1, 2, 0, 5] ]\n"); /* a figure has a name */
    CHECK_FALSE(again.load(s.dir.string(), err));
    s.write("art.toml", "art = [ [\"x\", \"object\", 1, 2, 0, \"thing\", -1, 0, 0, 5] ]\n");
    CHECK_FALSE(again.load(s.dir.string(), err));
    s.write("art.toml",
            "art = [ [\"x\", \"floor\", 1, 2, 0, \"thing\", -1, 0, 0, \"y\"] ]\n"); /* the ground is nobody */
    CHECK_FALSE(again.load(s.dir.string(), err));
    write_test_png(s.dir / "00001.png", 32, 32, 10);
    SpriteFiles files;

    REQUIRE(files.scan(s.dir.string(), err));
    files.hold(FIRST_NEW_SPRITE, 8);
    CHECK(files.next_free() == FIRST_NEW_SPRITE + 8);
    CHECK(files.next_character() == 64464);
    files.hold(64464 + 7, 1); /* kept, without a picture */
    write_test_png(s.dir / "63445.png", 32, 32, 10);
    REQUIRE(files.scan(s.dir.string(), err));
    CHECK(files.next_character() == 64464); /* only the picture is known again */
    files.hold(64464 + 7, 1);
    CHECK(files.next_character() == 62416);
}

TEST_CASE("the art library: the reason why it was not written is gone with the next time that worked")
{
    Scratch s("studio-test-art-note");
    ArtLibrary art;
    std::string err;

    CHECK_FALSE(art.save((s.dir / "not there").string(), err));
    CHECK_FALSE(err.empty());
    REQUIRE(art.save(s.dir.string(), err));
    CHECK(err.empty());
}

TEST_CASE("the art library knows when another program has written it")
{
    Scratch s("studio-test-art-changed");
    const std::string dir = s.dir.string();
    const auto later = [&s](int seconds) { /* two writes at once can have the same time */
                                           fs::last_write_time(s.dir / "art.toml",
                                                               fs::last_write_time(s.dir / "art.toml") +
                                                                       std::chrono::seconds(seconds));
    };
    ArtLibrary art;
    std::string err;

    CHECK_FALSE(art.changed(dir)); /* there is none */
    REQUIRE(art.load(dir, err));
    CHECK_FALSE(art.changed(dir));
    s.write("art.toml", "art = []\n");
    CHECK(art.changed(dir));
    REQUIRE(art.load(dir, err));
    CHECK_FALSE(art.changed(dir));
    later(1);
    CHECK(art.changed(dir));
    REQUIRE(art.save(dir, err)); /* its own writing is no news */
    CHECK_FALSE(art.changed(dir));
    later(1);
    art.known(dir);
    CHECK_FALSE(art.changed(dir));
}

TEST_CASE("the numbers of sprites: by the file's name, and the sets that are free for a character")
{
    CHECK(sprite_number("00551.png") == 551);
    CHECK(sprite_number(sprite_file(64464)) == 64464);
    for (const char *no : {"stone_red.png", "0551.png", "000551.png", "00551.PNG", "00551.png.tmp", "0055a.png", ""}) {
        CHECK_MESSAGE(sprite_number(no) == 0, no);
    }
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

TEST_CASE("what art is to the light is written and read back")
{
    std::vector<Art> art, again;
    std::string err;

    for (int i = 0; i < ART_FORMS; i++) {
        Art a;

        a.name = "thing " + std::to_string(i);
        a.kind = i % 2 ? ArtKind::Wall : ArtKind::Object;
        a.first = 100 + i;
        a.light.form = (ArtForm)i;
        a.light.flame = i < 2 ? i * 40 : -1; /* the top row is one too */
        a.light.stand_x = i % 3 - 1;
        a.light.stand_y = i % 4 ? 0 : -5;
        art.push_back(a);
    }
    REQUIRE(art_from_toml(art_toml(art), again, err));
    REQUIRE(again.size() == art.size());
    for (size_t i = 0; i < art.size(); i++) {
        CHECK(again[i].light == art[i].light);
        CHECK(again[i].kind == art[i].kind);
    }
    CHECK(art_from_toml("art = [ [\"old\", \"wall\", 1, 2, 0, \"way\"] ]", again, err)); /* it need not say */
    for (const char *bad :
         {"[\"x\", \"object\", 1, 1, 0, \"cloud\"]", "[\"x\", \"object\", 1, 1, 0, \"wall\", \"top\"]",
          "[\"x\", \"object\", 1, 1, 0, \"wall\", -2]", "[\"x\", \"object\", 1, 1, 0, \"wall\", 2, 3, 4, 5]",
          "[\"x\", \"object\", 1, 1, 0, \"wall\", 2, 99]", "[\"x\", \"object\", 1, 99999, 0]", "[\"x\", \"object\"]",
          "7"}) {
        CAPTURE(bad);
        CHECK_FALSE(art_from_toml(std::string("art = [ ") + bad + " ]", again, err));
        CHECK(again.empty());
        CHECK_FALSE(err.empty());
    }
}

TEST_CASE("the game's scenery, doors and lamps are declared, so the light knows what they are")
{
    MapData map;
    ArtLibrary art;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    REQUIRE(art.load(GFX, err));
    const auto form = [&art](int nr) {
        const Art *a = art.at(nr);

        return a ? a->light.form : ArtForm::Thing;
    };
    std::set<int> unnamed;

    for (const Tile &t : map.tiles) {
        if (t.fsprite && !art.at(t.fsprite)) {
            unnamed.insert(t.fsprite);
        }
    }
    CHECK(unnamed == std::set<int>()); /* scenery on the map without an entry in art.toml */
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
        if (number("driver", 0) == IDR_DOOR && number("flags", 0) & IF_SIGHTBLOCK && form(shut) == ArtForm::Thing) {
            doors.insert(shut);
        }
        for (size_t i = 0; i < 2; i++) {
            const int nr = number("sprite", i) ? number("sprite", i) : shut;
            const Art *a = art.at(nr);

            if (number("light", i) > 0 && nr && (!a || a->light.flame < 0)) {
                dark.insert(nr);
            }
        }
    }
    CHECK(doors == std::set<int>()); /* doors that block the sight and are only a thing to the light */
    CHECK(dark == std::set<int>());  /* lamps whose flame has no place */
}

TEST_CASE("art is added as a run of numbers and can be taken out again")
{
    namespace fs = std::filesystem;
    Scratch s("studio-test-art-add");
    SpriteFiles files;
    ArtLibrary library;
    std::string err;

    write_test_png(s.dir / "00001.png", 32, 32, 10);
    write_test_png(s.dir / "sheet.png", 64, 32, 90); /* two 32 x 32 cells */
    REQUIRE(files.scan(s.dir.string(), err));
    files.hold(FIRST_NEW_SPRITE + 1, 1); /* a gap of one number is too small for two pictures */
    std::vector<SDL_Surface *> pics = read_sheet((s.dir / "sheet.png").string(), 2, 1, err);

    REQUIRE(pics.size() == 2);
    Art art;

    art.name = "Lamp";
    art.status = ART_PAIR;
    REQUIRE(add_art(files, library, s.dir.string(), art, pics, err) == FIRST_NEW_SPRITE + 2);
    free_frames(pics);
    CHECK(files.has_file(FIRST_NEW_SPRITE + 3));
    REQUIRE(library.entries.size() == 1);
    CHECK(library.entries[0].count == 2);
    CHECK(files.next_run(2) == FIRST_NEW_SPRITE + 4);
    CHECK(folder_pictures(s.dir.string()).size() == 4);
    ArtLibrary again;

    REQUIRE(again.load(s.dir.string(), err));
    CHECK(again.entries.size() == 1);
    REQUIRE(remove_art(files, library, s.dir.string(), 0, err));
    CHECK(library.entries.empty());
    CHECK_FALSE(files.has_file(FIRST_NEW_SPRITE + 2));
    CHECK(files.next_run(2) == FIRST_NEW_SPRITE + 2);
    CHECK(fs::exists(s.dir / ".removed" / (std::to_string(FIRST_NEW_SPRITE + 2) + ".png")));
    CHECK(add_art(files, library, s.dir.string(), art, {}, err) == -1);
}

TEST_CASE("a character: exported, added back into a block of its own, the same pictures")
{
    namespace fs = std::filesystem;
    Scratch s("studio-test-art-character");
    SpriteFiles real, files;
    ArtLibrary library;
    std::string err;

    REQUIRE(real.scan(REPO + "/../Resources/Graphics", err));
    REQUIRE(export_character(real, 14288, (s.dir / "set").string(), err) == 392);
    CHECK(export_character(real, 14288, (s.dir / "set").string(), err) == -1); /* nothing is replaced */

    write_test_png(s.dir / "00001.png", 32, 32, 10);
    REQUIRE(files.scan(s.dir.string(), err));
    CHECK(files.next_character() == 64464); /* a set of the game's: 2000 + n * 1024 */
    const std::map<int, std::string> at = offset_files(folder_pictures((s.dir / "set").string()), err);

    REQUIRE(at.size() == 392);
    std::map<int, SDL_Surface *> pics;

    for (const auto &[offset, file] : at) {
        const std::vector<SDL_Surface *> one = read_pictures({file}, err);

        REQUIRE(one.size() == 1);
        pics[offset] = one[0];
    }
    std::map<int, SDL_Surface *> none;

    CHECK(add_character(files, library, s.dir.string(), "Rat", none, err) == -1);
    SDL_DestroySurface(pics[447]); /* a set with one picture left out is taken as it is */
    pics.erase(447);
    REQUIRE(add_character(files, library, s.dir.string(), "Rat", pics, err) == 64464);
    CHECK_FALSE(files.has_file(64464 + 447));
    CHECK(files.count() == 392);
    CHECK(library.entries[0].count == CHARACTER_BLOCK);
    CHECK(files.next_character() == 63440);
    for (const int offset : {0, 66, 446}) {
        const std::vector<SDL_Surface *> back = read_pictures({files.path(64464 + offset)}, err);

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
    for (auto &[offset, surface] : pics) {
        SDL_DestroySurface(surface);
    }
    MapData map;
    SpriteKinds kinds;

    village(map);
    kinds.build(map, &library);
    CHECK(kinds.of(64464) == SpriteKind::Character);
    REQUIRE(remove_art(files, library, s.dir.string(), 0, err));
    CHECK(files.count() == 1);
    CHECK(files.next_character() == 64464);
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
    Art art;

    art.first = FIRST_NEW_SPRITE + 1000; /* past any art added with Studio */
    art.count = 1;
    CHECK(art_uses(map, art).empty());
    art.first = map.at(0, 0).sprite;
    CHECK_FALSE(art_uses(map, art).empty());
}

TEST_CASE("a PNG is imported as the next free sprite, refused when the number or the picture is wrong")
{
    Scratch s("studio-test-import");
    SpriteFiles files;
    std::string err;

    write_test_png(s.dir / "00001.png", 4, 4, 10);
    write_test_png(s.dir / (std::to_string(FIRST_NEW_SPRITE) + ".png"), 4, 4, 20); /* the first new number is taken */
    REQUIRE(files.scan(s.dir.string(), err));
    CHECK(files.next_free() == FIRST_NEW_SPRITE + 1);
    CHECK(files.next_free(1, 5) == 2);

    write_test_png(s.dir / "picture.png", 20, 30, 200);
    CHECK(files.import_png((s.dir / "picture.png").string(), FIRST_NEW_SPRITE + 1, true, err));
    CHECK(files.has_file(FIRST_NEW_SPRITE + 1));
    CHECK(files.count() == 3);
    CHECK(files.next_free() == FIRST_NEW_SPRITE + 2);
    const SpriteInfo info = read_sprite_info(files.path(FIRST_NEW_SPRITE + 1));

    CHECK(info.ok);
    CHECK(info.w == 32); /* padded to whole 32 pixel blocks */
    CHECK(info.h == 32);
    CHECK(info.r == 200);
    /* the folder only holds the picture; scanning again finds it */
    SpriteFiles again;

    REQUIRE(again.scan(s.dir.string(), err));
    CHECK(again.has_file(FIRST_NEW_SPRITE + 1));
    CHECK(again.count() == 3);

    /* refusals leave everything as it was */
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), FIRST_NEW_SPRITE + 1, true, err)); /* taken */
    CHECK(err.find("already") != std::string::npos);
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), ITEM_SPRITE_MAX + 1, true,
                                 err)); /* above an item's limit */
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), CLIENT_SPRITE_MAX + 1, false,
                                 err)); /* above the client's table */
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), 0, true, err));
    CHECK_FALSE(files.import_png((s.dir / "missing.png").string(), FIRST_NEW_SPRITE + 2, true, err));
    s.write("notpng.png", "this is not a picture");
    CHECK_FALSE(files.import_png((s.dir / "notpng.png").string(), FIRST_NEW_SPRITE + 2, true, err));
    write_test_png(s.dir / "huge.png", 600, 20, 1);
    CHECK_FALSE(files.import_png((s.dir / "huge.png").string(), FIRST_NEW_SPRITE + 2, true, err));
    CHECK(err.find("the limit is") != std::string::npos);
    CHECK_FALSE(files.has_file(FIRST_NEW_SPRITE + 2));
    CHECK(files.next_free() == FIRST_NEW_SPRITE + 2);
}

TEST_CASE("a sheet is cut into equal cells, one sprite each, refused when it does not divide")
{
    Scratch s("studio-test-sheet");
    SpriteFiles files;
    std::string err;
    std::vector<int> made;

    write_test_png(s.dir / "00001.png", 4, 4, 10);
    REQUIRE(files.scan(s.dir.string(), err));
    write_test_png(s.dir / "sheet.png", 12, 4, 90); /* three 4 x 4 cells */
    CHECK_FALSE(files.import_sheet((s.dir / "sheet.png").string(), 5, 1, FIRST_NEW_SPRITE, made, err));
    CHECK(err.find("divide") != std::string::npos);
    CHECK(files.count() == 1);
    REQUIRE(files.import_sheet((s.dir / "sheet.png").string(), 3, 1, FIRST_NEW_SPRITE, made, err));
    REQUIRE(made.size() == 3);
    CHECK(made[0] == FIRST_NEW_SPRITE);
    CHECK(made[2] == FIRST_NEW_SPRITE + 2);
    for (int nr : made) {
        const SpriteInfo info = read_sprite_info(files.path(nr));

        CHECK(info.ok);
        CHECK(info.w == 32); /* each cell is padded to a whole block */
        CHECK(info.h == 32);
        CHECK(info.r == 90);
    }
    REQUIRE(files.import_sheet((s.dir / "sheet.png").string(), 1, 1, FIRST_NEW_SPRITE, made,
                               err)); /* goes round the taken ones */
    CHECK(made[0] == FIRST_NEW_SPRITE + 3);
    CHECK(files.count() == 5);
}

TEST_CASE("a sprite import leaves no temporary file and never replaces a picture")
{
    Scratch s("studio_import_tmp_test");
    std::string err;

    fs::create_directories(s.dir / "gfx");
    write_test_png(s.dir / "gfx" / "00001.png", 4, 4, 10);
    write_test_png(s.dir / "picture.png", 8, 8, 200);
    SpriteFiles files;

    REQUIRE(files.scan((s.dir / "gfx").string(), err));
    REQUIRE(files.import_png((s.dir / "picture.png").string(), FIRST_NEW_SPRITE, true, err));
    int tmp = 0;

    for (const auto &e : fs::directory_iterator(s.dir / "gfx")) {
        tmp += e.path().extension() == ".tmp";
    }
    CHECK(tmp == 0);
    CHECK(fs::exists(s.dir / "gfx" / (std::to_string(FIRST_NEW_SPRITE) + ".png")));
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), FIRST_NEW_SPRITE, true, err));
}

TEST_CASE("the original packaged graphics are read and match the converted sprites")
{
    const fs::path pack = fs::path(STUDIO_SOURCE_DIR) / "../../Resources/Packaged Graphics";
    const fs::path converted = fs::path(STUDIO_SOURCE_DIR) / "../../Resources/Graphics";

    if (!fs::exists(pack / "gx00.idx") || !fs::exists(converted)) {
        MESSAGE("no Resources checkout: skipped");
        return;
    }
    LegacyPack lp;
    std::string err;

    REQUIRE(lp.open(pack.string(), err));
    int gx = 0, png = 0, compared = 0;

    for (const PackEntry &e : lp.entries()) {
        gx += e.kind == PackKind::Gx00;
        png += e.kind == PackKind::PngLib;
    }
    CHECK(gx == 13099);
    CHECK(png == 854);
    for (const PackEntry &e : lp.entries()) {
        char name[16];

        snprintf(name, sizeof(name), "%05d.png", e.number);
        if (e.number % 37 != 0 && e.kind == PackKind::Gx00) {
            continue; /* a sample of the gx00 sprites, every pnglib one */
        }
        if (!fs::exists(converted / name) || e.w > 600) {
            continue;
        }
        SDL_Surface *a = lp.load(e, err);
        SDL_Surface *b = SDL_LoadPNG((converted / name).string().c_str());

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

TEST_CASE("pictures from a pack are imported all or none, with their numbers kept where free")
{
    Scratch s("studio_pack_import_test");
    std::string err;

    fs::create_directories(s.dir / "gfx");
    write_test_png(s.dir / "gfx" / "00001.png", 4, 4, 10);
    SpriteFiles files;

    REQUIRE(files.scan((s.dir / "gfx").string(), err));
    SDL_Surface *a = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *b = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *big = SDL_CreateSurface(NEW_SPRITE_SIZE_MAX + 1, 8, SDL_PIXELFORMAT_RGBA32);
    std::vector<int> made;

    CHECK_FALSE(files.import_surfaces({a, big}, {0, 0}, made, err));
    CHECK_FALSE(fs::exists(s.dir / "gfx" / (std::to_string(FIRST_NEW_SPRITE) + ".png")));
    CHECK(files.import_surfaces({a, b}, {40000, 1}, made, err)); /* 1 is taken: the next free */
    REQUIRE(made.size() == 2);
    CHECK(made[0] == 40000);
    CHECK(made[1] == FIRST_NEW_SPRITE);
    CHECK(fs::exists(s.dir / "gfx" / "40000.png"));
    SDL_DestroySurface(a);
    SDL_DestroySurface(b);
    SDL_DestroySurface(big);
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

TEST_CASE("ground families: every sprite ground_variant can return is in its family, and only bases have variants")
{
    std::set<int> bases;

    for (const GroundFamily &g : ground_families()) {
        bases.insert(g.base);
        CHECK(g.sprites.front() == g.base);
        for (int roll = 0; roll < 9; roll++) {
            for (int x = 0; x < 3; x++) {
                for (int y = 0; y < 3; y++) {
                    const int got = ground_variant(g.base, x, y, [roll](int n) { return std::min(roll, n - 1); });

                    CHECK(std::count(g.sprites.begin(), g.sprites.end(), got) == 1);
                }
            }
        }
        for (int s : g.sprites) { /* a variant is not a base: painting it stays as it is */
            if (s != g.base) {
                CHECK(ground_variant(s, 0, 0, [](int) { return 1; }) == s);
                CHECK(ground_family_of(s) == &g);
            }
        }
    }
    CHECK(bases == std::set<int>{1003, 542, 551, 133, 142, 170, 704, 950, 959, 16670, 16933});
    CHECK(ground_family_of(1) == nullptr);
    /* the rolls cover the whole family: every sprite of a random family comes out for some roll */
    for (const GroundFamily &g : ground_families()) {
        if (g.at_random) {
            std::set<int> seen;

            for (int roll = 0; roll < 9; roll++) {
                seen.insert(ground_variant(g.base, 0, 0, [roll](int n) { return std::min(roll, n - 1); }));
            }
            CHECK(seen.size() == g.sprites.size());
        }
    }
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

    REQUIRE(map.load(CONTENT, err));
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

    REQUIRE(map.load(CONTENT, err));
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
