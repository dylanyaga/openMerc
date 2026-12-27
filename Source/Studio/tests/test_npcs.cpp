/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Characters on the map and their templates. */
#include "sitting.h"
#include "world/npc_kinds.h"

TEST_CASE("an NPC moves, is edited and saved with undo")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int n = map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE];

    REQUIRE(n >= 0);

    CHECK(ed.move_npc(n, 549, 501, err));
    CHECK(map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE] == -1);
    CHECK(map.npc_at[(size_t)549 + (size_t)501 * MAP_SIZE] == n);
    CHECK(map.npcs[(size_t)n].y == 501);
    CHECK(ed.history.undo());
    CHECK(map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE] == n);
    CHECK(ed.history.redo());

    /* the only one of its kind: what is not its own yet changes in the kind, which then has the same name */
    TomlTable fields = map.npcs[(size_t)n].table;

    table_set(fields, "name", string_value("Geoffrey the Bold"));
    REQUIRE(ed.replace_npc(n, fields, err));
    CHECK(ed.history.dirty_npc_files() == 2);
    Scratch s("studio_npc_save");
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    const std::string name = "0005-geoffrey-the-bold.toml";

    CHECK(slurp(s.dir / "npcs" / name) == "# NPC 5 at 549,501\ntemp                = 205\nx                   = 549\n"
                                          "y                   = 501\n");
    CHECK(slurp(s.dir / "char_templates" / "0205-geoffrey-the-bold.toml")
                  .find("name                = \"Geoffrey the Bold\"") != std::string::npos);
    CHECK(map.npcs[(size_t)n].file == "npcs/" + name);
    /* another NPC's tile is refused */
    int other = 0;

    while (other == n || !map.npcs[(size_t)other].on_map()) {
        other++;
    }
    CHECK_FALSE(ed.move_npc(n, map.npcs[(size_t)other].x, map.npcs[(size_t)other].y, err));
}

TEST_CASE("several NPCs get the fields set at once, in one undo step, and keep their other values")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    std::vector<int> some;

    for (size_t i = 0; i < map.npcs.size() && some.size() < 3; i++) {
        if (map.npcs[i].on_map() && !map.npcs[i].deleted) {
            some.push_back((int)i);
        }
    }
    REQUIRE(some.size() == 3);
    std::vector<TomlTable> before;
    std::vector<std::string> names;

    for (int i : some) {
        before.push_back(map.npcs[(size_t)i].table);
        names.push_back(map.npcs[(size_t)i].name);
    }
    TomlTable set;

    table_set(set, "alpha", int_value(100));
    REQUIRE(ed.set_npc_fields(some, set, err));
    for (size_t k = 0; k < some.size(); k++) {
        const Npc &n = map.npcs[(size_t)some[k]];

        CHECK(table_int(n.table, "alpha") == 100);
        CHECK(n.name == names[k]); /* everything else stays each NPC's own */
        CHECK(n.x == table_int(before[k], "x"));
    }
    CHECK(ed.history.undo()); /* one step for all three */
    for (size_t k = 0; k < some.size(); k++) {
        CHECK(table_int(map.npcs[(size_t)some[k]].table, "alpha") == table_int(before[k], "alpha"));
    }
}

TEST_CASE("a new NPC is made from a template: next number, respawning where it is put, saved, undone")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    int plain = -1; /* a template that does not stand on the map */

    for (size_t i = 0; i < map.npcs.size() && plain < 0; i++) {
        if (!map.npcs[i].on_map() && map.npcs[i].x == 0 && map.npcs[i].sprite) {
            plain = (int)i;
        }
    }
    REQUIRE(plain >= 0);
    int top = 0;

    for (const Npc &n : map.npcs) {
        top = std::max(top, n.number);
    }
    const size_t before = map.npcs.size();
    const int made = ed.add_npc(plain, 560, 560, err);

    REQUIRE(made >= 0);
    const Npc &n = map.npcs[(size_t)made];

    CHECK(n.number == top + 1);
    CHECK(n.on_map());
    CHECK(n.x == 560);
    CHECK(n.kind() == map.npcs[(size_t)plain].number);
    CHECK((n.flags() & 16) != 0); /* RESPAWN: the server makes the character there */
    CHECK(map.npc_at[(size_t)560 + (size_t)560 * MAP_SIZE] == made);
    CHECK(n.name == map.npcs[(size_t)plain].name);
    std::string refused;

    CHECK(ed.add_npc(plain, 560, 560, refused) < 0); /* the tile is taken */
    CHECK_FALSE(refused.empty());
    Scratch s("studio_npc_new");
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    const std::string file = content_file_name(4, top + 1, n.name);

    CHECK(slurp(s.dir / "npcs" / file).rfind("# NPC " + std::to_string(top + 1) + " at 560,560\n", 0) == 0);
    CHECK(ed.history.undo());
    CHECK(map.npc_at[(size_t)560 + (size_t)560 * MAP_SIZE] == -1);
    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "npcs" / file));
    CHECK(map.npcs.size() == before + 1); /* the placeholder stays so indices stay */

    /* a placed NPC taken off the map is gone, its kind stays */
    const int geoffrey = map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE];

    REQUIRE(geoffrey >= 0);
    REQUIRE(ed.move_npc(geoffrey, 0, 0, err));
    CHECK(map.npcs[(size_t)geoffrey].deleted);
    CHECK(map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE] == -1);
    CHECK(map.npc_index(205) >= 0);
    CHECK(ed.history.undo());
    CHECK(map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE] == geoffrey);
    CHECK(map.npcs[(size_t)geoffrey].on_map());
}

namespace {

/* the village with a second and a third guard: one with gold of its own, one that rests elsewhere */
struct Guards {
    MapData map;
    Editor ed{map};
    int kind, first, rich, far;
    std::string err;

    Guards()
    {
        village(map);
        kind = map.npc_index(206);
        first = map.npc_index(6);
        rich = village_placed_npc(map, 900, 206, 600, 600, "gold = 70\n");
        far = village_placed_npc(map, 901, 206, 602, 600, "npc_rest_pos = 5000\nnpc_rest_dir = 3\n");
    }
    const TomlTable &table(int i) const
    {
        return map.npcs[(size_t)i].table;
    }
    TomlTable with(int i, const char *key, const TomlValue &v) const
    {
        TomlTable t = table(i);

        table_set(t, key, v);
        return t;
    }
};

} // namespace

TEST_CASE("a kind of NPC changes: all placed of it change with it, but for the values of their own, in one undo step")
{
    Guards g;
    TomlTable fields = g.with(g.kind, "sprite", int_value(4048));

    table_set(fields, "gold", int_value(5));
    REQUIRE(g.ed.replace_npc(g.kind, fields, g.err));
    for (int i : {g.first, g.rich, g.far}) {
        CHECK(g.map.npcs[(size_t)i].sprite == 4048);
        CHECK(g.map.npcs[(size_t)i].on_map());
    }
    CHECK(table_int(g.table(g.first), "gold") == 5);
    CHECK(table_int(g.table(g.rich), "gold") == 70);
    CHECK(table_int(g.table(g.far), "npc_rest_pos") == 5000);
    CHECK_FALSE(g.map.npcs[(size_t)g.kind].on_map());
    CHECK(g.ed.history.undo());
    CHECK(g.map.npcs[(size_t)g.first].sprite == 3024);
    CHECK(g.map.npcs[(size_t)g.rich].sprite == 3024);
    CHECK_FALSE(g.ed.history.dirty_npc_files() == 0); /* the files are written again as they were */
}

TEST_CASE("a placed NPC changes: what can be becomes its own, what is the kind's is refused while others follow it")
{
    Guards g;

    REQUIRE(g.ed.replace_npc(g.first, g.with(g.first, "name", string_value("Otto")), g.err));
    CHECK(g.map.npcs[(size_t)g.first].name == "Otto");
    CHECK(g.map.npcs[(size_t)g.first].own == npc_own_bit("name"));
    CHECK(g.map.npcs[(size_t)g.kind].name == "Guard");
    CHECK(g.map.npcs[(size_t)g.rich].name == "Guard");
    CHECK_FALSE(g.ed.replace_npc(g.first, g.with(g.first, "sprite", int_value(2000)), g.err));
    CHECK(g.err.rfind("sprite comes from the kind", 0) == 0);
    CHECK_FALSE(g.ed.replace_npc(g.first, g.with(g.first, "x", int_value(0)), g.err));
    /* the place is always its own, and is no value to mark */
    REQUIRE(g.ed.replace_npc(g.first, g.with(g.first, "npc_rest_dir", int_value(2)), g.err));
    CHECK(g.map.npcs[(size_t)g.first].own == npc_own_bit("name"));
    CHECK(table_int(g.table(g.kind), "npc_rest_dir") == 0);

    REQUIRE(g.ed.use_npc_kinds_values(g.first, npc_own_bit("name"), g.err));
    CHECK(g.map.npcs[(size_t)g.first].name == "Guard");
    CHECK(g.map.npcs[(size_t)g.first].own == 0u);
    CHECK(table_int(g.table(g.first), "npc_rest_dir") == 2);
}

TEST_CASE("the only NPC of its kind is edited as one with it: what was its own stays its own, the rest is the kind's")
{
    Guards g;
    const int geoffrey = g.map.npc_index(5), kind = g.map.npc_index(205);

    g.map.npcs[(size_t)geoffrey].own = npc_own_bit("gold");
    TomlTable fields = g.with(geoffrey, "gold", int_value(9));

    table_set(fields, "alpha", int_value(100));
    table_set(fields, "description", string_value("A shopkeeper."));
    table_set(fields, "npc_rest_dir", int_value(1));
    REQUIRE(g.ed.replace_npc(geoffrey, fields, g.err));
    CHECK(g.map.npcs[(size_t)geoffrey].own == npc_own_bit("gold"));
    CHECK(table_int(g.table(geoffrey), "alpha") == 100);
    CHECK(table_int(g.table(geoffrey), "gold") == 9);
    CHECK(table_int(g.table(geoffrey), "npc_rest_dir") == 1);
    CHECK(table_int(g.table(kind), "alpha") == 100);
    CHECK(table_string(g.table(kind), "description") == "A shopkeeper.");
    CHECK(table_int(g.table(kind), "gold") == 0);
    CHECK(table_int(g.table(kind), "npc_rest_dir") == 0);
    CHECK((g.map.npcs[(size_t)kind].flags() & CF_RESPAWN) == 0);
    CHECK(g.map.npcs[(size_t)geoffrey].on_map());
    CHECK(g.ed.history.undo()); /* one step for both */
    CHECK(table_int(g.table(kind), "alpha") == 0);
}

TEST_CASE("a kind of its own: the NPC as it is becomes a kind that it follows alone")
{
    Guards g;
    const int made = g.ed.make_own_npc_kind(g.rich, g.err);

    REQUIRE(made >= 0);
    const Npc &kind = g.map.npcs[(size_t)made], &rich = g.map.npcs[(size_t)g.rich];

    CHECK(rich.kind() == kind.number);
    CHECK(rich.own == 0u);
    CHECK(table_int(kind.table, "gold") == 70);
    CHECK(kind.x == 0);
    CHECK(kind.kind() == 0);
    CHECK_FALSE(kind.on_map());
    CHECK(rich.on_map());
    CHECK(g.map.placed_npcs_of(206).size() == 2);
    CHECK(g.ed.history.undo());
    CHECK(g.map.placed_npcs_of(206).size() == 3);
    CHECK(g.ed.make_own_npc_kind(g.kind, g.err) == -1);
}

TEST_CASE("a copy of a placed NPC is of the same kind with the same own values, and a moved one rests at its new place")
{
    Guards g;
    const int copy = g.ed.duplicate_npc(g.rich, g.err);

    REQUIRE(copy >= 0);
    CHECK(g.map.npcs[(size_t)copy].kind() == 206);
    CHECK(g.map.npcs[(size_t)copy].own == npc_own_bit("gold"));
    CHECK(table_int(g.table(copy), "npc_rest_pos") ==
          g.map.npcs[(size_t)copy].x + g.map.npcs[(size_t)copy].y * MAP_SIZE);
    REQUIRE(g.ed.move_npc(g.first, 610, 611, g.err));
    CHECK(table_int(g.table(g.first), "npc_rest_pos") == 610 + 611 * MAP_SIZE);
    REQUIRE(g.ed.move_npc(g.far, 612, 611, g.err));
    CHECK(table_int(g.table(g.far), "npc_rest_pos") == 5000); /* told to rest elsewhere */

    /* cut and pasted it is the same NPC; copied and pasted another one of the kind */
    const Clip cut = g.ed.cut(610, 611, 610, 611);

    CHECK(g.map.npcs[(size_t)g.first].deleted);
    REQUIRE(g.ed.paste(cut, 620, 620, g.err));
    CHECK(g.map.npc_at[(size_t)620 + (size_t)620 * MAP_SIZE] == g.first);
    CHECK(table_int(g.table(g.first), "npc_rest_pos") == 620 + 620 * MAP_SIZE);
    REQUIRE(g.ed.paste(g.ed.copy(600, 600, 600, 600), 630, 630, g.err));
    const int pasted = g.map.npc_at[(size_t)630 + (size_t)630 * MAP_SIZE];

    REQUIRE(pasted >= 0);
    CHECK(pasted != g.rich);
    CHECK(g.map.npcs[(size_t)pasted].own == npc_own_bit("gold"));
}

TEST_CASE("the list of kinds knows how many NPCs are placed of each, where, and who counts on a character")
{
    Guards g;

    CHECK(placed_counts(g.map)[206] == 3);
    CHECK(placed_counts(g.map).count(6) == 0);
    g.map.areas.clear();
    CHECK(kind_areas(g.map, 206).empty());
    g.map.areas.push_back({590, 590, 610, 610, "Camp", 0});
    g.map.areas.push_back({550, 500, 555, 505, "Gate", 0});
    CHECK(kind_areas(g.map, 206) == "2 in Camp; 1 in Gate");

    CHECK(character_users(g.map, 900).empty());
    CHECK(missed_note(g.map, {g.rich}).empty());
    table_set(g.map.npcs[(size_t)g.first].table, "npc_protect_template", int_value(900));
    table_set(g.map.npcs[(size_t)g.kind].table, "npc_protect_template", int_value(900)); /* not told twice */
    REQUIRE(character_users(g.map, 900).size() == 1);
    CHECK(missed_note(g.map, {g.rich}).find("NPC 6 (Guard)") != std::string::npos);
    CHECK(missed_note(g.map, {g.kind}).empty());    /* a kind is not taken off */
    CHECK(character_users(g.map, 180).size() == 1); /* the priest: the game's code */
    g.map.tables.labyrinth = {{50, 60, 0}, {70, 80, 901}};
    REQUIRE(character_users(g.map, 901).size() == 1);
    CHECK(character_users(g.map, 901)[0].find("part 2 of the Labyrinth") != std::string::npos);
}

namespace {

/* the NPC workspace with three guards of one kind, the first of them clicked */
struct GuardsShown : Sitting {
    int first = -1, second = -1;

    GuardsShown() : Sitting(Workspace::Npcs)
    {
        second = village_placed_npc(map(), 900, 206, 554, 503, "gold = 70\n");
        village_placed_npc(map(), 901, 206, 554, 501);
        look_at(552, 503);
        click(552, 503);
        first = picks().npcs.selected;
        REQUIRE(first == map().npc_index(6));
    }
    const Npc &npc(int i)
    {
        return map().npcs[(size_t)i];
    }
};

} // namespace

TEST_CASE("the form of one of many NPCs changes its own values; its kind is one click away and changes all of them")
{
    GuardsShown s;

    CHECK(s.screen->shows("2 others are placed"));
    CHECK(s.screen->shows("From the kind (read-only)"));
    CHECK_FALSE(s.screen->shows("Look (1)")); /* the look is the kind's */
    s.screen->click("Edit kind");
    s.screen->frame();
    CHECK(s.picks().npcs.selected == s.map().npc_index(206));
    CHECK(s.screen->shows("3 placed"));
    s.project.art.entries.push_back({"Amber Knight", ArtKind::Character, 60000, 1024, 0});
    s.screen->click("Look (1)");
    s.screen->click("##Not a character. Choose a look...");
    s.screen->type("##lookfilter", "amber");
    s.screen->click("##Amber Knight");
    s.screen->click("Apply");
    CHECK(s.npc(s.first).sprite == 60000);
    CHECK(s.npc(s.second).sprite == 60000);
    CHECK(table_int(s.npc(s.second).table, "gold") == 70);
    s.screen->click("Go to one");
    CHECK(s.npc(s.picks().npcs.selected).kind() == 206);
}

TEST_CASE("one of many NPCs becomes a kind of its own by a button, and an own value goes back to the kind's")
{
    GuardsShown s;

    s.look_at(554, 503);
    s.click(554, 503);
    REQUIRE(s.picks().npcs.selected == s.second);
    s.screen->click("Inventory (1)");
    CHECK(s.screen->shows("Own value"));
    s.screen->click("Reset to kind");
    CHECK(table_int(s.npc(s.second).table, "gold") != 70);
    CHECK(s.npc(s.second).own == 0);
    s.screen->click("Create kind from it");
    CHECK(s.npc(s.second).kind() != 206);
    s.screen->frame();
    CHECK(s.screen->shows("It is the only one"));
}

TEST_CASE("the list of kinds shows how many are placed, and a click arms the kind and shows its form")
{
    GuardsShown s;

    s.screen->click("Kinds");
    s.screen->click("206");
    CHECK(s.picks().npcs.armed == s.map().npc_index(206));
    CHECK(s.picks().npcs.selected == s.map().npc_index(206));
    CHECK(s.screen->shows("Duplicate as new kind"));
    s.look_at(556, 501);
    s.click(556, 501);
    CHECK(s.map().placed_npcs_of(206).size() == 4);
}
