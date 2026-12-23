/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/*
 * A placed NPC's file (Common/placed_npc.h): a kind, a place and the values of its own.
 */
#include <iterator>
#include <set>
#include <string>

#include "Common/content_read.h"
#include "Common/content_text.h"
#include "Common/flags.h"
#include "Common/placed_npc.h"
#include "Common/record_fields.h"
#include "Common/world_limits.h"
#include "testutil.h"

namespace {

TomlTable table(const std::string &text)
{
    TomlTable t;
    std::string err;

    INFO(text);
    REQUIRE(toml_parse(text, t, err));
    return t;
}

const char *const KIND = "used = 1\nname = \"Guard\"\nreference = \"the guard\"\ndescription = \"A guard.\"\n"
                         "sprite = 2000\nflags = 32\ngold = 10\ngroup = 3\nnpc_random_walk = 5\n"
                         "npc_say_greeting = \"Halt!\"\n";

struct Placed {
    TomlTable record;
    uint32_t own = 0;
};

Placed placed(const std::string &file, const std::string &kind = KIND)
{
    Placed p;
    std::string err;

    INFO(file);
    REQUIRE_MESSAGE(resolve_placed_npc(table(file), table(kind), p.record, p.own, err), err);
    CHECK(check_record(p.record, character_record, std::size(character_record), err));
    return p;
}

const std::string AT = "temp = 81\nx = 5\ny = 6\n";

int64_t number_of(const TomlTable &t, const char *key)
{
    return placed_value(t, key).integer;
}

} // namespace

TEST_CASE("a placed NPC: what its file does not say is the kind's; it respawns and rests where it stands")
{
    const Placed p = placed(AT);

    CHECK(p.own == 0u);
    CHECK(placed_value(p.record, "name").string == "Guard");
    CHECK(number_of(p.record, "sprite") == 2000);
    CHECK(number_of(p.record, "gold") == 10);
    CHECK(number_of(p.record, "temp") == 81);
    CHECK((uint64_t)number_of(p.record, "flags") == (32 | CF_RESPAWN));
    CHECK(number_of(p.record, "npc_rest_pos") == 5 + 6 * MAPX);
    CHECK(placed_toml("", placed_npc_table(p.record, p.own)) == placed_toml("", table(AT)));
}

TEST_CASE("a placed NPC: its place is never the kind's")
{
    const std::string standing = std::string(KIND) + "x = 9\ny = 9\nnpc_rest_pos = 77\nnpc_rest_dir = 3\n"
                                                     "npc_patrol_rest = 4\nnpc_doors_to_close = [1, 2, 3, 4]\n"
                                                     "npc_lights_to_keep = [1, 2, 3, 4]\n"
                                                     "npc_patrol_stops = [1, 2, 3, 4, 5, 6, 7, 8, 9]\n";
    const Placed p = placed(AT, standing);

    for (const char *key :
         {"npc_rest_dir", "npc_patrol_rest", "npc_doors_to_close", "npc_lights_to_keep", "npc_patrol_stops"}) {
        INFO(key);
        CHECK(npc_place_field(key));
        CHECK(toml_find(p.record, key) == nullptr);
    }
    CHECK(number_of(p.record, "x") == 5);
    CHECK(number_of(p.record, "npc_rest_pos") == 5 + 6 * MAPX);
    CHECK_FALSE(npc_place_field("gold"));
}

TEST_CASE("a placed NPC: the place comes back from the record as the file said it")
{
    for (const char *line : {"npc_rest_pos = 0\n", "npc_rest_pos = 77\n", "npc_rest_dir = 3\n",
                             "npc_doors_to_close = [7, 0, 0, 0]\n", "npc_rest_pos = 77\nnpc_patrol_rest = 2\n"}) {
        const std::string file = AT + line;
        const Placed p = placed(file);

        CHECK(p.own == 0u);
        CHECK(placed_toml("", placed_npc_table(p.record, p.own)) == placed_toml("", table(file)));
    }
}

TEST_CASE("a placed NPC: each value of its own takes the place of the kind's, a zero too, and the file comes back")
{
    std::set<uint32_t> bits;

    for (const OwnField &f : NPC_OWN_FIELDS) {
        const RecordField *shape = nullptr;

        INFO(f.column);
        for (const RecordField &r : character_record) {
            if (std::string(r.column) == f.column) {
                shape = &r;
            }
        }
        REQUIRE(shape != nullptr);
        CHECK(bits.insert(f.bit).second);
        CHECK(npc_own_bit(f.column) == f.bit);

        std::string some = "1", none = "0";
        if (shape->kind == Kind::str) {
            some = "\"x\"";
            none = "\"\"";
        } else if (shape->kind == Kind::arr) {
            some = none = "[";
            for (size_t i = 0; i < shape->count; i++) {
                some += i ? ", 0" : "1";
                none += i ? ", 0" : "0";
            }
            some += "]";
            none += "]";
        }
        const std::string kind = "used = 1\n" + std::string(f.column) + " = " + some + "\n";

        for (const std::string &value : {some, none}) {
            const std::string file = AT + f.column + " = " + value + "\n";
            const Placed p = placed(file, value == some ? "used = 1\n" : kind);

            CHECK(p.own == f.bit);
            CHECK(toml_zero(placed_value(p.record, f.column)) == (value == none));
            CHECK(placed_toml("", placed_npc_table(p.record, p.own)) == placed_toml("", table(file)));
        }
    }
    CHECK(npc_own_bit("sprite") == 0u);
}

TEST_CASE("a placed NPC: what is always the kind's, or does not fit, is refused with the reason")
{
    const struct {
        const char *line, *says;
    } rows[] = {{"sprite = 5\n", "sprite: a placed NPC has this from its kind"},
                {"flags = 5\n", "flags: a placed NPC has this from its kind"},
                {"dir = 1\n", "dir: a placed NPC has this from its kind"},
                {"nonsense = 1\n", "nonsense: a placed NPC has this from its kind"},
                {"gold = \"much\"\n", "gold: expected a number"},
                {"worn = [1, 2]\n", "worn: expected 20 numbers"}};

    for (const auto &r : rows) {
        TomlTable record;
        uint32_t own = 0;
        std::string err;

        INFO(r.line);
        CHECK_FALSE(resolve_placed_npc(table(AT + r.line), table(KIND), record, own, err));
        CHECK_MESSAGE(err.rfind(r.says, 0) == 0, err);
    }
}

TEST_CASE("a placed NPC: what is different between two is its own or the kind's")
{
    const TomlTable kind = table(KIND);
    const Placed one = placed(AT + "gold = 3\nnpc_rest_dir = 2\n");

    CHECK(npc_own_differences(kind, one.record) == npc_own_bit("gold"));
    CHECK(npc_kinds_difference(kind, one.record).empty()); /* place and respawning are no difference of the kind */
    CHECK(npc_kinds_difference(kind, table(std::string(KIND) + "alpha = 5\n")) == "alpha");
    CHECK(npc_kinds_difference(kind, table("used = 1\nsprite = 2000\nflags = 33\n")) == "flags");
}
