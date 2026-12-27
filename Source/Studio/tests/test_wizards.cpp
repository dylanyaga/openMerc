/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The drafts behind the "Add a new ..." windows. */
#include "village.h"
#include "Common/placed_npc.h"
#include "Common/tests/ui_screen.h"
#include "app/art_wizard.h"
#include "app/template_picker.h"

TEST_CASE("the wizards on the game's content: every kind of spawner and of loot has a template to start from")
{
    MapData map;
    std::string err;
    int count = 0;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    const SpawnerKind *spawners = spawner_kinds(count);

    for (int k = 0; k < count; k++) {
        CHECK_MESSAGE(!bases_of_driver(map, spawners[k].driver).empty(), std::string(spawners[k].name));
    }
    const LootKind *loot = loot_kinds(count);

    for (int k = 0; k < count; k++) {
        const std::vector<int> bases = bases_of_driver(map, loot[k].driver);

        INFO(std::string(loot[k].name));
        REQUIRE_FALSE(bases.empty());
        CHECK(mine_walls(kind_draft(map, bases[0])).empty()); /* what only a placed one holds stays behind */
    }
}

TEST_CASE("add a new spawner: a draft from a green ball becomes a rock that spawns golems")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);

    TomlTable rock = kind_draft(map, bases_of_driver(map, IDR_GREENBALL)[0]);

    CHECK(kind_draft_problems(map, rock).empty());
    set_draft_text(rock, "", "");
    CHECK(kind_draft_problems(map, rock).size() == 1); /* it needs a name */
    set_draft_text(rock, "Odd Rock", "A rock. It hums.");
    CHECK(table_string(rock, "reference") == "odd rock");
    CHECK(draft_blocks(rock));
    set_draft_blocks(rock, false);
    CHECK_FALSE(draft_blocks(rock));
    set_chosen_templates(rock, {323, 460, 461, 462});
    CHECK(chosen_templates(rock) == std::vector<int>{323, 460, 461}); /* a nest has three choice slots */
    set_item_slot(rock, 7, 2);
    set_item_slot(rock, 8, 60);
    const int made = ed.add_item_template(rock, err);

    REQUIRE(made >= 0);
    const int placed = ed.add_item(made, 700, 700, err);

    REQUIRE(placed >= 0);
    const TomlTable &t = map.items[(size_t)placed].table;

    CHECK(table_string(t, "name") == "Odd Rock");
    CHECK(item_slot(t, 4) == 323);
    CHECK(item_slot(t, 7) == 2);
    CHECK(item_slot(t, 8) == 60);
    /* what only a spawner in use holds is not taken over */
    const TomlTable skull = kind_draft(map, bases_of_driver(map, IDR_SKULL)[0]);

    CHECK(mine_walls(skull).empty());
}

TEST_CASE("add new loot: a draft of every kind, and a treasure chest with its own list")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    TomlTable chest = kind_draft(map, bases_of_driver(map, IDR_TREASURECHEST)[0]);

    set_draft_text(chest, "Odd Chest", "A chest. It ticks.");
    set_item_slot(chest, 0, 57);
    for (size_t s = 1; s < ITEM_SLOTS; s++) {
        set_item_slot(chest, s, 0);
    }
    CHECK(kind_draft_problems(map, chest).empty());
    set_draft_text(chest, "", "");
    CHECK(kind_draft_problems(map, chest).size() == 1); /* it needs a name */
    set_draft_text(chest, "Odd Chest", "A chest. It ticks.");
    const int made = ed.add_item_template(chest, err);

    REQUIRE(made >= 0);
    const int placed = ed.add_item(made, 700, 700, err);

    REQUIRE(placed >= 0);
    CHECK(table_string(map.items[(size_t)placed].table, "name") == "Odd Chest");
    CHECK(pool_templates(map.items[(size_t)placed].table) == std::vector<int>{57});
}

TEST_CASE("add a new item: scenery with a look text is a decoration")
{
    MapData map;
    std::string err;

    village(map);
    const std::vector<std::vector<int>> bases = item_type_bases(map);
    bool found = false;

    for (size_t k = 0; k < bases.size(); k++) {
        if (std::string(item_types()[k].name) != "Decoration") {
            continue;
        }
        for (int i : bases[k]) {
            found |= map.item_templates[(size_t)i].number == 484; /* Skeleton in Chains */
        }
    }
    CHECK(found);
}

TEST_CASE("add a new item: what a draft leaves behind, and a door with a key that is not there")
{
    MapData map;
    std::string err;

    village(map);
    const std::vector<std::vector<int>> bases = item_type_bases(map);

    for (size_t k = 0; k < bases.size(); k++) {
        const ItemType &type = item_types()[k];

        if (std::string(type.name) != "Door") {
            continue;
        }
        TomlTable door = plain_draft(map, bases[k][0]);

        table_set(door, "current_damage", int_value(5));
        set_item_slot(door, 0, 4000000);
        CHECK(plain_problems(map, type, door).empty()); /* 65500 and above: no key opens it */
        set_item_slot(door, 0, 4540);
        CHECK(plain_problems(map, type, door).size() == 1);
    }
    TomlTable used = map.item_templates[(size_t)bases[0][0]].table;

    table_set(used, "current_damage", int_value(5));
    map.item_templates[(size_t)bases[0][0]].table = used;
    CHECK_FALSE(table_find(plain_draft(map, bases[0][0]), "current_damage"));
}

TEST_CASE("add a new NPC: the template is off the map, placing it makes an NPC, undo takes both back")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    TomlTable draft = npc_draft(map, npc_role_bases(map)[0][0]);

    set_npc_text(draft, "Odd Beast", "A beast.");
    const ArtLibrary with{{{"Beast", ArtKind::Character, (int)table_int(draft, "sprite"), 1024, 0}}}, without;

    CHECK(npc_problems(npc_roles()[0], draft, with).empty());
    CHECK(npc_problems(npc_roles()[0], draft, without) == std::vector<std::string>{"Choose a character's picture."});
    const int made = ed.add_char_template(draft, err);

    REQUIRE(made >= 0);
    CHECK(map.npcs[(size_t)made].name == "Odd Beast");
    CHECK_FALSE(map.npcs[(size_t)made].on_map());
    CHECK((map.npcs[(size_t)made].flags() & 16) == 0);
    const int number = map.npcs[(size_t)made].number;
    const int placed = ed.add_npc(made, 560, 560, err);

    REQUIRE(placed >= 0);
    CHECK(map.npcs[(size_t)placed].number == number + 1);
    CHECK(map.npcs[(size_t)placed].on_map());
    Scratch s("studio_npc_wizard");
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    CHECK(fs::exists(s.dir / "char_templates" / content_file_name(4, number, "Odd Beast")));
    CHECK(ed.history.undo());
    CHECK(ed.history.undo());
    CHECK(map.npcs[(size_t)made].deleted);
}

TEST_CASE("add a new portal: an end with a look of its own is still a portal that can be placed as a pair")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int magic = template_index(map, 179);

    REQUIRE(magic >= 0);
    TomlTable own = map.item_templates[(size_t)magic].table;

    set_draft_text(own, "Odd Portal", "A portal. It leans.");
    const int made = ed.add_item_template(own, err);

    REQUIRE(made >= 0);
    REQUIRE(free_tile(map, 700, 700));
    REQUIRE(free_tile(map, 712, 703));
    const int first = add_portal(ed, made, 700, 700, magic, 712, 703, err);

    REQUIRE(first >= 0);
    CHECK(map.items[(size_t)first].name == "Odd Portal");
}

TEST_CASE("a draft is placed from a kind that is there when only its name, texts and slots are its own")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int skull = bases_of_driver(map, IDR_SKULL)[0];
    TomlTable draft = kind_draft(map, skull);

    set_draft_text(draft, "Grinning Skull", "Its teeth are gold.");
    CHECK(kind_for_draft(map, draft) == skull);
    const int placed = ed.add_item(skull, 700, 700, err, draft);

    REQUIRE(placed >= 0);
    const PlacedItem &it = map.items[(size_t)placed];

    CHECK(it.name == "Grinning Skull");
    CHECK(table_string(it.table, "description") == "Its teeth are gold.");
    CHECK(mine_walls(it.table).empty());
    CHECK((it.own & (OWN_NAME | OWN_DESCRIPTION)) == (OWN_NAME | OWN_DESCRIPTION));
    CHECK((it.own & OWN_SPRITE) == 0);

    TomlTable other = draft;

    set_draft_blocks(other, !draft_blocks(other));
    CHECK(kind_for_draft(map, other) == -1); /* it works in another way */
    other = draft;
    table_set(other, "sprite", int_value(16510));
    CHECK(kind_for_draft(map, other) == -1); /* it looks different */
    CHECK(kind_for_draft(map, map.item_templates[(size_t)template_index(map, 90)].table) == -1); /* a key: taken */
}

TEST_CASE("of several kinds a draft fits, the one it differs from least is taken")
{
    MapData map;

    village(map);
    const int second =
            village_template(map, 901, "name = \"Sign\"\ndescription = \"Bank\"\nsprite = 1186\nflags = 17\n");

    village_template(map, 902, "name = \"Post\"\ndescription = \"Inn\"\nsprite = 1186\nflags = 17\n");
    TomlTable draft = map.item_templates[(size_t)second].table;

    CHECK(kind_for_draft(map, draft) == second);
    table_set(draft, "name", string_value("Sign (Bank)"));
    CHECK(kind_for_draft(map, draft) == second);
}

TEST_CASE("a portal's ends have names of their own")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int magic = template_index(map, 179);
    TomlTable own = map.item_templates[(size_t)magic].table;

    set_draft_text(own, "To the Mill", "It hums.");
    const int first = add_portal(ed, magic, 700, 700, magic, 712, 703, err, {}, own);

    REQUIRE(first >= 0);
    CHECK(map.items[(size_t)first].name == "Magic Portal");
    const PlacedItem &second = map.items[(size_t)map.item_at(712, 703)];

    CHECK(second.name == "To the Mill");
    CHECK(std::abs(destination_of(second.table, 712, 703).x - 700) <= 1); /* next to the first end */
}

TEST_CASE("an NPC draft is placed from a kind that is there when only what may be its own is different")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int guard = map.npc_index(206);

    for (const std::vector<int> &bases : npc_role_bases(map)) {
        for (int i : bases) {
            CHECK(map.npcs[(size_t)i].kind() == 0); /* a new one starts from a kind */
        }
    }
    TomlTable draft = npc_draft(map, guard);

    CHECK(npc_kind_for_draft(map, draft) == guard);
    set_npc_text(draft, "Old Guard", "He has seen it all.");
    table_set(draft, "gold", int_value(12));
    REQUIRE(npc_kind_for_draft(map, draft) == guard);
    const int made = ed.add_npc(guard, 560, 560, err, draft);

    REQUIRE(made >= 0);
    const Npc &n = map.npcs[(size_t)made];

    CHECK(n.kind() == 206);
    CHECK(n.name == "Old Guard");
    CHECK(table_int(n.table, "gold") == 12);
    CHECK(n.own == (npc_own_bit("name") | npc_own_bit("reference") | npc_own_bit("description") | npc_own_bit("gold")));
    CHECK(n.on_map());
    CHECK(map.npcs[(size_t)guard].name == "Guard");

    CHECK(npc_kind_for_draft(map, scale_npc(draft, npc_level(draft) + 20)) == -1); /* another strength: a new kind */
    table_set(draft, "sprite", int_value(4048));
    CHECK(npc_kind_for_draft(map, draft) == -1);
}

TEST_CASE("a spawner calls up kinds; an NPC protects one that lives under its number")
{
    MapData map;

    village(map);
    const auto offers = [](const std::vector<PickEntry> &all, int number) {
        return std::any_of(all.begin(), all.end(),
                           [number](const PickEntry &e) { return e.number == number && e.offered; });
    };

    CHECK(offers(spawn_entries(map), 206));
    CHECK_FALSE(offers(spawn_entries(map), 6));
    CHECK(offers(char_entries(map), 6));
    CHECK_FALSE(offers(char_entries(map), 206)); /* its NPCs live under numbers of their own */
    CHECK(offers(char_entries(map), 1024));      /* called up: lives under the kind's number */
}

TEST_CASE("add new art: walls get a lowered picture after each of theirs, unless they were given or are to have none")
{
    ArtWizard w;
    ArtWizardEnv env;
    UiScreen screen([&] { art_wizard(w, env); }, 700.f, 900.f);
    /* the pictures 64 high that were read, as what they are, and what comes of them */
    const auto fit = [&](int kind, int pictures, bool paired) {
        w.frame.start();
        screen.frame();
        w.kind = kind;
        w.paired = paired;
        w.fit.trim = false;
        for (int i = 0; i < pictures; i++) {
            w.read.push_back(blank(32, 64));
            paint(w.read.back(), 0, 0, 32, 64, 10, 20, 30);
        }
        w.frame.step = 2;
        w.stale = true;
        screen.frame();
        screen.frame();
        return w.fitted.size();
    };
    const auto cut = [&](size_t picture) { /* its lower part alone is there */
                                           const SDL_Surface *s = w.fitted[picture];

                                           return !alpha_at(w.fitted[picture], 5, s->h - w.keep - 1) &&
                                                  alpha_at(w.fitted[picture], 5, s->h - 1);
    };
    const char *const HOW_HIGH = "Height when walls are hidden";

    REQUIRE(fit(WIZARD_WALL, 2, false) == 4);
    CHECK_FALSE(cut(0));
    CHECK(cut(1));
    CHECK_FALSE(cut(2));
    CHECK(cut(3));
    CHECK(screen.has(HOW_HIGH));

    REQUIRE(fit(WIZARD_WALL, 2, true) == 2);
    CHECK_FALSE(cut(1));
    CHECK_FALSE(screen.has(HOW_HIGH));

    REQUIRE(fit(WIZARD_WALL, 2, false) == 4);
    screen.click("Lower it while walls are hidden");
    screen.frame();
    CHECK(w.fitted.size() == 2); /* two tables */
    CHECK_FALSE(cut(1));
    CHECK_FALSE(screen.has(HOW_HIGH));
    CHECK_FALSE(screen.has("Walls hidden"));
    REQUIRE(fit(WIZARD_WALL, 1, false) == 2); /* the next one is asked anew */

    REQUIRE(fit(0, 1, false) == 1);
    CHECK_FALSE(screen.has(HOW_HIGH));
    CHECK_FALSE(screen.has("Lower it while walls are hidden"));

    const std::vector<ObjectAnim> &anims = object_anims();

    for (size_t i = 1; i < anims.size(); i++) { /* a thing that moves looks the same while walls are hidden */
        CAPTURE(anims[i].name);
        REQUIRE(fit((int)i + 1, anims[i].frames, false) == (size_t)anims[i].frames);
        CHECK_FALSE(cut(1));
        CHECK_FALSE(screen.has(HOW_HIGH));
    }
}

TEST_CASE("add new art: another kind of thing starts without the light of the one before")
{
    ArtWizard w;
    ArtWizardEnv env;
    UiScreen screen([&] { art_wizard(w, env); }, 700.f, 900.f);

    w.frame.start();
    screen.frame();
    screen.click("Object with two states");
    w.light = {ArtForm::DoorX, 12, 3, 4};
    screen.click("Object with two states"); /* the same: nothing is lost */
    CHECK(w.light.form == ArtForm::DoorX);
    screen.click("Walls and trees");
    CHECK(w.light == ArtLight());
}
