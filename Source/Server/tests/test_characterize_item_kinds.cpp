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
 * Characterisation test for the item kinds (game/items/item_*.cpp): every
 * driver's use, on the world's own items of that driver and on new items
 * from its templates, by a player with random values (strength, skills,
 * luck, rank, kindred, a god or not), with the item on the ground, in the
 * backpack, in the hand or wielded, and something in the hand (nothing,
 * money, the templates the item's data names, the parts and keys the kinds
 * look for), or by no one. Each probe starts from the same world: whatever
 * it changed in the records (characters, items, map, effects, templates,
 * globals) is folded and put back. Recorded on the code before the kinds'
 * bodies moved to the handles; see test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "app/app.h"
#include "game/items/kinds/item_kind.h"

#include "characterize.h"

namespace {

const int pl = 1344; /* Litan */

/* fold the records of one array that differ from the snapshot, and put them back */
template <typename T> void fold_restore(Digest &d, int tag, T *live, const std::vector<T> &snap)
{
    const size_t n = snap.size(), block = 64;
    for (size_t i = 0; i < n; i += block) {
        size_t k = std::min(block, n - i);
        if (memcmp(live + i, snap.data() + i, k * sizeof(T)) == 0) {
            continue;
        }
        for (size_t j = i; j < i + k; j++) {
            if (memcmp(live + j, &snap[j], sizeof(T)) != 0) {
                d.add(tag);
                d.add((long long)j);
                fold_bytes(d, live + j, sizeof(T));
                memcpy((void *)(live + j), &snap[j], sizeof(T));
            }
        }
    }
}

template <typename T> std::vector<T> copy_of(const Records<T> &r)
{
    return std::vector<T>(r.data(), r.data() + r.count());
}

/* the world as it was before a probe */
struct Snapshot {
    std::vector<struct character> chars, char_templates;
    std::vector<struct item> items, item_templates;
    std::vector<struct map> map;
    std::vector<struct effect> effects;
    std::vector<struct global> globals;

    Snapshot()
        : chars(copy_of(world.chars)), char_templates(copy_of(world.char_templates)), items(copy_of(world.items)),
          item_templates(copy_of(world.item_templates)), map(copy_of(world.map)), effects(copy_of(world.effects)),
          globals(copy_of(world.globals))
    {}

    void fold_restore_all(Digest &d)
    {
        fold_restore(d, 1, world.chars.data(), chars);
        fold_restore(d, 2, world.char_templates.data(), char_templates);
        fold_restore(d, 3, world.items.data(), items);
        fold_restore(d, 4, world.item_templates.data(), item_templates);
        fold_restore(d, 5, world.map.data(), map);
        fold_restore(d, 6, world.effects.data(), effects);
        fold_restore(d, 7, world.globals.data(), globals);
    }
};

/* the templates the kinds compare the hand with (parts, gems, keys, potions, flowers) */
std::vector<int> wanted_templates(void)
{
    std::vector<int> t = {337,
                          338,
                          339,
                          340,
                          341,
                          342,
                          343,
                          344,
                          345,
                          346,
                          347,
                          360,
                          361,
                          471,
                          472,
                          473,
                          474,
                          475,
                          476,
                          487,
                          488,
                          489,
                          499,
                          IT_AGILITYPOTION,
                          IT_ARENANOTE,
                          IT_ARENASCROLL,
                          IT_BLACKPOTION,
                          IT_BLUEFLOWER,
                          IT_BLUEGREENPOTION,
                          IT_BLUEPOTION,
                          IT_BLUEREDGREENPOTION,
                          IT_BLUEYELLOWGREENPOTION,
                          IT_BSCOIN_CIRCLE,
                          IT_BSCOIN_EMPTY,
                          IT_BSCOIN_STAR,
                          IT_FLASK,
                          IT_GORGE13KEY,
                          IT_GREATERHEAL,
                          IT_GREATERMANA,
                          IT_GREENFLOWER,
                          IT_GREENPOTION,
                          IT_HEALPOTION,
                          IT_JUNGLEFLOWER1,
                          IT_JUNGLEFLOWER2,
                          IT_JUNGLEFLOWER3,
                          IT_LAGSCROLL,
                          IT_LIFEPOTION,
                          IT_LIZARDTOOTH,
                          IT_MANAPOTION,
                          IT_ORANGEPOTION,
                          IT_PICKAXE,
                          IT_PURPLEFLOWER,
                          IT_REDFLOWER,
                          IT_REDGREENPOTION,
                          IT_REDYELLOWGREENPOTION,
                          IT_SEYANSWORD,
                          IT_SEYANSWORD_VOID,
                          IT_SOULSTONE,
                          IT_YELLOWFLOWER,
                          IT_YELLOWGREENPOTION,
                          IT_YELLOWPOTION,
                          IT_YELLOWTULIP,
                          IT_YELLOWTULIPPOTION,
                          IT_TAVERNSCROLL,
                          IT_GORNSCROLL,
                          IT_FORESTSCROLL,
                          IT_STAFFERSSCROLL,
                          IT_INNSCROLL};
    for (int n = 1, k = 0; n < MAXTITEM && k < 3; n++) { /* things the labyrinth destroys */
        if (world.item_templates[n].used != USE_EMPTY && (world.item_templates[n].flags & IF_LABYDESTROY)) {
            t.push_back(n);
            k++;
        }
    }
    std::vector<int> out;
    for (int n : t) {
        if (n > 0 && n < MAXTITEM && world.item_templates[n].used != USE_EMPTY) {
            out.push_back(n);
        }
    }
    return out;
}

/* what to use: a world item (in place) or a template (made new each probe) */
struct Example {
    int in;   /* the world's item, or 0 */
    int temp; /* else this template */
};

/* up to <per> of the world's items with the driver (spread over the numbers) and <tper> of its templates */
std::vector<Example> examples(int driver, size_t per, size_t tper)
{
    std::vector<int> live;
    for (int in = 1; in < MAXITEM; in++) {
        if (world.items[in].used == USE_ACTIVE && world.items[in].driver == driver) {
            live.push_back(in);
        }
    }
    std::vector<Example> out;
    for (size_t k = 0; k < per && k < live.size(); k++) {
        out.push_back({live[k * live.size() / std::min(per, live.size())], 0});
    }
    size_t t = 0;
    for (int n = 1; n < MAXTITEM && t < tper; n++) {
        if (world.item_templates[n].used != USE_EMPTY && world.item_templates[n].driver == driver) {
            out.push_back({0, n});
            t++;
        }
    }
    return out;
}

/* an NPC to be the spell scrolls' other target */
int some_npc(void)
{
    for (int cn = 2; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && is_npc(cn) && world.chars[cn].x > 10) {
            return cn;
        }
    }
    return 0;
}

/* take cn off the map wherever it stands now */
void lift(int cn)
{
    for (int m : {world.chars[cn].x + world.chars[cn].y * MAPX, world.chars[cn].tox + world.chars[cn].toy * MAPX}) {
        if (m >= 0 && m < MAPX * MAPY) {
            if (world.map[m].ch == (unsigned)cn) {
                world.map[m].ch = 0;
            }
            if (world.map[m].to_ch == (unsigned)cn) {
                world.map[m].to_ch = 0;
            }
        }
    }
}

/* a new item from template n in the hand, for the probe */
unsigned int hand_item(int n)
{
    int in = Item::create(n).nr();
    if (!in) {
        return 0;
    }
    world.items[in].carried = pl;
    return in;
}

/* the player for a probe: random values that the kinds look at */
void shape_player(Rng &r, int other)
{
    struct character &ch = world.chars[pl];
    ch.flags &= ~(unsigned long long)(CF_GOD | CF_IMP | CF_CREATOR | CF_STAFF | CF_BUILDMODE | CF_NOMAGIC);
    if (r.next(10) == 0) {
        ch.flags |= CF_GOD;
    }
    if (r.next(3) == 0) {
        ch.kindred ^= KIN_PURPLE;
    }
    if (r.next(4) == 0) {
        ch.kindred ^= KIN_FEMALE;
    }
    ch.attrib[AT_STREN][ST_TOTAL] = r.next(2) ? r.range(90, 110) : r.range(10, 200);
    for (int a = 0; a < 5; a++) {
        if (r.next(3) == 0) {
            ch.attrib[a][0] = r.range(1, 120);
            ch.attrib[a][2] = r.range(1, 120);
        }
    }
    for (int s = 0; s < 50; s++) {
        if (r.next(4) == 0) {
            ch.skill[s][0] = r.range(0, 3) == 0 ? 0 : r.range(1, 120);
            ch.skill[s][2] = r.range(0, 3) == 0 ? 0 : r.range(1, 120);
            ch.skill[s][ST_TOTAL] = r.range(0, 150);
        }
    }
    ch.hp[0] = r.range(10, 300);
    ch.hp[2] = r.range(10, 300);
    ch.end[0] = r.range(10, 300);
    ch.end[2] = r.range(10, 300);
    ch.mana[0] = r.range(10, 300);
    ch.mana[2] = r.range(10, 300);
    ch.a_hp = r.range(0, 300) * 1000;
    ch.a_end = r.range(0, 300) * 1000;
    ch.a_mana = r.range(0, 300) * 1000;
    ch.luck = r.next(3) ? r.range(-12000, 200) : 0;
    ch.gold = r.range(0, 4) == 0 ? 0 : r.range(1, 1000000);
    ch.points_tot = r.next(3) ? r.range(0, 30000000) : 0;
    ch.skill_target1 = r.next(3) == 0 ? 0 : (r.next(2) ? pl : other);
    if (r.next(3) == 0) {
        ch.kindred ^= KIN_SEYAN_DU;
    }
    if (r.next(4) == 0) { /* one of the classes, or none */
        static const unsigned int kin[] = {0,           KIN_MERCENARY,   KIN_HARAKIM,  KIN_TEMPLAR,
                                           KIN_WARRIOR, KIN_SORCERER,    KIN_SEYAN_DU, KIN_ARCHHARAKIM,
                                           KIN_PURPLE,  KIN_ARCHTEMPLAR, KIN_MONSTER};
        ch.kindred = kin[r.next(11)] | (r.next(2) ? KIN_MALE : KIN_FEMALE);
    }
    if (r.next(2)) {
        ch.data[CHD_GORGE] = r.range(0, 13);
    }
    if (r.next(3) == 0) {
        ch.data[CHD_SEYANSHRINES] = r.range(0, 1 << 20);
    }
    if (r.next(3) == 0) {
        ch.data[CHD_FIREPOINTS] = r.range(0, 30);
    }
    if (r.next(3) == 0) {
        ch.data[CHD_PENTEXP] = r.range(0, 5000);
    }
    for (int k = 0; k < 20; k++) {
        ch.spell[k] = 0;
    }
    for (int k = 0; k < 40; k++) {
        ch.item[k] = 0;
    }
    ch.citem = 0;
    ch.worn[WN_RHAND] = 0;
    if (r.next(4) == 0) { /* nothing worn */
        for (int k = 0; k < 20; k++) {
            ch.worn[k] = 0;
        }
    }
}

struct Probe {
    Digest &d;
    Rng &r;
    Listener &ear;
    std::vector<int> wanted;
    int other;
    int x0, y0;
    int count = 0;

    Snapshot &snap;
    std::vector<int> players = the_players();
    std::vector<int> pentagrams = [] {
        std::vector<int> out;
        for (int n = 1; n < MAXITEM; n++) {
            if (world.items[n].used != USE_EMPTY && world.items[n].driver == IDR_PENTAGRAM) {
                out.push_back(n);
            }
        }
        return out;
    }();

    /* the player and the world's item in as in the snapshot */
    void reset(int in)
    {
        lift(pl);
        world.chars[pl] = snap.chars[pl];
        if (in) {
            const struct item &was = snap.items[in];
            world.items[in] = was;
            if (!was.carried && was.x > 0 && was.y > 0) {
                int m = was.x + was.y * MAPX;
                world.map[m] = snap.map[m];
            }
        }
    }

    void fold_after(int in)
    {
        ear.fold(d);
        fold_char(d, pl);
        fold_bytes(d, &world.items[in], sizeof(struct item));
    }

    /* the player steps onto the world's item in (from a random side), and maybe off again */
    void step(int in)
    {
        count++;
        srandom(1000 + count);
        reset(in);
        shape_player(r, other);
        struct item &it = world.items[in];
        if (it.carried || it.x < 3 || it.y < 3 || it.x >= MAPX - 3 || it.y >= MAPY - 3) {
            d.add(-2);
            return;
        }
        static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
        int side = r.next(4);
        struct character &ch = world.chars[pl];
        ch.used = USE_ACTIVE;
        ch.frx = (short)(it.x + dx[side]);
        ch.fry = (short)(it.y + dy[side]);
        ch.x = ch.tox = it.x;
        ch.y = ch.toy = it.y;
        if (r.next(5) == 0) {
            ch.flags |= CF_BODY; /* bodies don't trigger anything */
        }
        if (r.next(4) == 0) {
            it.active = r.next(2) ? 0 : r.range(1, 100);
        }
        if (it.driver == IDR_TRAP && r.next(2)) { /* the other kinds of trap */
            it.data[IDD_TRAP_TYPE] = r.range(0, 5);
            if (r.next(3) == 0) {
                it.data[IDD_TRAP_LINK] = r.next(2) ? 0 : (unsigned int)(it.x + 1 + it.y * MAPX);
            }
        }
        if (r.next(3) == 0) { /* someone stands on the far side */
            int m = (it.x - dx[side]) + (it.y - dy[side]) * MAPX;
            if (!world.map[m].ch) {
                world.map[m].ch = other;
            }
        }
        unsigned int held = r.next(3) == 0 ? hand_item(wanted[r.next((int)wanted.size())]) : 0;
        ch.citem = held;
        world.map[it.x + it.y * MAPX].to_ch = pl;
        game().map.place(Character(pl));
        d.add(world.chars[pl].x);
        d.add(world.chars[pl].y);
        fold_after(in);
        if (r.next(2) && world.chars[pl].used == USE_ACTIVE) {
            game().map.remove(Character(pl));
            fold_after(in);
        }
    }

    /* the item's timer runs out, under random conditions */
    void expire(int in)
    {
        count++;
        srandom(1000 + count);
        reset(in);
        struct item &it = world.items[in];
        if (r.next(3) == 0) {
            it.active = r.next(2) ? 0 : r.range(1, 100);
        }
        if (r.next(3) == 0) {
            int k = r.next(10);
            it.data[k] = r.next(2) ? 0 : it.data[k] + 1;
        }
        if (it.driver == IDR_BLOODPENTA && r.next(2)) { /* every state, the wrap after 7 */
            it.data[IDD_BLOODPENTA_STATE] = r.range(0, 9);
        }
        if (r.next(3) == 0 && !it.carried && it.x > 2 && it.y > 2) { /* the player next to it */
            shape_player(r, other);
            stand(pl, it.x + 1, it.y);
        }
        Item(in).expire();
        d.add(world.globals->ticker);
        fold_after(in);
    }

    /* the player looks at the item, with random values */
    void look(int in)
    {
        count++;
        srandom(1000 + count);
        reset(in);
        shape_player(r, other);
        struct item &it = world.items[in];
        if (r.next(3) == 0) {
            int k = r.next(10);
            it.data[k] = r.next(2) ? 0 : (unsigned int)wanted[r.next((int)wanted.size())];
        }
        Item(in).look_more(Character(pl));
        fold_after(in);
    }

    /* the player in the world with things in the backpack, worn and as spells (aged by the item tick) */
    void carry_some(void)
    {
        reset(0);
        shape_player(r, other);
        stand(pl, x0, y0);
        for (int k = r.range(1, 6); k > 0; k--) {
            world.chars[pl].item[r.next(40)] = hand_item(wanted[r.next((int)wanted.size())]);
        }
        for (int k = r.range(0, 4); k > 0; k--) {
            unsigned int w = hand_item(wanted[r.next((int)wanted.size())]);
            if (w) {
                world.items[w].active = r.next(2) ? 0 : r.range(1, 50);
                world.chars[pl].worn[r.next(20)] = w;
            }
        }
        if (r.next(2)) {
            world.chars[pl].citem = hand_item(wanted[r.next((int)wanted.size())]);
        }
        for (int k = r.range(0, 2); k > 0; k--) {
            unsigned int sp = hand_item(IT_BLANK);
            if (sp) {
                world.items[sp].flags |= IF_SPELL;
                world.items[sp].temp = r.range(1, 40);
                world.items[sp].active = world.items[sp].duration = r.range(1, 40);
                world.chars[pl].spell[r.next(20)] = sp;
            }
        }
    }

    /* one use of the example under random conditions; the player and the
       world's item start as in the snapshot */
    void use(const Example &ex, int force_hand = 0)
    {
        count++;
        srandom(1000 + count);
        lift(pl);
        world.chars[pl] = snap.chars[pl];
        if (ex.in) {
            const struct item &was = snap.items[ex.in];
            world.items[ex.in] = was;
            if (!was.carried && was.x > 0 && was.y > 0) {
                int m = was.x + was.y * MAPX;
                world.map[m] = snap.map[m];
            }
        }
        shape_player(r, other);

        int in = ex.in;
        if (!in) {
            in = Item::create(ex.temp).nr();
            if (!in) {
                d.add(-1);
                return;
            }
        }
        struct item &it = world.items[in];
        int where = force_hand ? 1 : r.next(ex.in ? 6 : 4); /* 0 ground, 1 backpack, 2 hand, 3 wielded, 4-5 in place */
        bool on_map = it.carried == 0 && it.x > 0 && it.y > 0 && world.map[it.x + it.y * MAPX].it == (unsigned)in;
        if (where >= 4 && !on_map) {
            where = 0;
        }
        if (where >= 4 || (where == 0 && on_map)) {
            stand(pl, it.x + 1, it.y);
        } else {
            if (on_map) {
                world.map[it.x + it.y * MAPX].it = 0;
            }
            stand(pl, x0, y0);
            if (where == 0) {
                int m = world.chars[pl].x + 1 + world.chars[pl].y * MAPX;
                if (!world.map[m].it) {
                    it.carried = 0;
                    it.x = (short)(m % MAPX);
                    it.y = (short)(m / MAPX);
                    world.map[m].it = in;
                } else {
                    where = 1;
                }
            }
            if (where == 1) {
                it.carried = pl;
                world.chars[pl].item[r.next(40)] = in;
            } else if (where == 2) {
                it.carried = pl;
                world.chars[pl].citem = in;
            } else if (where == 3) {
                it.carried = pl;
                world.chars[pl].worn[WN_RHAND] = in;
            }
        }
        if (r.next(4) == 0) {
            it.active = r.next(2) ? 0 : r.range(1, 100);
        }

        /* the hand, unless the item is in it */
        if (force_hand) {
            world.chars[pl].citem = hand_item(force_hand);
        } else if (where != 2) {
            int h = r.next(10);
            if (h == 0) {
                world.chars[pl].citem = 0x80000000u | (unsigned)r.range(1, 100000);
            } else if (h <= 3) {
                std::vector<int> named;
                for (int k = 0; k < 10; k++) {
                    int n = (int)it.data[k];
                    if (n > 0 && n < MAXTITEM && world.item_templates[n].used != USE_EMPTY) {
                        named.push_back(n);
                    }
                }
                if (!named.empty()) {
                    world.chars[pl].citem = hand_item(named[r.next((int)named.size())]);
                }
            } else if (h <= 6) {
                world.chars[pl].citem = hand_item(wanted[r.next((int)wanted.size())]);
            } else if (h == 7) {
                world.chars[pl].citem = hand_item(it.temp ? it.temp : 1);
            }
        }
        /* a key or part in the backpack */
        if (r.next(3) == 0) {
            int n = (int)it.data[r.next(10)];
            if (n > 0 && n < MAXTITEM && world.item_templates[n].used != USE_EMPTY) {
                for (int k = 0; k < 40; k++) {
                    if (!world.chars[pl].item[k]) {
                        world.chars[pl].item[k] = hand_item(n);
                        break;
                    }
                }
            }
        }
        for (int k = r.next(4); k > 0; k--) { /* more in the backpack */
            int slot = r.next(40);
            if (!world.chars[pl].item[slot]) {
                world.chars[pl].item[slot] = hand_item(wanted[r.next((int)wanted.size())]);
            }
        }
        if (r.next(3) == 0) { /* something worn */
            int slot = r.next(20);
            if (!world.chars[pl].worn[slot]) {
                world.chars[pl].worn[slot] = hand_item(wanted[r.next((int)wanted.size())]);
            }
        }
        for (int k = r.next(3) == 0 ? r.range(1, 2) : 0; k > 0; k--) { /* spells, a recall among them */
            unsigned int sp = hand_item(IT_BLANK);
            if (sp) {
                world.items[sp].flags |= IF_SPELL;
                world.items[sp].temp = r.next(2) ? SK_RECALL : r.range(1, 40);
                world.items[sp].active = world.items[sp].duration = r.range(1, 1000);
                world.chars[pl].spell[r.next(20)] = sp;
            }
        }
        if (r.next(8) == 0 && world.chars[pl].citem && !(world.chars[pl].citem & 0x80000000u)) {
            snprintf(world.items[world.chars[pl].citem].description, sizeof(it.description), "%s",
                     r.next(2) ? "ONE FIRE POINT" : "TWO FIRE POINTS");
        }
        if (it.driver == IDR_CRYSTAL && r.next(2)) { /* a group short of members */
            it.data[IDD_CRYSTAL_COUNT] += r.range(1, 6);
        }
        if (it.driver == IDR_PENTAGRAM && r.next(2)) { /* every level's rank limit */
            it.data[IDD_PENTA_LEVEL] = r.range(0, 14);
        }
        if (it.driver == IDR_SEYANSHRINE) { /* luck around the 50 a new blade costs, the blade worn or not */
            if (r.next(2)) {
                world.chars[pl].luck = r.range(45, 55);
            }
            if (r.next(2)) {
                world.chars[pl].kindred |= KIN_SEYAN_DU;
            }
            if (r.next(2)) {
                unsigned int sword = hand_item(IT_SEYANSWORD);
                if (sword) {
                    world.items[sword].data[IDD_SEYANSWORD_OWNER] = r.next(4) ? pl : other;
                    world.chars[pl].worn[WN_RHAND] = sword;
                }
            }
        }
        if (it.driver == IDR_EXPLORERPOINT && r.next(2)) { /* the cap at a tenth of the experience */
            world.chars[pl].points_tot = r.range(0, 20000);
        }
        if (it.driver == IDR_TELEPORTSCROLL && r.next(2)) {
            int back = r.range(0, TICKS * 60 * 8);
            it.data[IDD_TSCROLL_LAGTIME] = world.globals->ticker > back ? world.globals->ticker - back : 1;
        }
        if (r.next(4) == 0) { /* the other players' fire points */
            for (int co : players) {
                if (co != pl) {
                    world.chars[co].data[CHD_FIREPOINTS] = r.next(2) ? r.range(0, 30) : 0;
                }
            }
        }
        if (it.driver == IDR_PENTAGRAM && r.next(3) == 0) { /* everyone else's pentagrams held by the player */
            for (int pn : pentagrams) {
                if (pn != in) {
                    world.items[pn].active = (unsigned int)-1;
                    world.items[pn].data[IDD_PENTA_ACTIVATOR] = pl;
                }
            }
            it.active = 0;
        }
        bool giver = it.driver == IDR_CREATEITEM || it.driver == IDR_PERSONALCHEST || it.driver == IDR_ATTACKTRIGGER ||
                     it.driver == IDR_WATERPOT || it.driver == IDR_TREASURECHEST;
        if (giver && r.next(4) == 0) { /* a template number out of range: nothing is made */
            static const int bad[] = {-1, 0, 1, 983, MAXTITEM - 1, MAXTITEM, MAXTITEM + 1};
            it.data[it.driver == IDR_TREASURECHEST ? r.next(2) : 0] = bad[r.next(7)];
        }
        if (it.driver == IDR_WATERPOT && it.data[IDD_WATERPOT_NEEDS] > 0 && r.next(2) &&
            it.data[IDD_WATERPOT_NEEDS] < MAXTITEM) { /* what it needs in the hand */
            if (unsigned int need = hand_item(it.data[IDD_WATERPOT_NEEDS])) {
                world.chars[pl].citem = need;
            }
        }
        if ((it.driver == IDR_CREATEITEM || it.driver == IDR_PERSONALCHEST) && r.next(3) == 0) {
            it.data[IDD_CREATE_PERSONAL] ^= 1; /* bound to its taker or not, on either chest */
        }
        if (it.driver == IDR_SKILLSCROLL && r.next(3) == 0) { /* the skill at its maximum */
            int sk = it.data[IDD_SCROLL_SKILL];
            if (sk >= 0 && sk < 50) {
                world.chars[pl].skill[sk][0] = world.chars[pl].skill[sk][2];
            }
        }
        if (giver && r.next(4) == 0) { /* a full backpack */
            unsigned int filler = hand_item(IT_BLANK);
            for (int k = 0; k < 40 && filler; k++) {
                if (!world.chars[pl].item[k]) {
                    world.chars[pl].item[k] = filler;
                }
            }
        }
        if (r.next(4) == 0) { /* the pools at their maximum (raise scrolls) */
            world.chars[pl].hp[0] = world.chars[pl].hp[2];
            world.chars[pl].end[0] = world.chars[pl].end[2];
            world.chars[pl].mana[0] = world.chars[pl].mana[2];
        }
        if ((it.driver == IDR_GARGOYLE || it.driver == IDR_GROLM) && r.next(3) == 0) { /* not carried */
            it.carried = 0;
        }
        world.chars[pl].flags &= ~(unsigned long long)(CF_UPDATE | CF_SAVEME);

        Character user = !force_hand && r.next(10) == 0 ? Character() : Character(pl);
        int times = r.next(4) == 0 ? 2 : 1;
        for (int t = 0; t < times; t++) {
            d.add(item_kind(world.items[in].driver).use(user, Item(in)));
        }
        d.add(where);
        ear.fold(d);
        fold_char(d, pl);
        fold_bytes(d, &world.items[in], sizeof(struct item));
        unsigned int held = world.chars[pl].citem;
        if (held && !(held & 0x80000000u) && held < MAXITEM) {
            fold_bytes(d, &world.items[held], sizeof(struct item));
        }
    }
};

/* the world for a case, a probe on it, and f(probe, snapshot); the digest */
template <typename F> unsigned long long with_probe(int seed, F f)
{
    OpenWorld w;
    srandom(5);
    game().item_pool.init();
    game().pathfinder.init();
    ensure_see_map();
    game().riddles.init(); /* the Lab 9 switches' questions, as at start-up */
    game().clock.set_mode(Clock::Mode::simulated);
    for (int n = 0; n < MAXEFFECT; n++) {
        world.effects[n].used = 0;
    }
    REQUIRE(world.chars[pl].used != USE_EMPTY);
    /* a spot well inside the map */
    int x0 = 400, y0 = 400;
    for (int m = 400 + 400 * MAPX; m < MAPX * (MAPY - 100); m++) {
        if (free_tile(m) && free_tile(m + 1) && free_tile(m + 2) && m % MAPX > 100 && m % MAPX < MAPX - 100) {
            x0 = m % MAPX;
            y0 = m / MAPX;
            break;
        }
    }
    int other = some_npc();
    REQUIRE(other);

    Digest d;
    Rng r(0x17e3 + seed);
    LogTo log("kinds.log");
    capture_stderr([&] {
        Listener ear(MAXPLAYER - 1);
        ear.attach(pl);
        Snapshot snap;
        Probe p{d, r, ear, wanted_templates(), other, x0, y0, 0, snap};
        REQUIRE(p.wanted.size() > 30);
        f(p, snap);
    });
    game().clock.set_mode(Clock::Mode::real);
    fold_log(d, log.file);
    return d.h;
}

/* the world's items with these flags, by driver: up to <per> each */
std::vector<int> items_with(unsigned long long flag, size_t per)
{
    std::vector<int> count(256), out;
    for (int in = 1; in < MAXITEM; in++) {
        if (world.items[in].used == USE_ACTIVE && (world.items[in].flags & flag)) {
            int drv = world.items[in].driver & 255;
            if ((size_t)count[drv]++ < per) {
                out.push_back(in);
            }
        }
    }
    return out;
}

/* every driver from first to last, on up to <per> world items and <tper> templates, <rounds> each */
unsigned long long uses(int first, int last, size_t per, size_t tper, int rounds)
{
    return with_probe(first, [&](Probe &p, Snapshot &snap) {
        for (int driver = first; driver <= last; driver++) {
            std::vector<Example> ex = examples(driver, per, tper);
            p.d.add(driver);
            p.d.add((long long)ex.size());
            for (const Example &e : ex) {
                for (int round = 0; round < rounds; round++) {
                    p.use(e);
                }
                for (int want : p.wanted) { /* each part, key or flower in the hand once */
                    p.use(e, want);
                }
                lift(pl);
                snap.fold_restore_all(p.d);
                game().item_pool.init();
            }
        }
    });
}

/* stepping onto the world's step-action items (and off again), <rounds> each */
unsigned long long steps(int part, int parts, size_t per, int rounds)
{
    return with_probe(100 + part, [&](Probe &p, Snapshot &snap) {
        std::vector<int> list = items_with(IF_STEPACTION, per);
        REQUIRE(list.size() > 20);
        for (size_t k = part; k < list.size(); k += parts) {
            for (int round = 0; round < rounds; round++) {
                p.step(list[k]);
            }
            lift(pl);
            snap.fold_restore_all(p.d);
            game().item_pool.init();
        }
    });
}

/* the world's expiring items' timers running out, and looking at the special ones */
unsigned long long expires_and_looks(size_t per, int rounds)
{
    return with_probe(200, [&](Probe &p, Snapshot &snap) {
        std::vector<int> list = items_with(IF_EXPIREPROC, per);
        REQUIRE(list.size() > 1); /* only the blood pentagrams expire */
        for (int in : list) {
            for (int round = 0; round < rounds; round++) {
                p.expire(in);
            }
            snap.fold_restore_all(p.d);
            game().item_pool.init();
        }
        list = items_with(IF_LOOKSPECIAL, per);
        REQUIRE(list.size() > 5);
        for (int in : list) {
            for (int round = 0; round < rounds; round++) {
                p.look(in);
            }
            lift(pl);
            snap.fold_restore_all(p.d);
            game().item_pool.init();
        }
    });
}

/* the items' tick over the whole world, now and then with a player carrying things */
unsigned long long item_ticks(int ticks)
{
    return with_probe(300, [&](Probe &p, Snapshot &snap) {
        for (int t = 0; t < ticks; t++) {
            if (t % 20 == 0) {
                p.carry_some();
            }
            world.globals->ticker++;
            game().item_ticker.tick();
            p.d.add(t);
            if (t % 50 == 49) {
                lift(pl);
                snap.fold_restore_all(p.d);
                game().item_pool.init();
            }
        }
        lift(pl);
        snap.fold_restore_all(p.d);
    });
}

} // namespace

TEST_CASE("characterize: item kinds' use: drivers 1-7")
{
    CHECK(uses(1, 7, 8, 12, 10) == 8152361285802207356ULL);
}

TEST_CASE("characterize: item kinds' use: drivers 8-14")
{
    CHECK(uses(8, 14, 8, 12, 10) == 10778560306471768061ULL);
}

TEST_CASE("characterize: item kinds' use: drivers 15-30")
{
    CHECK(uses(15, 30, 8, 12, 10) == 3873814399539690266ULL);
}

TEST_CASE("characterize: item kinds' use: drivers 31-45")
{
    CHECK(uses(31, 45, 8, 12, 10) == 17396426770389185566ULL);
}

TEST_CASE("characterize: item kinds' use: drivers 46-60")
{
    CHECK(uses(46, 60, 8, 12, 10) == 11353340617233385597ULL);
}

TEST_CASE("characterize: item kinds' use: drivers 61-120")
{
    CHECK(uses(61, 120, 8, 12, 10) == 17437614202391137150ULL);
}

TEST_CASE("characterize: item kinds' step: part 1")
{
    CHECK(steps(0, 2, 12, 12) == 17836571473726705733ULL);
}

TEST_CASE("characterize: item kinds' step: part 2")
{
    CHECK(steps(1, 2, 12, 12) == 8731197512936158159ULL);
}

TEST_CASE("characterize: item kinds' expire and look")
{
    CHECK(expires_and_looks(12, 30) == 9754439561971505404ULL);
}

TEST_CASE("characterize: the items' tick")
{
    CHECK(item_ticks(600) == 10459612326781244223ULL);
}
