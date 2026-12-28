/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Items that do something: pentagrams, portals, spawners, loot, poles, shrines. */
#include "open_sprites.h"
#include "village.h"

TEST_CASE("a new pentagram gets the next number and the level, and temp 0")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    int tmpl = -1;

    for (int i = 0; i < (int)map.item_templates.size(); i++) {
        if (table_int(map.item_templates[(size_t)i].table, "driver") == 33) {
            tmpl = i;
        }
    }
    REQUIRE(tmpl >= 0);
    int64_t most = 0;
    for (const PlacedItem &p : map.items) {
        const TomlValue *d = table_find(p.table, "data");
        if (table_int(p.table, "driver") == 33 && d && !d->array.empty()) {
            most = std::max(most, d->array[0].integer);
        }
    }
    ed.pentagram_level = 30;
    int x = 950, y = 950, item = -1;
    while (map.item_at(x, y) >= 0) {
        x++;
    }
    item = ed.add_item(tmpl, x, y, err);
    REQUIRE(item >= 0);
    const TomlValue *d = table_find(map.items[(size_t)item].table, "data");
    REQUIRE(d);
    CHECK(d->array[0].integer == most + 1);
    CHECK(d->array[9].integer == 30);
    CHECK(table_int(map.items[(size_t)item].table, "temp") == map.item_templates[(size_t)tmpl].number);
    CHECK(map.items[(size_t)item].own == (own_slot(0) | own_slot(9))); /* its number and its level */
}

TEST_CASE("item families: a driver belongs to one family, named as the server names it")
{
    const struct {
        int driver;
        ItemFamily family;
        const char *name;
    } rows[] = {{33, ItemFamily::Pentagram, "IDR_PENTAGRAM"},    {6, ItemFamily::Portal, "IDR_TELEPORT"},
                {15, ItemFamily::Portal, "IDR_LABYRINTH"},       {16, ItemFamily::Portal, "IDR_LADDER"},
                {36, ItemFamily::Portal, "IDR_LAB13GATE1"},      {38, ItemFamily::Portal, "IDR_LAB13GATE2"},
                {45, ItemFamily::Portal, "IDR_SEYANPORTAL"},     {46, ItemFamily::Portal, "IDR_TELEPORT3"},
                {47, ItemFamily::Portal, "IDR_ARENAGATE"},       {62, ItemFamily::Portal, "IDR_FLOORPORTAL"},
                {64, ItemFamily::Portal, "IDR_LAB8MONEYSHRINE"}, {9, ItemFamily::Spawner, "IDR_CRYSTAL"},
                {21, ItemFamily::Spawner, "IDR_SPAWN"},          {27, ItemFamily::Spawner, "IDR_SKULL"},
                {29, ItemFamily::Spawner, "IDR_GRAVE"},          {43, ItemFamily::Spawner, "IDR_SPIDERWEB"},
                {50, ItemFamily::Spawner, "IDR_PRISONER"},       {56, ItemFamily::Spawner, "IDR_GREENBALL"}};

    for (const auto &r : rows) {
        CHECK(family_of_driver(r.driver) == r.family);
        bool named = false;

        for (int i = 0; i < driver_info_count; i++) {
            if (driver_info[i].driver == r.driver) {
                named = std::string(driver_info[i].name) == r.name;
            }
        }
        CHECK_MESSAGE(named, r.name);
    }
    CHECK(family_of_driver(0) == ItemFamily::Plain);
    CHECK(family_of_driver(2) == ItemFamily::Plain);
    CHECK(family_of_driver(49) == ItemFamily::Plain); /* the blood pentagram is a different item */
}

TEST_CASE("pentagrams: the level picks the enemies as the server does, the number the bonus")
{
    CHECK(penta_enemies(10) == std::vector<int>{CT_PENTA1ST + 9, CT_PENTA1ST + 10});
    CHECK(penta_enemies(17) == std::vector<int>{CT_PENTA1ST + 17, CT_PENTAICE1ST + 1});
    CHECK(penta_enemies(21) == std::vector<int>{CT_PENTATOP1ST});
    CHECK(penta_enemies(22) == std::vector<int>{CT_PENTATOP1ST + 1});
    CHECK(penta_enemies(23) == std::vector<int>{CT_PENTATOP1ST + 2});
    CHECK(penta_enemies(0) == std::vector<int>{CT_PENTA1ST, CT_PENTA1ST + 1}); /* a rank below 0 is 0 */
    CHECK(penta_enemies(5) == std::vector<int>{CT_PENTA1ST + 4, CT_PENTA1ST + 5, CT_PENTA1ST + 6});
    CHECK(penta_enemies(40) == std::vector<int>{CT_PENTATOP1ST + 3}); /* the top templates stop at +3 */
    CHECK(penta_bonus(10) == 43);
    CHECK(penta_bonus(1) == 1);
}

TEST_CASE("pentagrams on the real map: every number is used once; their level can be set together in one step")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    Editor ed(map);
    std::set<int> all, numbers;

    for (size_t i = 0; i < map.items.size(); i++) {
        if (!map.items[i].deleted && family_of(map.items[i].table) == ItemFamily::Pentagram) {
            all.insert((int)i);
            numbers.insert((int)item_slot(map.items[i].table, IDD_PENTA_NUMBER));
        }
    }
    CHECK(all.size() > 200);
    CHECK(numbers.size() == all.size());
    for (const MapIssue &i : check_map(map, nullptr, 100000)) {
        CHECK(i.text.find("Pentagram number") == std::string::npos);
    }
    std::set<int> three(all.begin(), std::next(all.begin(), 3));

    CHECK(ed.set_item_slots(three, IDD_PENTA_LEVEL, 7) <= 3);
    for (int i : three) {
        CHECK(item_slot(map.items[(size_t)i].table, IDD_PENTA_LEVEL) == 7);
    }
    CHECK(ed.set_item_slots(three, IDD_PENTA_LEVEL, 7) == 0); /* already there: no step */
    CHECK(ed.history.undo());                                 /* one step brings them all back */
    int back = 0;

    for (int i : three) {
        back += item_slot(map.items[(size_t)i].table, IDD_PENTA_LEVEL) != 7;
    }
    CHECK(back >= 1);
    /* two with one number are a mistake worth telling */
    const int a = *all.begin(), b = *std::next(all.begin());

    ed.set_item_slots({b}, IDD_PENTA_NUMBER, item_slot(map.items[(size_t)a].table, IDD_PENTA_NUMBER));
    bool told = false;

    for (const MapIssue &i : check_map(map, nullptr, 100000)) {
        told |= i.text.find("Pentagram number") != std::string::npos;
    }
    CHECK(told);
}

TEST_CASE("portals: a destination is read and written in the form the driver keeps it")
{
    TomlTable tele, ladder, shrine, lab, gate;

    table_set(tele, "driver", int_value(6));
    set_item_slot(tele, 0, 94);
    set_item_slot(tele, 1, 207);
    Destination d = destination_of(tele, 10, 10);

    CHECK(d.kind == DestKind::Absolute);
    CHECK(d.x == 94);
    CHECK(d.y == 207);
    CHECK(set_destination(tele, 10, 10, 300, 400));
    CHECK(item_slot(tele, 0) == 300);
    CHECK(item_slot(tele, 1) == 400);
    /* a ladder keeps a signed offset as an unsigned 32 bit number: -10 is 4294967286 */
    table_set(ladder, "driver", int_value(16));
    set_item_slot(ladder, 0, 4294967286LL);
    set_item_slot(ladder, 1, 6);
    d = destination_of(ladder, 834, 391);
    CHECK(d.kind == DestKind::Relative);
    CHECK(d.x == 824);
    CHECK(d.y == 397);
    CHECK(set_destination(ladder, 834, 391, 800, 380));
    CHECK(item_slot(ladder, 0) == (int64_t)(uint32_t)-34);
    CHECK(item_slot(ladder, 1) == (int64_t)(uint32_t)-11);
    d = destination_of(ladder, 834, 391);
    CHECK(d.x == 800);
    CHECK(d.y == 380);
    /* the lab 8 shrine keeps it in the slots after its price */
    table_set(shrine, "driver", int_value(64));
    set_item_slot(shrine, 0, 5000);
    CHECK(set_destination(shrine, 1, 1, 33, 44));
    CHECK(item_slot(shrine, 0) == 5000);
    CHECK(item_slot(shrine, 1) == 33);
    CHECK(item_slot(shrine, 2) == 44);
    /* a portal that solves a lab, and the gates, are decided by the server's code */
    table_set(lab, "driver", int_value(6));
    set_item_slot(lab, 2, 3);
    CHECK(destination_of(lab, 1, 1).kind == DestKind::LabExam);
    CHECK_FALSE(set_destination(lab, 1, 1, 5, 5));
    table_set(gate, "driver", int_value(36));
    CHECK(destination_of(gate, 1, 1).kind == DestKind::Server);
    CHECK_FALSE(set_destination(gate, 1, 1, 5, 5));
}

TEST_CASE("portals on the real map: holes find their ladders, floor tiles their ladders, every kind is told")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    const std::vector<Link> links = portal_links(map);
    int ladders = 0, paired_ladders = 0, floor_tiles = 0, paired_floor = 0, traps = 0;

    for (const Link &l : links) {
        const PlacedItem &p = map.items[(size_t)l.item];
        const int64_t d = table_int(p.table, "driver");

        if (d == 16) {
            ladders++;
            paired_ladders += !l.returns.empty();
            CHECK(l.group != LinkGroup::Server);
        }
        if (p.name.rfind("Portal: floor tile", 0) == 0) {
            floor_tiles++;
            paired_floor += !l.partners.empty();
            CHECK(l.group == LinkGroup::Disguised);
        }
        if (d == 62) {
            traps++;
            CHECK(l.group == LinkGroup::FloorTrap);
        }
        if (d == 15 || d == 36 || d == 38 || d == 47) {
            CHECK(l.group == LinkGroup::Server);
            CHECK(l.returns.empty());
        }
        if (l.dest.kind == DestKind::LabExam) {
            CHECK(l.group == LinkGroup::Server);
        }
    }
    CHECK(paired_ladders * 2 > ladders); /* (some lead to nothing near on purpose) */
    CHECK(floor_tiles > 0);
    CHECK(paired_floor == floor_tiles);
    CHECK(traps > 0);
    /* all groups but the paid one have members, and the two-way ones lead back to each other */
    int seen[LINK_GROUPS] = {};

    for (const Link &l : links) {
        seen[(int)l.group]++;
        for (int r : l.returns) {
            const Link *back = nullptr;

            for (const Link &o : links) {
                back = o.item == r ? &o : back;
            }
            REQUIRE(back);
            CHECK(std::abs(map.items[(size_t)back->item].x - l.dest.x) <= PAIR_RADIUS);
        }
    }
    for (int g = 0; g < LINK_GROUPS; g++) {
        CHECK(seen[g] > 0);
    }
}

TEST_CASE("portals on the real map: a way back round through further rooms counts")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    const std::vector<Link> links = portal_links(map);
    bool seen = false;

    for (const Link &l : links) {
        const PlacedItem &p = map.items[(size_t)l.item];

        const bool one_kind = l.returns.empty() || l.round.empty();

        CHECK(one_kind);
        CHECK_MESSAGE(l.problem != LinkProblem::NoReturn,
                      p.x << "," << p.y); /* each was followed home, or to an exam */
        seen = seen || !l.round.empty();
    }
    CHECK(seen);
}

TEST_CASE(
        "portals: a ladder and its hole lead to each other; a way back a walk from the landing counts, a wall ends it")
{
    MapData map;

    village(map);
    auto link = [&](int number) {
        for (const Link &l : portal_links(map)) {
            if (map.items[(size_t)l.item].number == number) {
                return l;
            }
        }
        FAIL("no link");
        return Link();
    };
    const int hole = item_index(map, 81), back = item_index(map, 83);

    CHECK(link(80).returns == std::vector<int>{hole});
    CHECK(link(80).problem == LinkProblem::None);
    CHECK(link(82).returns.empty()); /* nothing beside the landing leads back */
    CHECK(link(82).round == std::vector<int>{back});
    CHECK(link(82).problem == LinkProblem::None);
    for (int y = 540; y < 700; y++) { /* a wall between the landing and the way back */
        map.tiles[(size_t)(690 + y * MAP_SIZE)].flags = 3;
        map.tiles[(size_t)(670 + y * MAP_SIZE)].flags = 3;
    }
    for (int x = 670; x <= 690; x++) {
        map.tiles[(size_t)(x + 600 * MAP_SIZE)].flags = 3;
        map.tiles[(size_t)(x + 640 * MAP_SIZE)].flags = 3;
    }
    CHECK(link(82).round.empty());
    CHECK(link(82).problem == LinkProblem::NoReturn);
}

TEST_CASE("portals: a landing tile is free, next to the place asked for, and never the place itself")
{
    MapData map;
    std::string err;

    village(map);
    int lx = 0, ly = 0;

    REQUIRE(landing_next_to(map, 700, 700, lx, ly));
    CHECK(std::abs(lx - 700) <= 2);
    CHECK(std::abs(ly - 700) <= 2);
    const bool itself = lx == 700 && ly == 700;
    CHECK_FALSE(itself);
    CHECK_FALSE(tile_blocks(map, lx, ly));
    /* walls all around: nothing to land on */
    Editor ed(map);
    Tile wall = map.at(701, 700);

    wall.flags |= 1;
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            if (dx || dy) {
                map.tiles[(size_t)(700 + dx) + (size_t)(700 + dy) * MAP_SIZE].flags |= 1;
            }
        }
    }
    CHECK_FALSE(landing_next_to(map, 700, 700, lx, ly));
    CHECK(tile_blocks(map, -1, 5));
}

TEST_CASE("portals: moving a ladder keeps where it leads; moving a portal keeps its absolute destination")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    int ladder = -1, portal = -1;

    for (const Link &l : portal_links(map)) {
        const int64_t d = table_int(map.items[(size_t)l.item].table, "driver");

        if (d == 16 && ladder < 0 && l.problem == LinkProblem::None) {
            ladder = l.item;
        }
        if (d == 46 && portal < 0) {
            portal = l.item;
        }
    }
    REQUIRE(ladder >= 0);
    REQUIRE(portal >= 0);
    for (int item : {ladder, portal}) {
        const PlacedItem &p = map.items[(size_t)item];
        const Destination before = destination_of(p.table, p.x, p.y);
        int nx = 0, ny = 0;

        for (int d = 3; d < 40 && !nx; d++) { /* a free tile some way off */
            if (map.item_at(p.x + d, p.y) < 0 && !tile_blocks(map, p.x + d, p.y)) {
                nx = p.x + d;
                ny = p.y;
            }
        }
        REQUIRE(nx > 0);
        REQUIRE(ed.move_item(item, nx, ny, err));
        const Destination after = destination_of(map.items[(size_t)item].table, nx, ny);

        CHECK(after.x == before.x);
        CHECK(after.y == before.y);
        CHECK(ed.history.undo());
        const Destination back = destination_of(map.items[(size_t)item].table, p.x, p.y);

        CHECK(back.x == before.x);
        CHECK(back.y == before.y);
    }
}

TEST_CASE("guided portals: two ends lead to each other in one undo step; one way leads to the clicked tile")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    REQUIRE(free_tile(map, 700, 700));
    REQUIRE(free_tile(map, 712, 703));
    const size_t items_before = map.items.size();
    const int magic = template_index(map, 179), hole = template_index(map, 248), ladder = template_index(map, 246);

    REQUIRE(magic >= 0);
    REQUIRE(hole >= 0);
    REQUIRE(ladder >= 0);
    /* the magic portal pair */
    const int a = add_portal(ed, magic, 700, 700, magic, 712, 703, err);

    REQUIRE(a >= 0);
    const int b = map.item_at(712, 703);

    REQUIRE(b >= 0);
    CHECK(map.item_at(700, 700) == a);
    Destination da = destination_of(map.items[(size_t)a].table, 700, 700);
    Destination db = destination_of(map.items[(size_t)b].table, 712, 703);

    CHECK(std::abs(da.x - 712) <= 2);
    CHECK(std::abs(da.y - 703) <= 2);
    CHECK(std::abs(db.x - 700) <= 2);
    CHECK(std::abs(db.y - 700) <= 2);
    CHECK_FALSE(tile_blocks(map, da.x, da.y));
    CHECK_FALSE(tile_blocks(map, db.x, db.y));
    bool each_leads_back = false;

    for (const Link &l : portal_links(map)) {
        if (l.item == a) {
            each_leads_back = l.returns.size() == 1 && l.returns[0] == b && l.problem == LinkProblem::None;
        }
    }
    CHECK(each_leads_back);
    CHECK(ed.history.undo()); /* both ends go in one step */
    CHECK(map.item_at(700, 700) < 0);
    CHECK(map.item_at(712, 703) < 0);
    CHECK(ed.history.redo());
    CHECK(map.item_at(700, 700) >= 0);
    CHECK(map.item_at(712, 703) >= 0);
    CHECK(ed.history.undo());
    /* a hole and a ladder keep the step from themselves */
    const int h = add_portal(ed, hole, 700, 700, ladder, 712, 703, err);

    REQUIRE(h >= 0);
    const Destination hd = destination_of(map.items[(size_t)h].table, 700, 700);

    CHECK(hd.kind == DestKind::Relative);
    CHECK(std::abs(hd.x - 712) <= 2);
    CHECK(std::abs(hd.y - 703) <= 2);
    CHECK(ed.history.undo());
    /* one way: the second click is where it leads, nothing else is placed */
    const int one = add_portal(ed, magic, 700, 700, -1, 650, 640, err);

    REQUIRE(one >= 0);
    const Destination od = destination_of(map.items[(size_t)one].table, 700, 700);

    CHECK(od.x == 650);
    CHECK(od.y == 640);
    CHECK(map.item_at(650, 640) < 0);
    CHECK(ed.history.undo());
    (void)items_before;
}

TEST_CASE("spawners: a new mine skull has no walls and a new crystal a group of its own")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int skull = template_index(map, 443), crystal = template_index(map, 174);

    REQUIRE(skull >= 0);
    REQUIRE(crystal >= 0);
    const int a = ed.add_item(skull, 700, 700, err);

    REQUIRE(a >= 0);
    CHECK(mine_walls(map.items[(size_t)a].table).empty());
    CHECK(item_slot(map.items[(size_t)a].table, 0) == item_slot(map.item_templates[(size_t)skull].table, 0));
    const int b = ed.add_item(crystal, 702, 700, err), c = ed.add_item(crystal, 704, 700, err);

    REQUIRE(b >= 0);
    REQUIRE(c >= 0);
    const int64_t group = item_slot(map.items[(size_t)b].table, 0);

    CHECK(item_slot(map.items[(size_t)c].table, 0) == group + 1);
    for (const Npc &n : map.npcs) {
        CHECK(table_int(n.table, "group") != group);
    }
}

TEST_CASE("guided portals: a bad request changes nothing and says why")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    REQUIRE(free_tile(map, 700, 700));
    REQUIRE(free_tile(map, 712, 703));
    const int magic = template_index(map, 179), lab_portal = template_index(map, 24), plain = template_index(map, 5);
    const size_t before = map.items.size();
    const bool was_dirty = ed.history.dirty();

    REQUIRE(magic >= 0);
    REQUIRE(lab_portal >= 0);
    REQUIRE(plain >= 0);
    CHECK(add_portal(ed, plain, 700, 700, -1, 650, 640, err) == -1); /* a candle is no portal */
    CHECK_FALSE(err.empty());
    CHECK(add_portal(ed, lab_portal, 700, 700, -1, 650, 640, err) == -1); /* the server decides where it leads */
    CHECK(add_portal(ed, magic, 700, 700, magic, 700, 700, err) == -1);
    CHECK(err == "The two ends must be on different tiles.");
    CHECK(add_portal(ed, magic, 700, 700, -1, 0, 0, err) == -1); /* tile 0,0 is not on the map */
    CHECK(add_portal(ed, magic, 0, 0, -1, 650, 640, err) == -1);
    CHECK(add_portal(ed, -1, 700, 700, -1, 650, 640, err) == -1);
    /* walls all round the second end: nobody could arrive there */
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            if (dx || dy) {
                map.tiles[(size_t)(712 + dx) + (size_t)(703 + dy) * MAP_SIZE].flags |= 1;
            }
        }
    }
    CHECK(add_portal(ed, magic, 700, 700, magic, 712, 703, err) == -1);
    CHECK(err.find("no free tile") != std::string::npos);
    CHECK(map.items.size() == before);
    CHECK(map.item_at(700, 700) < 0);
    CHECK(ed.history.dirty() == was_dirty);
    CHECK_FALSE(ed.history.undo()); /* nothing was recorded */
}

TEST_CASE("spawners: each kind names its slots as the server uses them; positions are x + y * 1024")
{
    int count = 0;
    const SpawnerKind *kinds = spawner_kinds(count);

    CHECK(count == 7);
    for (int i = 0; i < count; i++) {
        CHECK(family_of_driver(kinds[i].driver) == ItemFamily::Spawner);
        CHECK(spawner_kind(kinds[i].driver) == &kinds[i]);
        for (int s = 0; s < kinds[i].slot_count; s++) {
            CHECK(kinds[i].slots[s].slot >= 0);
            CHECK(kinds[i].slots[s].slot < 10);
        }
    }
    CHECK(spawner_kind(2) == nullptr);
    CHECK(decode_position(encode_position(733, 60)).first == 733);
    CHECK(decode_position(encode_position(733, 60)).second == 60);
    CHECK(encode_position(733, 60) == 62173); /* the red skull's first mine wall in the content */
    TomlTable grave, web, ball, skull;

    table_set(grave, "driver", int_value(29));
    table_set(web, "driver", int_value(43));
    table_set(ball, "driver", int_value(56));
    set_item_slot(ball, 0, 2);
    table_set(skull, "driver", int_value(27));
    set_item_slot(skull, 1, 324);
    set_item_slot(skull, 3, 62173);
    set_item_slot(skull, 4, 51942);
    CHECK(spawned_templates(grave) == std::vector<int>{CT_UNDEAD});
    CHECK(spawned_templates(web) == std::vector<int>{CT_SPIDER1ST, CT_SPIDER1ST + 1, CT_SPIDER1ST + 2});
    CHECK(spawned_templates(ball) == std::vector<int>{CT_GREENLING1ST + 2});
    CHECK(spawned_templates(skull) == std::vector<int>{324});
    /* named templates replace the built-in ones, on the kinds where the server has built-in ones */
    set_chosen_templates(web, {7, 9});
    CHECK(chosen_templates(web) == std::vector<int>{7, 9});
    CHECK(spawned_templates(web) == std::vector<int>{7, 9});
    set_chosen_templates(web, {});
    CHECK(spawned_templates(web).front() == CT_SPIDER1ST);
    set_item_slot(skull, IDD_CHOICE1ST, 9); /* a mine skull's slot 4 is a mine wall, not a template */
    CHECK(chosen_templates(skull).empty());
    CHECK(mine_walls(skull).size() == 2);
    CHECK(mine_walls(grave).empty());
}

TEST_CASE("spawners on the real map: what they call up exists, a skull's group is its character's group")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    int count = 0;
    const SpawnerKind *kinds = spawner_kinds(count);
    std::map<int, int> per_driver;
    int skulls_with_walls = 0, skull_walls = 0, huge_skull_places = 0;

    for (const PlacedItem &p : map.items) {
        if (p.deleted || family_of(p.table) != ItemFamily::Spawner) {
            continue;
        }
        const int d = (int)table_int(p.table, "driver");

        per_driver[d]++;
        for (const std::string &why : spawner_problems(map, p.table)) {
            CHECK_MESSAGE(false, p.name << " at " << p.x << "," << p.y << ": " << why);
        }
        if (d == 27) {
            const auto walls = mine_walls(p.table);

            skulls_with_walls += !walls.empty();
            for (const auto &w : walls) {
                skull_walls += mine_wall_stands(map, w.first, w.second);
            }
        }
        int x, y;

        huge_skull_places += d == 21 && spawn_place(map, p.table, x, y);
        for (int nr : spawned_templates(p.table)) {
            CHECK(char_template(map, nr) != nullptr);
        }
    }
    for (int i = 0; i < count; i++) {
        CHECK(per_driver[kinds[i].driver] > 0);
    }
    CHECK(skulls_with_walls > 0);
    CHECK(skull_walls > 0);
    CHECK(huge_skull_places > 0);
}

TEST_CASE("spawners: problems are told in words")
{
    MapData map;
    std::string err;

    village(map);
    TomlTable skull, spawn;

    table_set(skull, "driver", int_value(27));
    set_item_slot(skull, 0, 99);   /* a group nobody is in */
    set_item_slot(skull, 1, 324);  /* the gargoyle: group 17 */
    set_item_slot(skull, 3, 1025); /* a mine wall where none stands */
    const std::vector<std::string> said = spawner_problems(map, skull);

    REQUIRE(said.size() == 1); /* a mine wall that is not standing is the content's snapshot of a mined wall */
    CHECK(said[0].find("group 17, not 99") != std::string::npos);
    CHECK_FALSE(mine_wall_stands(map, 1, 1));
    table_set(spawn, "driver", int_value(21));
    set_item_slot(spawn, 2, 4000); /* no such character template */
    CHECK(spawner_problems(map, spawn).size() == 2);
}

TEST_CASE("loot: prizes and chances")
{
    TomlTable chest;

    set_item_slot(chest, 0, 57);
    set_item_slot(chest, 1, 100);
    set_item_slot(chest, 2, 100);
    set_item_slot(chest, 3, 0);
    table_set(chest, "driver", int_value(IDR_TREASURECHEST));
    CHECK(pool_templates(chest).size() == 3);
    const std::vector<Prize> p = prizes(chest);

    REQUIRE(p.size() == 2);
    CHECK(p[0].item == 100); /* two of three entries: most likely first */
    CHECK(p[0].chance == doctest::Approx(2.0 / 3));
    CHECK(!p[0].random_stats);
    CHECK(p[1].item == 57);
    CHECK(p[1].random_stats); /* a bronze helmet from a chest */

    TomlTable gold;

    table_set(gold, "driver", int_value(IDR_GOLDCHEST));
    set_item_slot(gold, 0, 50);
    CHECK(prizes(gold).size() == 1);
    CHECK(prizes(gold)[0].type == Prize::Type::Gold);
    CHECK(prizes(gold)[0].gold == 50);

    /* a treasure chest's slots 1..9 are items, not mine walls; a flower's are positions */
    CHECK(mine_walls(chest).empty());
    TomlTable flower;

    table_set(flower, "driver", int_value(IDR_CREATEITEM));
    set_item_slot(flower, 0, 449);
    set_item_slot(flower, 1, 74553);
    CHECK(mine_walls(flower).size() == 1);
}

TEST_CASE("loot on the real map: what it hands out exists")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    size_t by_driver[70] = {};
    size_t bad = 0;

    for (const PlacedItem &it : map.items) {
        if (it.deleted || family_of(it.table) != ItemFamily::Loot) {
            continue;
        }
        by_driver[(size_t)table_int(it.table, "driver")]++;
        double sum = 0;

        for (const Prize &p : prizes(it.table)) {
            sum += p.chance;
        }
        CHECK(sum == doctest::Approx(1.0));
        for (const std::string &w : loot_problems(map, it.table)) {
            INFO(it.name << ": " << w);
            CHECK(false);
            break;
        }
        bad += !loot_problems(map, it.table).empty();
    }
    int count = 0;
    const LootKind *kinds = loot_kinds(count);

    for (int k = 0; k < count; k++) {
        CHECK_MESSAGE(by_driver[(size_t)kinds[k].driver] > 0, std::string(kinds[k].name));
    }
    INFO("loot items with a problem: " << bad);
    CHECK(bad == 0);
}

TEST_CASE("poles: a bit of the 128 each, the legacy names, and what a player gets")
{
    TomlTable t;

    CHECK(pole_bit(t) == -1);
    for (int bit : {0, 5, 31, 32, 63, 64, 100, 127}) {
        set_pole_bit(t, bit);
        CHECK(pole_bit(t) == bit);
    }
    set_item_slot(t, 0, 3);
    CHECK(pole_bit(t) == -2);
    CHECK(pole_name(11) == "Explotation Point 2048");
    CHECK(pole_name(32 + 10) == "Explotation Point 0/1024");
    CHECK(pole_name(64 + 5) == "Explotation Point 0/0/32");
    CHECK(pole_least(1000) == 500);
    CHECK(pole_most(1000) > pole_least(1000));
}

TEST_CASE("poles on the real map: every one has a bit of its own and gives experience")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    const std::vector<PoleInfo> all = poles(map);

    CHECK(all.size() > 0);
    for (const PoleInfo &p : all) {
        INFO(map.items[(size_t)p.item].name << " " << pole_problem_text(p.problem));
        CHECK(p.problem == PoleProblem::None);
        CHECK(p.exp > 0);
    }
    const int free_bit = next_free_pole_bit(map);

    CHECK(free_bit >= 0);
    for (const PoleInfo &p : all) {
        CHECK(p.bit != free_bit);
    }
}

TEST_CASE("a new pole gets the next free bit, its legacy name and its experience, as one undo step")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const size_t items = map.items.size(), templates = map.item_templates.size();
    const int bit = next_free_pole_bit(map);
    int fx = 0, fy = 0;

    REQUIRE(free_room(map, Facing::West, fx, fy));
    const int made = add_pole(ed, fx, fy, 12345, err);

    REQUIRE(made >= 0);
    const PlacedItem &it = map.items[(size_t)made];

    CHECK(it.x == fx);
    CHECK(pole_bit(it.table) == bit);
    CHECK(pole_exp(it.table) == 12345);
    CHECK(it.name == pole_name(bit));
    CHECK(family_of(it.table) == ItemFamily::Pole);
    CHECK(map.item_templates.size() == templates); /* the kind is there already */
    CHECK((it.own & (OWN_NAME | own_slot((size_t)bit / 32) | own_slot(POLE_EXP))) ==
          (OWN_NAME | own_slot((size_t)bit / 32) | own_slot(POLE_EXP)));
    for (const PoleInfo &p : poles(map)) {
        CHECK(p.problem == PoleProblem::None);
    }
    CHECK(next_free_pole_bit(map) != bit);
    CHECK(add_pole(ed, fx, fy, 100, err) < 0); /* the tile is taken */
    CHECK(add_pole(ed, fx + 1, fy, 0, err) < 0);
    CHECK(ed.history.undo());
    CHECK(map.item_at(fx, fy) < 0);
    CHECK(next_free_pole_bit(map) == bit);
    CHECK(map.items.size() == items + 1 + 0); /* the item stays as a deleted placeholder after the undo */
}

TEST_CASE("shrines: the room is the measured one, turned to each side")
{
    for (int f = 0; f < FACINGS; f++) {
        const ShrineStamp s = shrine_stamp((Facing)f);
        const bool across = f == (int)Facing::West || f == (int)Facing::East;

        INFO(facing_name((Facing)f));
        CHECK(s.tiles.size() == 42);
        CHECK(s.x1 - s.x0 + 1 == (across ? 7 : 6));
        CHECK(s.y1 - s.y0 + 1 == (across ? 6 : 7));
        int shrine = 0, doors = 0, candles = 0;

        for (const ShrineItem &i : s.items) {
            shrine += i.role == ShrineItem::Role::Shrine;
            doors += i.role == ShrineItem::Role::Door;
            candles += i.role == ShrineItem::Role::Candle;
            if (i.role == ShrineItem::Role::Shrine) {
                const bool on_it = i.dx == 0 && i.dy == 0;

                CHECK(on_it);
            }
            if (i.role == ShrineItem::Role::Door) { /* in the middle of the wall the shrine's back is turned from */
                CHECK(std::abs(i.dx) + std::abs(i.dy) == 4);
                const bool straight = i.dx == 0 || i.dy == 0;

                CHECK(straight);
            }
            if (i.role == ShrineItem::Role::Candle) {
                CHECK(std::abs(i.dx) + std::abs(i.dy) == 2);
            }
        }
        CHECK(shrine == 1);
        CHECK(doors == 1);
        CHECK(candles == 2);
        size_t walls = 0, floors = 0;

        for (const ShrineTile &t : s.tiles) {
            walls += t.wall;
            floors += t.floor;
        }
        CHECK(walls == 21);
        CHECK(floors == 21); /* the 5 by 4 floor and the doorway */
    }
    /* the door is on the side named, the back wall on the other */
    auto door_of = [](Facing f) {
        for (const ShrineItem &i : shrine_stamp(f).items) {
            if (i.role == ShrineItem::Role::Door) {
                return std::make_pair(i.dx, i.dy);
            }
        }
        return std::make_pair(99, 99);
    };
    CHECK(door_of(Facing::West) == std::make_pair(0, -4));
    CHECK(door_of(Facing::East) == std::make_pair(0, 4));
    CHECK(door_of(Facing::North) == std::make_pair(-4, 0));
    CHECK(door_of(Facing::South) == std::make_pair(4, 0));
    CHECK(shrine_stamp(Facing::West).y1 == 1);
    CHECK(shrine_stamp(Facing::East).y0 == -1);
    CHECK(shrine_stamp(Facing::North).x1 == 1);
    CHECK(shrine_stamp(Facing::South).x0 == -1);
}

TEST_CASE("shrines on the real map: each has a bit of its own, and the standard room is one they stand in")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    const std::vector<ShrineInfo> all = shrines(map);

    CHECK(all.size() > 0);
    uint32_t seen = 0;

    for (const ShrineInfo &s : all) {
        INFO(map.items[(size_t)s.item].name << " " << shrine_problem_text(s.problem));
        CHECK(s.problem == ShrineProblem::None);
        CHECK(s.bit >= 0);
        CHECK((seen & 1u << s.bit) == 0);
        seen |= 1u << s.bit;
    }
    CHECK((seen & 1u << next_free_shrine_bit(map)) == 0);
    /* the stamp of the facing the shrine has matches the tiles round every real shrine whose room is complete */
    NumberedSprites sprites;

    REQUIRE(sprites.load(GFX, err));
    const ShrineLook look = shrine_look(map, sprites);
    size_t matching = 0;

    for (const ShrineInfo &s : all) {
        const PlacedItem &it = map.items[(size_t)s.item];

        for (int f = 0; f < FACINGS; f++) {
            bool same = true;

            for (const ShrineTile &t : shrine_stamp((Facing)f).tiles) {
                const Tile &tile = map.at(it.x + t.dx, it.y + t.dy);

                same = same && tile.fsprite == (t.wall ? look.wall : 0) && (!t.floor || tile.sprite == look.floor);
            }
            matching += same;
        }
    }
    INFO("rooms like the stamp: " << matching);
    CHECK(matching > 0); /* (others are 3 or 5 deep, or have something else in their walls) */
}

TEST_CASE("a new shrine builds its room, gets the next bit and its name, as one undo step")
{
    constexpr int FREE_BIT = 2; /* the village's shrines have bits 0 and 1 */
    MapData map;
    std::string err;

    village(map);
    for (int f = 0; f < FACINGS; f++) {
        Editor ed(map);
        int fx = 0, fy = 0;

        ed.sprites = &known_by_studio();
        REQUIRE(free_room(map, (Facing)f, fx, fy));
        const std::vector<Tile> before = map.tiles;
        const size_t templates = map.item_templates.size();
        const int made = add_shrine(ed, (Facing)f, fx, fy, "Shrine in Testland", err);

        INFO(facing_name((Facing)f) << ": " << err);
        REQUIRE(made >= 0);
        const PlacedItem &it = map.items[(size_t)made];

        CHECK(it.name == "Shrine in Testland");
        CHECK(it.x == fx);
        CHECK(it.y == fy);
        CHECK(shrine_bit(it.table) == FREE_BIT);
        CHECK(map.item_templates.size() == templates); /* the kind is there already */
        CHECK((it.own & OWN_NAME) != 0);
        CHECK(shrines(map).size() == 3);
        for (const ShrineInfo &s : shrines(map)) {
            CHECK(s.problem == ShrineProblem::None);
        }
        const ShrineStamp stamp = shrine_stamp((Facing)f);
        const int floor = known_by_studio().number_of("ground/earth");
        const int wall = known_by_studio().number_of("scenery/walls/brown_stone");
        int doors = 0, candles = 0;

        REQUIRE(floor);
        REQUIRE(wall);

        for (const ShrineTile &t : stamp.tiles) {
            const Tile &tile = map.at(fx + t.dx, fy + t.dy);

            CHECK(tile.fsprite == (t.wall ? wall : 0));
            CHECK((tile.flags & 4) != 0); /* indoors */
            CHECK(((tile.flags & 3) == 3) == t.wall);
            if (t.floor) {
                CHECK(tile.sprite == floor);
            }
        }
        for (const ShrineItem &i : stamp.items) {
            const int at = map.item_at(fx + i.dx, fy + i.dy);

            REQUIRE(at >= 0);
            const int driver_nr = (int)table_int(map.items[(size_t)at].table, "driver");

            doors += driver_nr == IDR_SEYANDOOR;
            candles += map.items[(size_t)at].name == "Black Candle";
        }
        CHECK(doors == 1);
        CHECK(candles == 2);
        CHECK(ed.history.undo());
        CHECK(map.tiles.size() == before.size());
        bool same = true;

        for (size_t i = 0; i < before.size(); i++) {
            same = same && before[i].sprite == map.tiles[i].sprite && before[i].fsprite == map.tiles[i].fsprite &&
                   before[i].flags == map.tiles[i].flags;
        }
        CHECK(same);
        CHECK(shrines(map).size() == 2);
        CHECK(map.item_at(fx, fy) < 0);
        CHECK(ed.history.redo());
        CHECK(shrines(map).size() == 3);
        CHECK(ed.history.undo());
    }
}

TEST_CASE("a shrine is refused where something stands in the room or the room leaves the map")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const std::vector<ShrineInfo> all = shrines(map);
    const PlacedItem &old = map.items[(size_t)all[0].item];
    const size_t items = map.items.size(), templates = map.item_templates.size();

    CHECK(add_shrine(ed, Facing::West, old.x, old.y, "x", err) < 0); /* on top of a shrine */
    CHECK(err.find("item") != std::string::npos);
    CHECK(add_shrine(ed, Facing::West, 1, 1, "x", err) < 0); /* off the map */
    CHECK(err.find("map") != std::string::npos);
    int fx = 0, fy = 0;

    REQUIRE(free_room(map, Facing::East, fx, fy));
    CHECK(add_shrine(ed, Facing::East, fx, fy, "", err) < 0); /* no name */
    CHECK(map.items.size() == items);
    CHECK(map.item_templates.size() == templates);
    CHECK_FALSE(ed.history.undo()); /* nothing was recorded */
    /* an NPC in the way */
    for (size_t i = 0; i < map.npcs.size(); i++) {
        if (map.npcs[i].on_map() && map.npcs[i].x > 8 && map.npcs[i].y > 8) {
            const int nx = map.npcs[i].x, ny = map.npcs[i].y;

            CHECK(add_shrine(ed, Facing::South, nx, ny, "x", err) < 0);
            break;
        }
    }
}

TEST_CASE("a shrine that shares a bit is flagged and can be given a free one, as one undo step")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    const int copy = ed.duplicate_item(shrines(map)[1].item, err);

    REQUIRE(copy >= 0);
    int shared = 0;

    for (const ShrineInfo &s : shrines(map)) {
        shared += s.problem == ShrineProblem::SharedBit;
    }
    CHECK(shared == 2);
    const size_t kinds = map.item_templates.size();

    CHECK(give_free_bit(ed, copy, err));
    CHECK(map.item_templates.size() == kinds);
    for (const ShrineInfo &s : shrines(map)) {
        CHECK(s.problem == ShrineProblem::None);
        if (s.item == copy) {
            CHECK(s.bit == 2);
        }
    }
    CHECK(ed.history.undo());
    shared = 0;
    for (const ShrineInfo &s : shrines(map)) {
        shared += s.problem == ShrineProblem::SharedBit;
    }
    CHECK(shared == 2);
    CHECK_FALSE(give_free_bit(ed, map.item_at(1, 1) >= 0 ? map.item_at(1, 1) : -1, err));
}

TEST_CASE("a shrine's room is rebuilt to the standard one: the shrine and its bit stay, the old door and candles are "
          "replaced")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    int shrine = -1;

    for (const ShrineInfo &s : shrines(map)) {
        if (s.bit == 1) {
            shrine = s.item;
        }
    }
    REQUIRE(shrine >= 0);
    const int x = map.items[(size_t)shrine].x, y = map.items[(size_t)shrine].y;
    const int number = map.items[(size_t)shrine].number;
    const std::vector<Tile> before = map.tiles;

    CHECK_FALSE(rebuild_shrine_room(ed, shrine, Facing::West, err));
    CHECK(err == "The room needs the sprites ground/earth and scenery/walls/brown_stone.");
    ed.sprites = &known_by_studio();
    REQUIRE(rebuild_shrine_room(ed, shrine, Facing::West, err));
    CHECK(map.items[(size_t)shrine].x == x);
    CHECK(map.items[(size_t)shrine].y == y);
    CHECK(map.items[(size_t)shrine].number == number);
    CHECK(shrine_bit(map.items[(size_t)shrine].table) == 1);
    int doors = 0, candles = 0;

    for (const ShrineItem &i : shrine_stamp(Facing::West).items) {
        const int at = map.item_at(x + i.dx, y + i.dy);

        REQUIRE(at >= 0);
        doors += table_int(map.items[(size_t)at].table, "driver") == IDR_SEYANDOOR;
        candles += map.items[(size_t)at].name == "Black Candle";
    }
    CHECK(doors == 1);
    CHECK(candles == 2);
    CHECK(map.at(x, y - 4).fsprite == 0);
    CHECK(map.at(x - 1, y - 4).fsprite == known_by_studio().number_of("scenery/walls/brown_stone"));
    CHECK(shrines(map).size() == 2);
    CHECK(ed.history.undo());
    bool same = true;

    for (size_t i = 0; i < before.size(); i++) {
        same = same && before[i].fsprite == map.tiles[i].fsprite && before[i].flags == map.tiles[i].flags;
    }
    CHECK(same);
    /* something else in the way refuses it, changing nothing */
    int other = ed.add_item(0, x + 1, y - 2, err);

    if (other >= 0) {
        CHECK_FALSE(rebuild_shrine_room(ed, shrine, Facing::West, err));
    }
}
