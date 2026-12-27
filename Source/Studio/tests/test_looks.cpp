/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The looks of the characters: their names, and choosing one by its picture. */
#include "sitting.h"

#include <algorithm>
#include <set>
#include "gfx/sprite_files.h"
#include "world/anim.h"
#include "world/looks.h"
#include "world/sprite_names.h"

namespace {

const Look *look_of(const std::vector<Look> &all, int sprite)
{
    for (const Look &look : all) {
        if (look.sprite == sprite) {
            return &look;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("a look is a character of the art library; what else somebody wears is none and is not offered")
{
    MapData map;
    ArtLibrary art;

    village(map);
    const Npc &someone = map.npcs[0];

    REQUIRE(someone.sprite > 0);
    art.entries.push_back({"Grass", ArtKind::Floor, someone.sprite, 4, 0});
    CHECK(looks(map, art).empty());
    CHECK_FALSE(is_look(art, someone.sprite));
    art.entries.clear();
    art.entries.push_back({"Templar (M)", ArtKind::Character, someone.sprite, 1024, 0});
    art.entries.push_back({"Amber Knight", ArtKind::Character, 60000, 1024, 0});
    art.entries.push_back({"Lamp", ArtKind::Object, 40000, 1, 0});
    const std::vector<Look> all = looks(map, art);

    REQUIRE(look_of(all, someone.sprite));
    CHECK(look_of(all, someone.sprite)->name == "Templar (M)");
    CHECK(look_of(all, someone.sprite)->worn > 0);
    CHECK(is_look(art, someone.sprite));
    CHECK_FALSE(is_look(art, someone.sprite + 1)); /* a picture in the middle of a set */
    CHECK_FALSE(is_look(art, 40000));
    CHECK_FALSE(is_look(art, 0));
    REQUIRE(look_of(all, 60000)); /* worn by nobody, offered all the same */
    CHECK(look_of(all, 60000)->worn == 0);
    CHECK(look_wearers(*look_of(all, 60000)) == "Worn by nobody yet");
    CHECK_FALSE(look_of(all, 40000));
    CHECK(std::is_sorted(all.begin(), all.end(), [](const Look &a, const Look &b) { return a.name < b.name; }));
    /* found by its name, by who wears it, by its number */
    const Look &templar = *look_of(all, someone.sprite);

    CHECK(look_matches(templar, "TEMPL"));
    CHECK(look_matches(templar, someone.name));
    CHECK(look_matches(templar, std::to_string(someone.sprite)));
    CHECK_FALSE(look_matches(templar, "amber"));

    SpriteNames names;

    names.build(map, art);
    CHECK(names.of(someone.sprite) == "Templar (M)");
}

TEST_CASE("every character of the game wears a look that has a name and all its pictures, and no two looks share one")
{
    MapData map;
    ArtLibrary art;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    SpriteFiles files;

    REQUIRE(files.scan(GFX, err));
    art.read(files.sprites());
    std::set<std::string> names;

    for (const Npc &n : map.npcs) {
        if (n.deleted || !n.sprite) {
            continue;
        }
        INFO(n.number, " ", n.name);
        CHECK(is_look(art, n.sprite));
    }
    for (const Look &look : looks(map, art)) {
        CAPTURE(look.sprite);
        CHECK((look.sprite - 2000) % 1024 == 0); /* the server counts in sets */
        const bool named = std::any_of(art.entries.begin(), art.entries.end(), [&](const Art &a) {
            return a.kind == ArtKind::Character && a.first == look.sprite && a.name == look.name;
        });

        CHECK(named);
        CHECK(names.insert(look.name).second);
        const std::vector<int> &all = character_offsets();

        CHECK(std::all_of(all.begin(), all.end(), [&](int k) { return files.has_file(look.sprite + k); }));
    }
}

TEST_CASE("an NPC gets another look by its name, without a number")
{
    Sitting s(Workspace::Npcs);

    s.project.art.entries.push_back({"Amber Knight", ArtKind::Character, 60000, 1024, 0});
    s.project.art.entries.push_back({"Templar (M)", ArtKind::Character, 4048, 1024, 0});
    s.look_at(552, 503);
    s.click(552, 503); /* the guard */
    REQUIRE(s.picks().npcs.selected >= 0);
    const int guard = s.picks().npcs.selected;

    REQUIRE(s.map().npcs[(size_t)guard].sprite == 3024);
    s.screen->click("Look (1)");
    s.screen->click("##Not a character. Choose a look..."); /* the art library does not have what the guard wears */
    CHECK(s.screen->has("##Templar (M)"));
    CHECK_FALSE(s.screen->has("##Guard"));
    s.screen->type("##lookfilter", "amber");
    CHECK_FALSE(s.screen->has("##Templar (M)"));
    s.screen->click("##Amber Knight");
    s.screen->click("Apply");
    CHECK(s.map().npcs[(size_t)guard].sprite == 60000);
    CHECK(s.desk->editor.history.undo());
    CHECK(s.map().npcs[(size_t)guard].sprite == 3024);
}
