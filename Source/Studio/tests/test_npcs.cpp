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
#include "village.h"

TEST_CASE("an NPC moves, is edited and saved with undo")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int n = map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE];

    REQUIRE(n >= 0);
    const std::string file = map.npcs[(size_t)n].file;

    CHECK(ed.move_npc(n, 549, 501, err));
    CHECK(map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE] == -1);
    CHECK(map.npc_at[(size_t)549 + (size_t)501 * MAP_SIZE] == n);
    CHECK(map.npcs[(size_t)n].y == 501);
    CHECK(ed.history.undo());
    CHECK(map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE] == n);
    CHECK(ed.history.redo());

    TomlTable fields = map.npcs[(size_t)n].table;

    table_set(fields, "name", string_value("Geoffrey the Bold"));
    REQUIRE(ed.replace_npc(n, fields, err));
    CHECK(ed.history.dirty_npc_files() == 1);
    Scratch s("studio_npc_save");
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), err, written));
    const std::string name = "0005-geoffrey-the-bold.toml";
    const std::string text = slurp(s.dir / "char_templates" / name);

    CHECK(text.rfind("# character template 5\n", 0) == 0);
    CHECK(text.find("name                = \"Geoffrey the Bold\"") != std::string::npos);
    CHECK(text.find("y                   = 501") != std::string::npos);
    CHECK(map.npcs[(size_t)n].file == name);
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
    CHECK((n.flags() & 16) != 0); /* RESPAWN: the server makes the character there */
    CHECK(map.npc_at[(size_t)560 + (size_t)560 * MAP_SIZE] == made);
    CHECK(n.name == map.npcs[(size_t)plain].name);
    std::string refused;

    CHECK(ed.add_npc(plain, 560, 560, refused) < 0); /* the tile is taken */
    CHECK_FALSE(refused.empty());
    Scratch s("studio_npc_new");
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), err, written));
    const std::string file = content_file_name(4, top + 1, n.name);

    CHECK(slurp(s.dir / "char_templates" / file).rfind("# character template " + std::to_string(top + 1) + "\n", 0) ==
          0);
    CHECK(ed.history.undo());
    CHECK(map.npc_at[(size_t)560 + (size_t)560 * MAP_SIZE] == -1);
    REQUIRE(ed.history.save(s.dir.string(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "char_templates" / file));
    CHECK(map.npcs.size() == before + 1); /* the placeholder stays so indices stay */

    /* taking an NPC off the map takes its respawn away: the server must not respawn it at 0,0 */
    const int geoffrey = map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE];

    REQUIRE(geoffrey >= 0);
    REQUIRE(ed.move_npc(geoffrey, 0, 0, err));
    CHECK_FALSE(map.npcs[(size_t)geoffrey].on_map());
    CHECK((map.npcs[(size_t)geoffrey].flags() & 16) == 0);
    CHECK(ed.history.undo());
    CHECK((map.npcs[(size_t)geoffrey].flags() & 16) != 0);
}
