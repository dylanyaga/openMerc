/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Selecting, copying, cutting, pasting and moving parts of the map. */
#include "studio_test.h"

TEST_CASE("moving a selection of only items and NPCs carries just those, in one step")
{
    MapData map;
    std::string load_err, err;

    REQUIRE(map.load(CONTENT, load_err));
    Editor ed(map);
    int item = -1, npc = -1;

    for (size_t i = 0; i < map.items.size() && item < 0; i++) {
        const PlacedItem &p = map.items[i];

        if (!p.deleted && p.x > 0 && p.x < MAP_SIZE - 3 && ed.can_place((int)i, p.x + 2, p.y, err)) {
            item = (int)i;
        }
    }
    for (size_t i = 0; i < map.npcs.size() && npc < 0; i++) {
        const Npc &n = map.npcs[i];

        if (n.on_map() && n.x < MAP_SIZE - 3 && ed.can_place_npc((int)i, n.x + 2, n.y, err)) {
            npc = (int)i;
        }
    }
    REQUIRE(item >= 0);
    REQUIRE(npc >= 0);
    const int ix = map.items[(size_t)item].x, iy = map.items[(size_t)item].y;
    const int nx = map.npcs[(size_t)npc].x, ny = map.npcs[(size_t)npc].y;
    const int floor_i = map.at(ix, iy).sprite, floor_n = map.at(nx, ny).sprite;
    Selection sel;
    SelectMask mask;

    sel.items.insert(item);
    sel.npcs.insert(npc);
    REQUIRE(ed.move_selection(sel, 2, 0, err, mask));
    CHECK(map.item_at(ix, iy) < 0);
    CHECK(map.item_at(ix + 2, iy) >= 0);
    CHECK(map.npcs[(size_t)npc].x == nx + 2);
    CHECK(map.npcs[(size_t)npc].y == ny);
    CHECK(map.at(ix, iy).sprite == floor_i); /* the floors stay where they were */
    CHECK(map.at(nx, ny).sprite == floor_n);
    CHECK(ed.undo()); /* one step for both */
    CHECK(map.item_at(ix, iy) >= 0);
    CHECK(map.npcs[(size_t)npc].x == nx);
}

TEST_CASE("a rectangle with only fsprite checked takes just the tiles that have one")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);

    map.tiles[(size_t)(20 + 20 * MAP_SIZE)].fsprite = 0;
    map.tiles[(size_t)(21 + 20 * MAP_SIZE)].fsprite = 77;
    SelectMask mask;

    mask.items = mask.npcs = false;
    mask.parts = PART_FSPRITE;
    Selection s = ed.select_rect(20, 20, 21, 20, mask);

    CHECK(s.tiles.size() == 1);
    CHECK(s.tiles.count(21 + 20 * MAP_SIZE) == 1);
    mask.parts = PART_FLOOR | PART_FSPRITE; /* both checked: every tile */
    CHECK(ed.select_rect(20, 20, 21, 20, mask).tiles.size() == 2);
    mask.parts = PART_FLOOR;
    CHECK(ed.select_rect(20, 20, 21, 20, mask).tiles.size() == 2);
}

TEST_CASE("a rectangle is copied, cut, pasted and moved, each one undo step")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const auto snapshot = [&] {
        std::string s;

        for (int y = 495; y < 535; y++) {
            for (int x = 485; x < 530; x++) {
                const Tile &t = map.at(x, y);

                s += std::to_string(t.sprite) + "," + std::to_string(t.fsprite) + "," + std::to_string(t.flags) + ";";
                s += std::to_string(map.item_at(x, y)) + ":" +
                     std::to_string(map.npc_at[(size_t)x + (size_t)y * MAP_SIZE]) + " ";
            }
        }
        return s;
    };
    const std::string before = snapshot();
    const Clip copy = ed.copy(491, 504, 520, 520); /* the Temple of Skua */

    CHECK(copy.w == 30);
    CHECK(copy.h == 17);
    CHECK(copy.tiles.size() == 30 * 17);
    CHECK(copy.items.size() > 10);
    CHECK(snapshot() == before); /* copying changes nothing */
    CHECK_FALSE(ed.dirty());

    const Clip cut = ed.cut(491, 504, 520, 520);

    CHECK(map.at(500, 510).sprite == 0);
    CHECK(map.item_at(500, 510) == -1);
    CHECK(cut.items.size() == copy.items.size());
    CHECK(ed.undo());
    CHECK(snapshot() == before);

    /* pasting the copy elsewhere makes new items; the NPCs of a copy stay where they were */
    const size_t items_before = map.items.size();

    REQUIRE(ed.paste(copy, 485, 525, err));
    CHECK(map.at(485, 525).sprite == copy.tiles[0].sprite);
    CHECK(map.items.size() == items_before + copy.items.size());
    CHECK(ed.undo());
    CHECK(map.at(485, 525).sprite != copy.tiles[0].sprite);

    /* a move is one step and keeps the NPCs */
    REQUIRE(ed.move_region(491, 504, 520, 520, 491, 524, err));
    CHECK(map.at(491, 524).sprite == copy.tiles[0].sprite);
    CHECK(map.at(500, 510).sprite == 0);
    for (const Clip::ClipNpc &n : copy.npcs) {
        CHECK(map.npcs[(size_t)n.index].x == 491 + n.dx);
        CHECK(map.npcs[(size_t)n.index].y == 524 + n.dy);
    }
    CHECK(ed.undo());
    CHECK(snapshot() == before);

    /* a selection of two neighbouring tiles moves one step along, even onto each other's old place; one undo */
    Selection two;
    const Tile first = map.at(500, 510), second = map.at(501, 510);

    two.tiles = {500 + 510 * MAP_SIZE, 501 + 510 * MAP_SIZE};
    SelectMask tiles_only;

    tiles_only.items = tiles_only.npcs = false;
    REQUIRE(ed.move_selection(two, 1, 0, err, tiles_only));
    CHECK(map.at(501, 510).sprite == first.sprite);
    CHECK(map.at(502, 510).sprite == second.sprite);
    CHECK(ed.undo());
    CHECK(snapshot() == before);
    CHECK_FALSE(ed.move_selection(two, MAP_SIZE, 0, err, tiles_only)); /* off the map: refused, nothing changed */
    CHECK(snapshot() == before);
}

TEST_CASE("copying a rectangle pastes NPCs as new NPCs; cutting moves the same ones")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const Clip copy = ed.copy(540, 495, 560, 510);

    REQUIRE_FALSE(copy.npcs.empty());
    size_t live = 0;

    for (const Npc &n : map.npcs) {
        live += n.on_map();
    }
    REQUIRE(ed.paste(copy, 700, 700, err));
    size_t after = 0;

    for (const Npc &n : map.npcs) {
        after += n.on_map();
    }
    CHECK(after == live + copy.npcs.size());
    CHECK(ed.undo());
    const Clip cut = ed.cut(540, 495, 560, 510);

    CHECK(cut.npcs.size() == copy.npcs.size());
    CHECK(map.npc_at[(size_t)(540 + copy.npcs[0].dx) + (size_t)(495 + copy.npcs[0].dy) * MAP_SIZE] == -1);
    REQUIRE(ed.paste(cut, 700, 700, err));
    size_t again = 0;

    for (const Npc &n : map.npcs) {
        again += n.on_map();
    }
    CHECK(again == live); /* the same NPCs, moved */
    CHECK(char_flag_table().size() > 4);
    bool respawn = false;

    for (const NamedFlag &f : char_flag_table()) {
        respawn = respawn || (std::string(f.name) == "RESPAWN" && f.bit == 4);
    }
    CHECK(respawn); /* Npc::CF_RESPAWN_BIT is the shared list's RESPAWN */
}

TEST_CASE("a selection takes the layers the mask lets through, and the flag filter keeps flagged tiles")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int x0 = 491, y0 = 504, x1 = 520, y1 = 520; /* the Temple of Skua */
    SelectMask all;
    const Selection everything = ed.select_rect(x0, y0, x1, y1, all);

    CHECK(everything.tiles.size() == 30u * 17u);
    CHECK_FALSE(everything.npcs.empty());
    SelectMask only_items = all;

    only_items.tiles = only_items.npcs = false;
    const Selection items = ed.select_rect(x0, y0, x1, y1, only_items);
    CHECK(items.tiles.empty());
    CHECK(items.npcs.empty());
    CHECK(items.items == everything.items);

    SelectMask indoors = all;
    indoors.flags = 1u << 2; /* MF_INDOORS */
    const Selection in = ed.select_rect(x0, y0, x1, y1, indoors);
    CHECK_FALSE(in.tiles.empty());
    for (int i : in.tiles) {
        CHECK((map.tiles[(size_t)i].flags & indoors.flags) != 0);
    }

    /* clearing a flag on the selected tiles is one undo step */
    SelectMask tiles_only = indoors;
    tiles_only.items = tiles_only.npcs = false;
    const Selection flagged = ed.select_rect(x0, y0, x1, y1, tiles_only);
    const int n = ed.edit_flags(flagged, indoors.flags, FlagAction::Clear);
    CHECK(n == (int)flagged.tiles.size());
    CHECK(ed.select_rect(x0, y0, x1, y1, tiles_only).tiles.empty());
    ed.undo();
    CHECK(ed.select_rect(x0, y0, x1, y1, tiles_only).tiles.size() == flagged.tiles.size());
    ed.edit_flags(flagged, 1u << 0, FlagAction::Toggle);
    ed.edit_flags(flagged, 1u << 0, FlagAction::Toggle);
    ed.set_layer(flagged, Layer::Zone, 2);
    for (int i : flagged.tiles) {
        CHECK(map.tiles[(size_t)i].zone == 2);
    }

    /* the wand: the connected tiles that carry the flag */
    const int fx = *flagged.tiles.begin() % MAP_SIZE, fy = *flagged.tiles.begin() / MAP_SIZE;
    const Selection wand = ed.select_connected(fx, fy, tiles_only);
    CHECK_FALSE(wand.tiles.empty());
    CHECK(wand.tiles.count(fy * MAP_SIZE + fx) == 1u);
    CHECK(ed.select_connected(0, 0, tiles_only).tiles.empty()); /* no such flag there */

    Selection s = ed.select_at(fx, fy, all);
    Editor::combine(s, ed.select_at(fx + 1, fy, all), SelectMode::Add);
    CHECK(s.tiles.size() == 2u);
    Editor::combine(s, ed.select_at(fx, fy, all), SelectMode::Remove);
    CHECK(s.tiles.size() == 1u);
    /* Ctrl never adds: taking out a tile that is not selected changes nothing */
    Editor::combine(s, ed.select_at(fx, fy, all), SelectMode::Remove);
    CHECK(s.tiles.size() == 1u);
    CHECK(s.tiles.count(fy * MAP_SIZE + fx) == 0u);

    /* a masked cut leaves the layers it does not take */
    const size_t before_items = map.items.size();
    SelectMask just_tiles = all;
    just_tiles.items = just_tiles.npcs = false;
    ed.cut(x0, y0, x1, y1, just_tiles);
    CHECK(map.at(x0 + 1, y0 + 1).flags == 0);
    int alive = 0;
    for (const PlacedItem &p : map.items) {
        alive += !p.deleted;
    }
    CHECK(alive > 0);
    CHECK(map.items.size() == before_items);
}

TEST_CASE("a rectangle takes only the items of the workspace's family")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int penta = -1;

    for (size_t i = 0; i < map.items.size() && penta < 0; i++) {
        if (!map.items[i].deleted && family_of(map.items[i].table) == ItemFamily::Pentagram) {
            penta = (int)i;
        }
    }
    REQUIRE(penta >= 0);
    const int x = map.items[(size_t)penta].x, y = map.items[(size_t)penta].y;
    SelectMask mask;

    mask.tiles = mask.npcs = false;
    mask.item_family = (int)ItemFamily::Pentagram;
    Selection s = ed.select_rect(x - 20, y - 20, x + 20, y + 20, mask);

    CHECK(s.items.count(penta) == 1);
    for (int i : s.items) {
        CHECK(family_of(map.items[(size_t)i].table) == ItemFamily::Pentagram);
    }
    mask.item_family = (int)ItemFamily::Plain;
    s = ed.select_rect(x - 20, y - 20, x + 20, y + 20, mask);
    CHECK(s.items.count(penta) == 0);
    mask.item_family = -1; /* Move: every family */
    CHECK(ed.select_rect(x, y, x, y, mask).items.count(penta) == 1);
    CHECK(ed.select_at(x, y, mask).items.count(penta) == 1);
    mask.item_family = (int)ItemFamily::Portal;
    CHECK(ed.select_at(x, y, mask).items.count(penta) == 0);
}
