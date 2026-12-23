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
 * A placed item's file (Common/placed_item.h): a kind, a place and the values of its own.
 */
#include <iterator>
#include <string>

#include "Common/content_read.h"
#include "Common/content_text.h"
#include "Common/flags.h"
#include "Common/itemdrivers.h"
#include "Common/placed_item.h"
#include "Common/record_fields.h"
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

const char *const SIGN = "used = 1\nname = \"Sign\"\nreference = \"sign\"\ndescription = \"A sign.\"\nflags = 17\n"
                         "value = 3\nsprite = [1196, 0]\ndata = [0, 10, 20, 0, 0, 0, 0, 0, 0, 0]\n";

struct Placed {
    TomlTable record;
    uint32_t own = 0;
};

Placed placed(const std::string &file, const std::string &kind = SIGN)
{
    Placed p;
    std::string err;

    REQUIRE(resolve_placed(table(file), table(kind), p.record, p.own, err));
    CHECK(check_record(p.record, item_record, std::size(item_record), err));
    return p;
}

const std::string AT = "temp = 81\nx = 5\ny = 6\n";

} // namespace

TEST_CASE("a placed item: what its file does not say is the kind's")
{
    const Placed p = placed(AT);

    CHECK(p.own == 0u);
    CHECK(record_toml("", p.record) ==
          record_toml("", table("used = 1\nname = \"Sign\"\nreference = \"sign\"\ndescription = \"A sign.\"\n"
                                "flags = 17\nvalue = 3\ntemp = 81\nx = 5\ny = 6\nsprite = [1196, 0]\n"
                                "data = [0, 10, 20, 0, 0, 0, 0, 0, 0, 0]\n")));
}

TEST_CASE("a placed item: each value of its own takes the place of the kind's, and the file comes back as it was")
{
    const struct {
        const char *line, *column;
        uint32_t bit;
    } rows[] = {{"name = \"Sign (Bank)\"\n", "name", OWN_NAME},
                {"reference = \"board\"\n", "reference", OWN_REFERENCE},
                {"description = \"\"\n", "description", OWN_DESCRIPTION}, /* nothing is a value too */
                {"sprite = [1186, 0]\n", "sprite", OWN_SPRITE},
                {"active = 0\n", "active", OWN_ACTIVE}};

    for (const auto &r : rows) {
        INFO(r.line);
        const std::string text = AT + r.line;
        const Placed p = placed(text);

        CHECK(p.own == r.bit);
        const TomlTable file = placed_table(p.record, p.own);
        CHECK(placed_toml("", file) == placed_toml("", table(text)));
    }
    CHECK(toml_find(placed(AT + "description = \"\"\n").record, "description") == nullptr);
    CHECK(toml_find(placed(AT + "sprite = [1186, 0]\n").record, "sprite")->array[0].integer == 1186);
}

TEST_CASE("a placed item: a data slot is its own by itself, the others stay the kind's")
{
    const std::string text = AT + "own_data = [\n  [0, 7],\n  [2, 0],\n]\n";
    const Placed p = placed(text);
    const TomlValue *data = toml_find(p.record, "data");

    CHECK(p.own == (own_slot(0) | own_slot(2)));
    REQUIRE(data->array.size() == DATA_SLOTS);
    CHECK(data->array[0].integer == 7);
    CHECK(data->array[1].integer == 10); /* the kind's */
    CHECK(data->array[2].integer == 0);  /* its own nothing */
    CHECK(placed_toml("# item 1", placed_table(p.record, p.own)) ==
          "# item 1\ntemp                = 81\nx                   = 5\ny                   = 6\n"
          "own_data            = [\n  [0, 7],\n  [2, 0],\n]\n");
    /* a kind without data */
    CHECK(toml_find(placed(text, "used = 1\n").record, "data")->array[0].integer == 7);
}

TEST_CASE("a placed item: what cannot be its own is refused, and says why")
{
    const struct {
        const char *line, *why;
    } rows[] = {{"value = 5\n", "value: a placed item has this from its kind"},
                {"used = 1\n", "used: a placed item"},
                {"data = [1, 0, 0, 0, 0, 0, 0, 0, 0, 0]\n", "data: a placed item"},
                {"nmae = \"x\"\n", "nmae"},
                {"sprite = 5\n", "sprite: expected 2 numbers"},
                {"active = \"x\"\n", "active: expected a number"},
                {"own_data = 5\n", "expected rows"},
                {"own_data = [1, 2]\n", "expected rows"},
                {"own_data = [[1, 2, 3]]\n", "expected rows"},
                {"own_data = [[1, \"x\"]]\n", "expected rows"},
                {"own_data = [[10, 2]]\n", "no slot 10"},
                {"own_data = [[-1, 2]]\n", "no slot -1"},
                {"own_data = [[1, 2], [1, 3]]\n", "slot 1 is there twice"},
                {"own_data = [[1, -2]]\n", "does not fit"}};

    for (const auto &r : rows) {
        TomlTable record;
        uint32_t own;
        std::string err;

        INFO(r.line);
        CHECK_FALSE(resolve_placed(table(AT + r.line), table(SIGN), record, own, err));
        INFO("it says ", err);
        CHECK(err.find(r.why) != std::string::npos);
    }
}

TEST_CASE("a placed item: a door that stands open lets through what the closed kind stops")
{
    const std::string door = "used = 1\nflags = " + std::to_string((long long)(IF_MOVEBLOCK | IF_SIGHTBLOCK | IF_USE)) +
                             "\ndriver = " + std::to_string((int)IDR_DOOR) + "\n";
    const auto flags = [&door](const std::string &own, const std::string &more = "") {
        return (unsigned long long)toml_find(placed(AT + own, door + more).record, "flags")->integer;
    };

    CHECK(flags("") == (IF_MOVEBLOCK | IF_SIGHTBLOCK | IF_USE));
    CHECK(flags("active = 1\n") == IF_USE);
    CHECK(flags("", "active = 1\n") == IF_USE);
    CHECK(flags("active = 0\n", "active = 1\n") == (IF_MOVEBLOCK | IF_SIGHTBLOCK | IF_USE));
    CHECK(placed_flags(IF_MOVEBLOCK, IDR_DOOR + 1, true) == IF_MOVEBLOCK); /* only doors open */
}

TEST_CASE("a placed item: the differences of two records that may be an item's own")
{
    const TomlTable a = table(SIGN);

    CHECK(own_differences(a, a) == 0u);
    CHECK(own_differences(a, table(std::string(SIGN) + "active = 0\nalpha = 5\n")) == 0u); /* alpha cannot be */
    CHECK(own_differences(a, placed(AT + "name = \"x\"\nown_data = [[3, 4]]\n").record) == (OWN_NAME | own_slot(3)));
    CHECK(own_differences(a, table("used = 1\n")) ==
          (OWN_NAME | OWN_REFERENCE | OWN_DESCRIPTION | OWN_SPRITE | own_slot(1) | own_slot(2)));
    CHECK(kinds_difference(a, placed(AT + "name = \"x\"\nown_data = [[3, 4]]\n").record).empty());
    CHECK(kinds_difference(a, table(std::string(SIGN) + "alpha = 5\n")) == "alpha");
    CHECK(kinds_difference(a, table("used = 1\nflags = 17\nvalue = 3\n")).empty());
    CHECK(placed_kind(table(AT)) == 81);
    CHECK(placed_kind(a) == 0);
}
