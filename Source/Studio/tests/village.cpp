/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "village.h"
#include "Common/flags.h"

namespace {

std::string number(const char *key, int64_t v)
{
    return std::string(key) + " = " + std::to_string(v) + "\n";
}

std::string lower_name(std::string s)
{
    for (char &c : s) {
        c = (char)tolower((unsigned char)c);
    }
    return s;
}

std::string named(const char *name, const char *description, int sprite, int64_t flags, int driver = 0,
                  const std::string &data = "")
{
    return std::string("name = \"") + name + "\"\nreference = \"" + lower_name(name) + "\"\ndescription = \"" +
           description + "\"\n" + (flags ? number("flags", flags) : "") + "sprite = [" + std::to_string(sprite) +
           ", 0]\n" + (driver ? number("driver", driver) : "") + (data.empty() ? "" : "data = [" + data + "]\n");
}

void templates(MapData &map)
{
    constexpr int64_t USE = IF_USE | IF_LOOK, SOLID = IF_MOVEBLOCK | IF_SIGHTBLOCK, GATE = USE | IF_USESPECIAL;

    village_template(map, 5, named("Golden Candle", "It looks very beautiful.", 1162, USE | IF_MOVEBLOCK));
    village_template(map, 16, named("Chair", "A wooden chair.", 1190, IF_LOOK | IF_MOVEBLOCK));
    village_template(map, 24, named("Magic Portal", "To the labyrinth.", 906, GATE, IDR_TELEPORT, "74, 240, 2"));
    village_template(map, 57, named("Apple", "A red apple.", 120, IF_TAKE | IF_USE | IF_LOOK | IF_USEDESTROY));
    village_template(map, 90, named("Iron Key", "A key.", 121, IF_TAKE | IF_LOOK));
    village_template(map, 91, named("Door", "A door.", 1140, USE | SOLID, IDR_DOOR, "90, 1"));
    village_template(map, 163, named("Sign", "Mind the step.", 1186, IF_LOOK | IF_MOVEBLOCK));
    village_template(map, 174, named("Green Crystal", "It glows.", 800, USE | IF_MOVEBLOCK, IDR_CRYSTAL, "10, 50"));
    village_template(map, 179, named("Magic Portal", "It hums.", 906, GATE, IDR_TELEPORT, "160, 96"));
    village_template(map, 246, named("Ladder", "A wooden ladder.", 366, GATE, IDR_LADDER, "4294966936, 440"));
    village_template(map, 248, named("Hole", "A hole.", 364, GATE, IDR_LADDER, "567, 349"));
    village_template(map, 296, named("Black Candle", "It burns black.", 460, IF_LOOK) + "light = [30, 0]\n");
    village_template(map, 330, named("Blue Portal", "It hums.", 907, GATE, IDR_TELEPORT3, "600, 600"));
    village_template(map, 443,
                     named("Skull", "It grins.", 402, USE | IF_MOVEBLOCK, IDR_SKULL, "0, 6, 1, 670, 671, 1024"));
    village_template(map, 484, named("Skeleton in Chains", "Long dead.", 1200, IF_LOOK));
    village_template(map, 500, named("Pentagram", "A star.", 1300, USE, IDR_PENTAGRAM, "1, 0, 0, 0, 0, 0, 0, 0, 0, 5"));
    village_template(map, 510, named("Odd Point", "It hums.", 1090, USE, IDR_EXPLORERPOINT, "1, 0, 0, 0, 5000"));
    village_template(map, 520, named("Shrine", "A shrine of Kwai.", 914, USE | IF_MOVEBLOCK, IDR_SEYANSHRINE, "1"));
    village_template(map, 530, named("Strange Rock", "It is green.", 803, USE | IF_MOVEBLOCK, IDR_GREENBALL));
    village_template(map, 540, named("Chest", "A chest.", 210, USE | IF_MOVEBLOCK, IDR_TREASURECHEST, "0, 57, 90"));
    village_template(map, 559, named("Heavy Door", "The door of a shrine.", 915, USE | SOLID, IDR_SEYANDOOR));
    village_template(map, 741, named("Fire in Bowl", "It is warm.", 16510, IF_LOOK) + "light = [180, 0]\n");
    village_template(map, 800,
                     named("Short Sword", "Sharp.", 130, IF_TAKE | IF_LOOK | IF_WP_SWORD) + "placement = 256\n");
}

void people(MapData &map)
{
    constexpr const char *STATS = "attrib = [[20, 0, 60, 2, 0], [20, 0, 60, 2, 0], [20, 0, 60, 2, 0], "
                                  "[20, 0, 60, 2, 0], [20, 0, 60, 2, 0]]\nhp = [100, 0, 0, 0, 0]\n";
    const auto list = [](const char *key, std::string first, int count) {
        for (int i = 2; i < count; i++) {
            first += ", 0";
        }
        return std::string(key) + " = [" + first + "]\n";
    };

    map.npc_at.assign((size_t)MAP_SIZE * MAP_SIZE, -1);
    /* four who stand about, each of a kind of its own */
    village_npc(map, 205,
                "name = \"Geoffrey\"\nsprite = 2000\n" + list("worn", "57, 800", 20) + list("npc_sale", "57, 90", 10) +
                        "npc_know_area = 4\nnpc_knowledge = 50\n" + STATS);
    village_npc(map, 206, std::string("name = \"Guard\"\nsprite = 3024\n") + STATS);
    village_npc(map, 207,
                "name = \"Cat\"\nsprite = 4048\nalpha = 200\nkindred = " + std::to_string(8) + "\nalignment = -500\n" +
                        STATS);
    village_npc(map, 208, std::string("name = \"Oracle\"\nsprite = 5072\n") + STATS);
    village_placed_npc(map, 5, 205, 549, 500);
    village_placed_npc(map, 6, 206, 552, 503);
    village_placed_npc(map, 7, 207, 556, 506);
    village_placed_npc(map, 8, 208, 505, 512);
    village_npc(map, 324, std::string("name = \"Gargoyle\"\nsprite = 12240\ngroup = 17\n") + STATS);
    village_npc(map, 323, std::string("name = \"Weak Golem\"\nsprite = 6096\n") + STATS);
    village_npc(map, 460, std::string("name = \"Golem\"\nsprite = 6096\n") + STATS);
    village_npc(map, 461, std::string("name = \"Strong Golem\"\nsprite = 6096\n") + STATS);
    village_npc(map, 462, std::string("name = \"Giant Golem\"\nsprite = 6096\n") + STATS);
    village_npc(map, 1024, std::string("name = \"Skeleton\"\nsprite = 7120\n") + STATS);
}

} // namespace

void village(MapData &map)
{
    map = MapData();
    for (Tile &t : map.tiles) {
        t.sprite = 1008;
    }
    for (int y = 504; y <= 520; y++) {
        for (int x = 491; x <= 520; x++) {
            Tile &t = map.tiles[(size_t)(x + y * MAP_SIZE)];
            const bool wall = x == 491 || x == 520 || y == 504 || y == 520;

            t.sprite = (uint16_t)(100 + x - 491);
            t.fsprite = wall ? 1156 : 0;
            t.flags = (uint32_t)(MF_INDOORS | (wall ? MF_MOVEBLOCK | MF_SIGHTBLOCK : 0));
            t.zone = 1;
        }
    }
    map.areas = {
            {491, 504, 520, 520, "Temple", 0}, {400, 400, 700, 700, "Village", 0}, {1, 1, 1000, 1000, "The Land", 0}};
    for (const auto &[id, name] : {std::pair(1, "Village"), std::pair(2, "Hills")}) {
        map.zones[id].id = id;
        map.zones[id].name = name;
    }
    templates(map);
    village_template(map, 890, named("Geoffrey's Ring", "He lost it.", 122, IF_TAKE | IF_LOOK, IDR_QUESTITEM));
    map.quests[3] = {
            .number = 3,
            .title = "The Lost Ring",
            .giver = 5,
            .ender = 5,
            .offer = "A skeleton has my ring.",
            .done = "My ring!",
            .objectives = {{.goal = QuestGoal::collect, .text = "Geoffrey's ring", .item = 890, .kinds = {1024}}},
            .rewards = {{QuestGift::exp, 0, 100}}};
    map.knowledge.topics = {{0, "Everyone", {{.words = {"!hello", "?"}, .text = "Hello, %s!"}}},
                            {4,
                             "Village",
                             {{.words = {"!where", "!bank", "?"}, .text = "There is no bank here.", .level = 10},
                              {.words = {"!where", "?old", "!temple", "?"}, .text = "In the south.", .level = 60}}}};
    map.knowledge.ignored = {"the", "is"};
    map.knowledge.same = {{"where", {"wheres"}}};
    map.recipes.potion.rows = {{57, 90, 296, ""}, {57, 0, 0, "It is just an apple."}};
    map.recipes.ring.rows = {{800, 90, 16, ""}};
    map.recipes.soulstone_equipment = {16, 800};
    people(map);
    village_item(map, 3, 741, 808, 791);
    village_item(map, 4, 16, 810, 791);
    for (int n = 0; n < 12; n++) { /* two rows of candles */
        village_item(map, 20 + n, 5, 494 + n % 6 * 4, n < 6 ? 507 : 517);
    }
    for (int n = 0; n < 3; n++) {
        village_item(map, 40 + n, 500, 650 + n * 3, 650,
                     "data = [" + std::to_string(n + 1) + ", 0, 0, 0, 0, 0, 0, 0, 0, 5]\n");
    }
    for (int n = 0; n < 2; n++) {
        village_item(map, 50 + n, 510, 650 + n * 3, 635, "data = [" + std::to_string(1 << n) + ", 0, 0, 0, 5000]\n");
        village_item(map, 60 + n, 520, 650 + n * 20, 660, "data = [" + std::to_string(1 << n) + "]\n");
    }
    village_item(map, 70, 443, 640, 665, "data = [0, 6, 1, 0, 0, 1024]\n");
    /* a ladder and the hole it leads to and back (each keeps the step: a negative one as an unsigned number) */
    village_item(map, 80, 246, 300, 600, "data = [40, 0]\n");
    village_item(map, 81, 248, 340, 600, "data = [4294967256, 0]\n");
    /* a portal whose way back is a walk away from where it leads */
    village_item(map, 82, 330, 600, 620, "data = [680, 620]\n");
    village_item(map, 83, 330, 700, 620, "data = [602, 621]\n");
    village_item(map, 84, 330, 681, 621, "data = [900, 900]\n");
}
