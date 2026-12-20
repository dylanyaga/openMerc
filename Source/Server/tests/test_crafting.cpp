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
 * The crafting item kinds (game/items/kinds/user/: potion, necklace, ring
 * part, amulet part, lab 8 key, eye collector, soulstone): every crafting
 * template, used by Tomtane with every item that might go with it in his
 * hand (and with nothing, money, or from the ground), pinned as a digest
 * of what happened: the answer, what he was told, and the templates and
 * records of what he holds afterwards (templates, not item numbers).
 */
#include "testutil.h"

#include <string.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>

#include <set>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/entity.h"
#include "game/items/items.h"
#include "game/items/item_data.h"
#include "game/items/kinds/item_kind.h"
#include "game/world/recipes.h"
#include "app/game.h"
#include "core/ranks.h"
#include "app/app.h"

#include "characterize.h"

namespace {

const int litan = 1352;
const unsigned int money = 0x80000000u | 1234;

/* the templates with this driver */
std::vector<int> templates_of(int driver)
{
    std::vector<int> t;
    for (int n = 1; n < MAXTITEM; n++) {
        if (world.item_templates[n].used && world.item_templates[n].driver == (unsigned)driver) {
            t.push_back(n);
        }
    }
    return t;
}

/* what might be in the hand: every crafting template, the herbs, gems,
   teeth, eyes and key parts they take, the soulstone's equipment and a
   few that fit nothing */
std::vector<int> hand_candidates(void)
{
    std::set<int> s;
    for (int d :
         {IDR_POTION, IDR_NECKLACE, IDR_RINGPART, IDR_AMULETPART, IDR_LAB8KEY, IDR_EYECOLLECTOR, IDR_SOULSTONE}) {
        for (int t : templates_of(d)) {
            s.insert(t);
            const struct item &r = world.item_templates[t];
            if (d == IDR_EYECOLLECTOR) {
                for (int n = 0; n < 10; n++) { /* the eyes and the result */
                    if (r.data[n]) {
                        s.insert(r.data[n]);
                    }
                }
            }
            if (d == IDR_LAB8KEY) {
                for (int n = 0; n < 4; n++) {
                    if (r.data[n]) {
                        s.insert(r.data[n]);
                    }
                }
            }
        }
    }
    for (int t : {IT_REDFLOWER,      IT_PURPLEFLOWER,    IT_YELLOWFLOWER,    IT_BLUEFLOWER,    IT_GREENFLOWER,
                  IT_JUNGLEFLOWER1,  IT_JUNGLEFLOWER2,   IT_JUNGLEFLOWER3,   IT_YELLOWTULIP,   IT_LIZARDTOOTH,
                  IT_SMALL_RUBY,     IT_MEDIUM_RUBY,     IT_BIG_RUBY,        IT_SMALL_EMERALD, IT_MEDIUM_EMERALD,
                  IT_BIG_EMERALD,    IT_SMALL_SAPPHIRE,  IT_MEDIUM_SAPPHIRE, IT_BIG_SAPPHIRE,  IT_HUGE_RUBY,
                  IT_HUGE_EMERALD,   IT_HUGE_SAPPHIRE,   IT_SIGN_CASTLEWAY,  IT_TORCH,         IT_FLASK,
                  IT_HEALPOTION,     IT_MANAPOTION,      IT_BRONZE_DAGGER,   IT_BRONZE_SWORD,  IT_STEEL_AXE,
                  IT_BONE_SWORD,     IT_ICE_TWOHANDER,   IT_CLOTH_HELMET,    IT_LEATHER_ARMOR, IT_BRONZE_BOOTS,
                  IT_TITANIUM_CLOAK, IT_EMERALD_SLEEVES, IT_GOLDEN_LEGGINGS, IT_CRYSTAL_ARMOR, IT_SOULSTONE,
                  IT_TOMBSTONE,      IT_PARCHMENT}) {
        s.insert(t);
    }
    std::vector<int> v;
    for (int t : s) {
        if (t > 0 && t < MAXTITEM && world.item_templates[t].used) {
            v.push_back(t);
        }
    }
    return v;
}

struct Crafting {
    OpenWorld w;
    Listener ear{MAXPLAYER - 1};
    Digest d;

    Crafting()
    {
        game().item_pool.init();
        ear.attach(litan);
        ear.c.state = LoginState::normal;
        srandom(11);
        empty_handed();
    }
    void empty_handed()
    {
        struct character &c = world.chars[litan];
        c.citem = 0;
        memset(c.item, 0, sizeof(c.item));
    }
    /* everything Tomtane has: gone again */
    void clear()
    {
        struct character &c = world.chars[litan];
        if (c.citem && !(c.citem & 0x80000000)) {
            world.items[c.citem].used = USE_EMPTY;
        }
        for (int n = 0; n < MAXINV; n++) {
            if (c.item[n]) {
                world.items[c.item[n]].used = USE_EMPTY;
            }
        }
        empty_handed();
    }
    /* an item of template t as made by Item::create, with a soulstone's
       rank and experience when it is one */
    static Item make(int t, int rank = 4)
    {
        Item it = Item::create(t);
        REQUIRE(it);
        if (it->driver == IDR_SOULSTONE) {
            SoulstoneData(it).set_rank(rank);
            SoulstoneData(it).set_exp(Ranks::start[rank - 1] + 100);
        }
        return it;
    }
    void fold_item(Item it)
    {
        struct item r = it.rec();
        r.carried = r.carried == (unsigned)litan; /* not who, just whether */
        fold_bytes(d, &r, sizeof(r));
    }
    /* Tomtane uses template t (in his backpack, or on the ground) with held in
       his hand: hold is 0 (nothing), -1 (money) or a template */
    void use(int t, int hold, bool carried)
    {
        clear();
        struct character &c = world.chars[litan];
        Item it = make(t);
        Item held;
        if (hold > 0) {
            held = make(hold);
            held->carried = litan;
            c.citem = held.nr();
        } else if (hold < 0) {
            c.citem = money;
        }
        if (carried) {
            it->carried = litan;
            c.item[0] = it.nr();
        } else {
            it->carried = 0;
        }

        d.add(t);
        d.add(hold);
        d.add(carried);
        d.add(item_kind(it->driver).use(Character(litan), it));
        ear.fold(d); /* what he was told, with its log level */
        d.add(it.used());
        d.add(held ? held.used() : -1);
        d.add(c.citem == money);
        if (c.citem && !(c.citem & 0x80000000)) {
            fold_item(Item((int)c.citem));
        }
        for (int n = 0; n < MAXINV; n++) {
            d.add(n);
            if (c.item[n]) {
                fold_item(Item((int)c.item[n]));
            }
        }
        if (!carried && it.used()) { /* still on the ground (or changed there) */
            fold_item(it);
        }
        if (!carried) {
            it->used = USE_EMPTY;
        }
        if (held && held.used() && !(c.citem == (unsigned)held.nr())) {
            bool kept = false;
            for (int n = 0; n < MAXINV; n++) {
                kept |= c.item[n] == (unsigned)held.nr();
            }
            if (!kept) {
                held->used = USE_EMPTY;
            }
        }
        clear();
    }
    /* every template of the driver with every hand, carried; and with a
       few hands from the ground */
    void all(int driver)
    {
        std::vector<int> hands = hand_candidates();
        std::vector<int> ts = templates_of(driver);
        REQUIRE(!ts.empty());
        for (int t : ts) {
            use(t, 0, true);
            use(t, -1, true);
            for (int h : hands) {
                use(t, h, true);
            }
            use(t, 0, false);
            use(t, hands[hands.size() / 2], false);
            for (int h : hands) {
                if (world.item_templates[h].driver == (unsigned)driver) {
                    use(t, h, false);
                }
            }
        }
    }
};

} // namespace

TEST_CASE("crafting: potions and herbs, every pair")
{
    Crafting k;
    k.all(IDR_POTION);
    CHECK(k.d.h == 2509671550439024017ULL);
}

TEST_CASE("crafting: necklaces and lizard's teeth, every pair")
{
    Crafting k;
    k.all(IDR_NECKLACE);
    CHECK(k.d.h == 15744048092626010001ULL);
}

TEST_CASE("crafting: ring parts and gems, every pair")
{
    Crafting k;
    k.all(IDR_RINGPART);
    CHECK(k.d.h == 12627573025406430548ULL);
}

TEST_CASE("crafting: amulet parts, every pair")
{
    Crafting k;
    k.all(IDR_AMULETPART);
    CHECK(k.d.h == 8461836769066468545ULL);
}

TEST_CASE("crafting: lab 8 key parts, every pair")
{
    Crafting k;
    k.all(IDR_LAB8KEY);
    CHECK(k.d.h == 18421464492590295839ULL);
}

TEST_CASE("crafting: eye collectors, every eye, and filled up")
{
    Crafting k;
    k.all(IDR_EYECOLLECTOR);
    /* looking at one lists its free slots */
    for (int t : templates_of(IDR_EYECOLLECTOR)) {
        k.clear();
        Item it = Crafting::make(t);
        it->carried = litan;
        item_kind(IDR_EYECOLLECTOR).look(Character(litan), it);
        k.ear.fold(k.d);
    }
    /* filled eye by eye until it makes its result */
    for (int t : templates_of(IDR_EYECOLLECTOR)) {
        k.clear();
        Item it = Crafting::make(t);
        it->carried = litan;
        world.chars[litan].item[0] = it.nr();
        for (int n = 0; n < 9; n++) {
            int eye = world.item_templates[t].data[n];
            if (!eye) {
                continue;
            }
            Item held = Crafting::make(eye);
            held->carried = litan;
            world.chars[litan].citem = held.nr();
            int slot = 0;
            for (int m = 0; m < MAXINV; m++) {
                if (world.chars[litan].item[m] && Item((int)world.chars[litan].item[m])->driver == IDR_EYECOLLECTOR) {
                    slot = m;
                }
            }
            Item now((int)world.chars[litan].item[slot]);
            k.d.add(item_kind(IDR_EYECOLLECTOR).use(Character(litan), now));
            k.ear.fold(k.d);
            for (int m = 0; m < MAXINV; m++) {
                if (world.chars[litan].item[m]) {
                    k.fold_item(Item((int)world.chars[litan].item[m]));
                }
            }
            k.d.add(world.chars[litan].citem);
        }
    }
    CHECK(k.d.h == 2805913654039918004ULL);
}

TEST_CASE("crafting: soulstones with everything that goes into one")
{
    Crafting k;
    k.all(IDR_SOULSTONE);
    /* stronger stones on equipment, many times: every random enhancement */
    for (int t : templates_of(IDR_SOULSTONE)) {
        for (int rank : {12, 20}) {
            for (int eq : {IT_BRONZE_SWORD, IT_STEEL_AXE, IT_CRYSTAL_ARMOR, IT_TITANIUM_CLOAK, IT_CLOTH_HELMET}) {
                for (int roll = 0; roll < 40; roll++) {
                    k.clear();
                    Item stone = Crafting::make(t, rank);
                    stone->carried = litan;
                    world.chars[litan].item[0] = stone.nr();
                    Item held = Crafting::make(eq);
                    held->carried = litan;
                    world.chars[litan].citem = held.nr();
                    k.d.add(item_kind(IDR_SOULSTONE).use(Character(litan), stone));
                    k.ear.fold(k.d);
                    k.fold_item(held);
                }
            }
        }
        /* two strong stones merged: past rank 20 "as high as they go" */
        for (int rank : {19, 20, 21}) {
            k.clear();
            Item stone = Crafting::make(t, rank);
            stone->carried = litan;
            world.chars[litan].item[0] = stone.nr();
            Item other = Crafting::make(t, 23);
            other->carried = litan;
            world.chars[litan].citem = other.nr();
            k.d.add(item_kind(IDR_SOULSTONE).use(Character(litan), stone));
            k.ear.fold(k.d);
            k.fold_item(stone);
        }
    }
    CHECK(k.d.h == 4480255701866336300ULL);
}

TEST_CASE("crafting: a soulstone may add weapon value to a weapon, never to armor")
{
    Crafting k;
    world.chars[litan].points_tot = Ranks::start[19]; /* rank 20: the stone's whole rank goes in */
    for (int eq : {IT_BRONZE_SWORD, IT_BRONZE_ARMOR}) {
        bool more_weapon = false;
        for (int roll = 0; roll < 300 && !more_weapon; roll++) {
            k.clear();
            Item stone = Crafting::make(IT_SOULSTONE, 1); /* rank 1: one roll, strength 0 or 1 */
            SoulstoneData(stone).set_rank(4);             /* a few rolls */
            stone->carried = litan;
            world.chars[litan].item[0] = stone.nr();
            Item held = Crafting::make(eq);
            held->carried = litan;
            world.chars[litan].citem = held.nr();
            int before = world.items[held.nr()].weapon[0];
            REQUIRE(item_kind(IDR_SOULSTONE).use(Character(litan), stone) == 1);
            more_weapon = world.items[held.nr()].weapon[0] > before;
        }
        INFO("equipment ", eq);
        CHECK(more_weapon == (eq == IT_BRONZE_SWORD));
    }
}

TEST_CASE("crafting: a soulstone turns a healing or mana potion into a greater one")
{
    Crafting k;
    for (auto [potion, greater] :
         {std::pair{IT_HEALPOTION, IT_GREATERHEAL}, std::pair{IT_MANAPOTION, IT_GREATERMANA}}) {
        INFO("potion ", potion);
        k.clear();
        Item stone = Crafting::make(IT_SOULSTONE);
        stone->carried = litan;
        world.chars[litan].item[0] = stone.nr();
        Item held = Crafting::make(potion);
        held->carried = litan;
        world.chars[litan].citem = held.nr();

        CHECK(item_kind(IDR_SOULSTONE).use(Character(litan), stone) == 1);
        CHECK_FALSE(stone.used());
        CHECK_FALSE(held.used());
        CHECK(v(world.chars[litan].citem) == 0);
        int got = 0, count = 0;
        for (int n = 0; n < MAXINV; n++) {
            if (int in = world.chars[litan].item[n]) {
                got = world.items[in].temp;
                count++;
            }
        }
        CHECK(count == 1);
        CHECK(got == greater);
    }
}

TEST_CASE("crafting: a soulstone only adds requirements its user meets now")
{
    Crafting k;
    struct character &c = world.chars[litan];
    c.points_tot = Ranks::start[19]; /* rank 20: the stone's whole rank goes in */
    /* knows the sword and the dagger, nothing else; no mana */
    for (int n = 0; n < MAXSKILL; n++) {
        c.skill[n][ST_BARE] = 0;
    }
    c.skill[SK_SWORD][ST_BARE] = 30;
    c.skill[SK_DAGGER][ST_BARE] = 12;
    for (int n = 0; n < MAXATTRIB; n++) {
        c.attrib[n][ST_BARE] = 20;
    }
    c.hp[ST_BARE] = 100;
    c.mana[ST_BARE] = 0;

    int armor = 0, sword = 0;
    for (int roll = 0; roll < 60; roll++) {
        k.clear();
        Item stone = Crafting::make(IT_SOULSTONE, 20);
        stone->carried = litan;
        c.item[0] = stone.nr();
        Item held = Crafting::make(IT_BRONZE_ARMOR);
        held->carried = litan;
        c.citem = held.nr();
        struct item before = world.items[held.nr()];
        REQUIRE(item_kind(IDR_SOULSTONE).use(Character(litan), stone) == 1);
        const struct item &after = world.items[held.nr()];

        INFO("roll ", roll);
        for (int n = 0; n < MAXSKILL; n++) {
            if (!c.skill[n][ST_BARE]) {
                CHECK(int(after.skill[n][IB_REQUIRED]) == int(before.skill[n][IB_REQUIRED]));
                CHECK(int(after.skill[n][IB_WORN]) == int(before.skill[n][IB_WORN]));
            } else {
                CHECK(after.skill[n][IB_REQUIRED] <= std::max<int>(c.skill[n][ST_BARE], before.skill[n][IB_REQUIRED]));
            }
        }
        for (int n = 0; n < MAXATTRIB; n++) {
            CHECK(after.attrib[n][IB_REQUIRED] <= std::max<int>(c.attrib[n][ST_BARE], before.attrib[n][IB_REQUIRED]));
        }
        CHECK(after.hp[IB_REQUIRED] <= std::max<int>(c.hp[ST_BARE], before.hp[IB_REQUIRED]));
        CHECK(int(after.mana[IB_REQUIRED]) == int(before.mana[IB_REQUIRED]));
        CHECK(int(after.mana[IB_WORN]) == int(before.mana[IB_WORN]));
        armor += after.armor[0] - before.armor[0];
        sword += after.skill[SK_SWORD][IB_WORN] - before.skill[SK_SWORD][IB_WORN];
    }
    CHECK(armor > 0);
    CHECK(sword > 0);
}

TEST_CASE("crafting: a soulstone whose user has no room left puts all of it into armor")
{
    Crafting k;
    struct character &c = world.chars[litan];
    c.points_tot = Ranks::start[19]; /* rank 20: the stone's whole rank goes in */
    for (int n = 0; n < MAXSKILL; n++) {
        c.skill[n][ST_BARE] = c.skill[n][ST_BARE] ? 1 : 0;
    }
    for (int n = 0; n < MAXATTRIB; n++) {
        c.attrib[n][ST_BARE] = 1;
    }
    c.hp[ST_BARE] = 1;
    c.mana[ST_BARE] = 1;

    int armor = 0;
    for (int roll = 0; roll < 60; roll++) {
        k.clear();
        Item stone = Crafting::make(IT_SOULSTONE, 20);
        stone->carried = litan;
        c.item[0] = stone.nr();
        Item held = Crafting::make(IT_BRONZE_ARMOR);
        held->carried = litan;
        c.citem = held.nr();
        struct item before = world.items[held.nr()];
        REQUIRE(item_kind(IDR_SOULSTONE).use(Character(litan), stone) == 1);
        const struct item &after = world.items[held.nr()];
        INFO("roll ", roll);
        CHECK(memcmp(after.attrib, before.attrib, sizeof(before.attrib)) == 0);
        CHECK(memcmp(after.skill, before.skill, sizeof(before.skill)) == 0);
        CHECK(memcmp(after.hp, before.hp, sizeof(before.hp)) == 0);
        CHECK(memcmp(after.mana, before.mana, sizeof(before.mana)) == 0);
        armor += after.armor[0] - before.armor[0];
    }
    /* each stone's 20 rank points end up as armor (half of each roll's strength, rounded
       down); lost strength would leave a fraction of that */
    CHECK(armor >= 60 * 6);
}

/* a soulstone of rank <stone> (and <stone_exp>, if given) used on a <held> template by
   Tomtane at rank <user> */
static void enhance(Crafting &k, int stone_rank, int user_rank, int held_t, Item &stone, Item &held, int stone_exp = 0)
{
    struct character &c = world.chars[litan];
    c.points_tot = user_rank ? Ranks::start[user_rank - 1] : 0;
    REQUIRE(Character(litan).rank() == user_rank);
    k.clear();
    stone = Crafting::make(IT_SOULSTONE, stone_rank);
    if (stone_exp) {
        SoulstoneData(stone).set_exp(stone_exp);
    }
    stone->carried = litan;
    c.item[0] = stone.nr();
    held = Crafting::make(held_t);
    held->carried = litan;
    c.citem = held.nr();
    k.ear.text();
    REQUIRE(item_kind(IDR_SOULSTONE).use(Character(litan), stone) == 1);
}

TEST_CASE("crafting: a soulstone spends at most its user's rank and keeps the rest")
{
    Crafting k;
    Item stone, held;

    enhance(k, 20, 5, IT_BRONZE_ARMOR, stone, held);
    CHECK(held->min_rank == 5);
    CHECK(std::string(held->description) == "A Bronze Armor enhanced by a rank 5 soulstone.");
    REQUIRE(stone.used());
    /* pays what a rank 5 stone holds: a fresh rank 20 stone falls just below rank 20 */
    const int left = Ranks::start[19] + 100 - Ranks::start[4];
    CHECK(int(SoulstoneData(stone).exp()) == left);
    CHECK(SoulstoneData(stone).rank() == 19);
    CHECK(std::string(stone->description) == "Level 19 soulstone, holding " + std::to_string(left) + " exp.");
    CHECK(int(world.chars[litan].item[0]) == stone.nr());
    CHECK(k.ear.text().find("The soulstone enhanced the Bronze Armor and still holds power.") != std::string::npos);

    /* weaker than its user: all of it goes in, the stone is gone */
    enhance(k, 3, 5, IT_BRONZE_ARMOR, stone, held);
    CHECK(held->min_rank == 3);
    CHECK_FALSE(stone.used());
    CHECK(k.ear.text().find("still holds power") == std::string::npos);

    /* a Private spends one rank and can still wear the item */
    enhance(k, 20, 0, IT_BRONZE_ARMOR, stone, held);
    CHECK(held->min_rank == 0);
    REQUIRE(stone.used());
    CHECK(int(SoulstoneData(stone).exp()) == Ranks::start[19] + 100 - Ranks::start[0]);
    CHECK(SoulstoneData(stone).rank() == 20);

    /* a stone halfway through rank 20 stays rank 20 for a rank 10 user, not for rank 15 */
    const int mid = (Ranks::start[19] + Ranks::start[20]) / 2;
    for (auto [user, after] : {std::pair{10, 20}, std::pair{15, 19}}) {
        INFO("user rank ", user);
        enhance(k, 20, user, IT_BRONZE_ARMOR, stone, held, mid);
        REQUIRE(stone.used());
        CHECK(int(SoulstoneData(stone).exp()) == mid - Ranks::start[user - 1]);
        CHECK(int(SoulstoneData(stone).rank()) == after);
    }
}

TEST_CASE("crafting: a soulstone adds armor only to armor pieces and may raise endurance")
{
    Crafting k;
    Item stone, held;
    bool weapon_armor = false, armor_weapon = false, endurance = false;
    const struct item sword = *Crafting::make(IT_BRONZE_SWORD).operator->();
    const struct item armor = *Crafting::make(IT_BRONZE_ARMOR).operator->();
    for (int roll = 0; roll < 200; roll++) {
        enhance(k, 20, 20, IT_BRONZE_SWORD, stone, held);
        weapon_armor |= held->armor[0] != sword.armor[0];
        enhance(k, 20, 20, IT_BRONZE_ARMOR, stone, held);
        armor_weapon |= held->weapon[0] != armor.weapon[0];
        endurance |= held->end[IB_WORN] != armor.end[IB_WORN];
    }
    CHECK_FALSE(weapon_armor);
    CHECK_FALSE(armor_weapon);
    CHECK(endurance);
}

TEST_CASE("crafting: every crafting item must be carried to be used")
{
    Crafting k;
    struct character &c = world.chars[litan];
    const struct {
        int t, hold;
    } cases[] = {
            {IT_FLASK, IT_REDFLOWER},
            {templates_of(IDR_NECKLACE)[0], IT_LIZARDTOOTH},
            {IT_GOLD_PIECE, 0},
            {IT_GOLDEN_RING, IT_SMALL_RUBY},
            {IT_AMULETPART1, IT_AMULETPART2},
            {IT_SOULSTONE, IT_BRONZE_SWORD},
            {IT_SOULSTONE, IT_REDFLOWER},
    };
    for (auto [t, hold] : cases) {
        INFO("template ", t, " holding ", hold);
        k.clear();
        k.ear.text();
        Item it = Crafting::make(t);
        it->carried = 0;
        Item held;
        if (hold) {
            held = Crafting::make(hold);
            held->carried = litan;
            c.citem = held.nr();
        }
        CHECK(item_kind(it->driver).use(Character(litan), it) == 0);
        std::string said = k.ear.text();
        said.erase(std::remove(said.begin(), said.end(), '\0'), said.end());
        CHECK(said == "Too difficult to do on the ground.\n");
        CHECK(it.used());
        CHECK(int(it->temp) == t);
        if (hold) {
            CHECK(held.used());
            CHECK(int(c.citem) == held.nr());
        }
        it->used = USE_EMPTY;
    }
}

/* what the server log got while f ran */
static std::string logged_by(const std::function<void()> &f)
{
    auto size = [] {
        return std::filesystem::exists(app().log.file_name()) ? std::filesystem::file_size(app().log.file_name()) : 0;
    };
    auto from = size();
    f();
    std::ifstream in(app().log.file_name());
    in.seekg((std::streamoff)from);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

/* the server log's crafting lines in <out>: what follows "): " on each line that has it */
static std::vector<std::string> craft_lines(const std::string &out)
{
    std::vector<std::string> v;
    size_t at = 0;
    while (at < out.size()) {
        size_t end = out.find('\n', at);
        std::string line = out.substr(at, end == std::string::npos ? std::string::npos : end - at);
        size_t p = line.find("): ");
        if (p != std::string::npos && line.find("Tomtane") != std::string::npos) {
            v.push_back(line.substr(p + 3));
        }
        if (end == std::string::npos) {
            break;
        }
        at = end + 1;
    }
    return v;
}

TEST_CASE("crafting: one server log line after a craft, none after a refusal")
{
    Crafting k;
    struct character &c = world.chars[litan];
    c.points_tot = Ranks::start[19];
    const int key = templates_of(IDR_LAB8KEY)[0], eyes = templates_of(IDR_EYECOLLECTOR)[0];
    const struct {
        int t, hold;
    } cases[] = {
            {IT_FLASK, IT_REDFLOWER},
            {templates_of(IDR_NECKLACE)[0], IT_LIZARDTOOTH},
            {IT_GOLD_PIECE, 0},
            {IT_GOLDEN_RING, IT_SMALL_RUBY},
            {IT_AMULETPART1, IT_AMULETPART2},
            {key, (int)world.item_templates[key].data[0]},
            {eyes, (int)world.item_templates[eyes].data[0]},
            {IT_SOULSTONE, IT_BRONZE_SWORD},
            {IT_SOULSTONE, IT_REDFLOWER},
            {IT_SOULSTONE, IT_SOULSTONE},
    };
    for (auto [t, hold] : cases) {
        for (bool fits : {true, false}) {
            INFO("template ", t, " holding ", hold, " fits ", fits);
            k.clear();
            int h = fits ? hold : IT_TOMBSTONE;
            Item it = Crafting::make(t);
            it->carried = litan;
            c.item[0] = it.nr();
            Item held;
            if (h) {
                held = Crafting::make(h);
                held->carried = litan;
                c.citem = held.nr();
            }
            std::string want =
                    h ? std::string("Added ") + held->name + " to " + it->name : std::string("Polished ") + it->name;
            int r = -1;
            std::string out = logged_by([&] { r = item_kind(it->driver).use(Character(litan), it); });
            std::vector<std::string> lines = craft_lines(out);
            CHECK(r == (fits ? 1 : 0));
            if (fits) {
                REQUIRE(lines.size() == 1);
                CHECK(lines[0] == want);
            } else {
                CHECK(lines.empty());
            }
        }
    }
}

TEST_CASE("crafting: with the item store full the parts make room for the result")
{
    Crafting k;
    struct character &c = world.chars[litan];
    const int necklace = templates_of(IDR_NECKLACE)[0];
    const struct {
        int t, hold, made;
    } cases[] = {
            {IT_FLASK, IT_REDFLOWER, IT_HEALPOTION},
            {necklace, IT_LIZARDTOOTH, necklace + 1},
            {IT_GOLD_PIECE, 0, IT_GOLDEN_RING},
            {IT_GOLDEN_RING, IT_SMALL_RUBY, IT_GOLDEN_SMALL_RUBY_RING},
            {IT_AMULETPART1, IT_AMULETPART2, IT_AMULETPART12},
    };
    for (auto [t, hold, made] : cases) {
        INFO("template ", t, " holding ", hold);
        k.clear();
        Item it = Crafting::make(t);
        it->carried = litan;
        c.item[0] = it.nr();
        if (hold) {
            Item held = Crafting::make(hold);
            held->carried = litan;
            c.citem = held.nr();
        }
        std::vector<int> filled;
        for (int n = 1; n < MAXITEM; n++) {
            if (world.items[n].used == USE_EMPTY) {
                world.items[n].used = USE_ACTIVE;
                filled.push_back(n);
            }
        }
        const struct item zero = world.items[0];

        CHECK(item_kind(it->driver).use(Character(litan), it) == 1);
        CHECK(memcmp(&world.items[0], &zero, sizeof(zero)) == 0);
        int got = 0;
        for (int n = 0; n < MAXINV; n++) {
            if (c.item[n] && world.items[c.item[n]].used) {
                got = world.items[c.item[n]].temp;
            }
        }
        CHECK(got == made);
        for (int n : filled) {
            if (world.items[n].used == USE_ACTIVE && !world.items[n].temp) {
                world.items[n].used = USE_EMPTY;
            }
        }
    }
}

TEST_CASE("crafting: money in the hand counts as an empty hand")
{
    Crafting k;
    struct character &c = world.chars[litan];
    const struct {
        int t;
        const char *says;
    } cases[] = {
            {IT_FLASK, "What do you want to do with it?\n"},
            {IT_AMULETPART1, "Nothing happens.\n"},
            {IT_SOULSTONE,
             "Try using something with the soulstone. That is, click on the stone with an item under your cursor.\n"},
    };
    for (auto [t, says] : cases) {
        for (bool coins : {false, true}) {
            INFO("template ", t, " coins ", coins);
            k.clear();
            Item it = Crafting::make(t);
            it->carried = litan;
            c.item[0] = it.nr();
            c.citem = coins ? money : 0;
            k.ear.text();
            CHECK(item_kind(it->driver).use(Character(litan), it) == 0);
            std::string said = k.ear.text();
            said.erase(std::remove(said.begin(), said.end(), '\0'), said.end());
            CHECK(said == std::string(says));
            c.citem = 0;
        }
    }
}

TEST_CASE("crafting: a silver ring refuses every huge stone, saying so")
{
    Crafting k;
    struct character &c = world.chars[litan];
    for (int gem : {IT_HUGE_RUBY, IT_HUGE_EMERALD, IT_HUGE_SAPPHIRE}) {
        INFO("gem ", gem);
        k.clear();
        Item ring = Crafting::make(IT_SILVER_RING);
        ring->carried = litan;
        c.item[0] = ring.nr();
        Item held = Crafting::make(gem);
        held->carried = litan;
        c.citem = held.nr();
        k.ear.text();
        CHECK(item_kind(ring->driver).use(Character(litan), ring) == 0);
        std::string said = k.ear.text();
        said.erase(std::remove(said.begin(), said.end(), '\0'), said.end());
        CHECK(said == "This stone is too powerful for a silver ring.\n");
        CHECK(ring.used());
        CHECK(int(ring->temp) == IT_SILVER_RING);
        CHECK(held.used());
        CHECK(int(c.citem) == held.nr());
    }
}

TEST_CASE("crafting: the pairs and the soulstone's equipment are what the recipes say")
{
    Crafting k;
    Recipes &r = game().recipes;
    /* Tomtane uses base with held in his hand: the use's answer, and what he got */
    auto use = [&](int base, int held) {
        k.clear();
        struct character &c = world.chars[litan];
        Item it = Crafting::make(base);
        it->carried = litan;
        c.item[0] = it.nr();
        if (held) {
            Item h = Crafting::make(held);
            h->carried = litan;
            c.citem = h.nr();
        }
        int ok = item_kind(it->driver).use(Character(litan), it);
        int got = 0;
        for (int n = 0; n < MAXINV; n++) {
            if (c.item[n]) {
                got = world.items[c.item[n]].temp;
            }
        }
        return std::pair{ok, got};
    };

    /* new results for a pair of each book */
    r.potion.rows = {{IT_FLASK, IT_REDFLOWER, IT_MANAPOTION, ""}};
    r.ring.rows = {{IT_GOLDEN_RING, IT_SMALL_RUBY, IT_SILVER_RING, ""}};
    r.polish.rows = {{IT_GOLD_PIECE, 0, IT_SILVER_RING, ""}};
    r.amulet.rows = {{IT_AMULETPART1, IT_AMULETPART2, IT_SUN_AMULET, ""}};
    CHECK(use(IT_FLASK, IT_REDFLOWER) == std::pair{1, (int)IT_MANAPOTION});
    CHECK(use(IT_GOLDEN_RING, IT_SMALL_RUBY) == std::pair{1, (int)IT_SILVER_RING});
    CHECK(use(IT_GOLD_PIECE, 0) == std::pair{1, (int)IT_SILVER_RING});
    CHECK(use(IT_AMULETPART1, IT_AMULETPART2) == std::pair{1, (int)IT_SUN_AMULET});
    CHECK(use(IT_FLASK, IT_PURPLEFLOWER).first == 0); /* its row is gone */

    CHECK(use(IT_SOULSTONE, IT_BRONZE_SWORD).first == 1);
    r.soulstone_equipment.erase(IT_BRONZE_SWORD);
    CHECK(use(IT_SOULSTONE, IT_BRONZE_SWORD).first == 0);
}
