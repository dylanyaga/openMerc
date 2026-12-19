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
 * Characterisation test for the NPC brains (driver.cpp's generic AI, the
 * special drivers in stunrun.cpp, cityattack.cpp and npc_malte.cpp, the
 * see-subdrivers of npc_brain.cpp): NPCs of many kinds tick next to a
 * player by day and by night, hear every message type, are given what they
 * want and money, are shouted to with their help code, fight the player and
 * each other; the special NPCs are spawned from their templates and tick in
 * a crowd; unknown special drivers, sub-drivers and messages are logged.
 * Recorded on the code before it moved into classes; see
 * test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include <vector>

#include "core/server.h"
#include "game/characters/character_rules.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/app.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/brains/stunrun_brain.h"
#include "game/npc/brains/generic_brain.h"
#include "game/npc/brains/city_attack_brain.h"
#include "game/npc/brains/malte_brain.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/sights/city_guard_sight.h"

#include "characterize.h"

namespace {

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

/* the speed cycle at its start (an earlier test may have advanced it) */
void cycle_to_zero(void)
{
    while (game().tick_counters.cycle() != 0) {
        game().tick_counters.advance();
    }
    world.globals->load = 0;
    world.globals->load_avg = 0;
}

void light_around(int x, int y, int light)
{
    for (int yy = y - 12; yy <= y + 12; yy++) {
        for (int xx = x - 12; xx <= x + 12; xx++) {
            if (xx >= 0 && yy >= 0 && xx < MAPX && yy < MAPY) {
                world.map[xx + yy * MAPX].light = light;
            }
        }
    }
}

/* a tick for these characters: what the server's tick does for each */
void run_ticks(const std::vector<int> &who, int n)
{
    for (int t = 0; t < n; t++) {
        world.globals->ticker++;
        for (int cn : who) {
            if (world.chars[cn].used != USE_ACTIVE) {
                continue;
            }
            if (world.chars[cn].flags & CF_UPDATE) {
                Character(cn).recompute();
                world.chars[cn].flags &= ~CF_UPDATE;
            }
            if (world.chars[cn].flags & CF_BODY) { /* as the tick: a corpse neither acts nor regenerates */
                continue;
            }
            if (!(world.chars[cn].flags & CF_PLAYER)) {
                world.chars[cn].any.awake = TICKS * 60;
            }
            Character(cn).act();
            Character(cn).regenerate();
        }
    }
}

void fold_all(Digest &d, const std::vector<int> &who, Listener &l)
{
    for (int cn : who) {
        fold_char(d, cn);
    }
    l.fold(d);
}

/* the templates whose data slot is value, in number order */
std::vector<int> templates_with(int slot, int value)
{
    std::vector<int> out;
    for (int t = 1; t < MAXTCHARS; t++) {
        if (world.char_templates[t].used != USE_EMPTY && get_old_slot(world.char_templates[t], 'n', slot) == value) {
            out.push_back(t);
        }
    }
    return out;
}

const int messages[] = {NT_GOTHIT,  NT_GOTMISS, NT_DIDHIT, NT_DIDMISS, NT_DIDKILL, NT_GOTEXP, NT_SEEHIT, NT_SEEMISS,
                        NT_SEEKILL, NT_GIVE,    NT_SEE,    NT_DIED,    NT_SHOUT,   NT_HITME,  NT_NONE,   10};

/* the templates of the swords dedicated to the gods (is_unique) */
std::vector<int> unique_templates(void)
{
    std::vector<int> out;
    struct item saved = world.items[STATS_ITEM1];
    for (int t = 1; t < MAXTITEM; t++) {
        world.items[STATS_ITEM1].temp = t;
        if (is_unique(STATS_ITEM1)) {
            out.push_back(t);
        }
    }
    world.items[STATS_ITEM1] = saved;
    return out;
}

/* the player carries want (0..4) of them: in the hand, the backpack, worn, the depot */
void carry_uniques(Rng &r, int pa, const std::vector<int> &uniques, int want)
{
    struct character &p = world.chars[pa];
    for (int k = 0; k < 4; k++) {
        struct item &it = world.items[STATS_ITEM1 + 1 + k];
        memset(&it, 0, sizeof(it));
        it.used = USE_ACTIVE;
        it.temp = k < want ? uniques[r.next((int)uniques.size())] : 1;
        it.carried = pa;
        snprintf(it.name, sizeof(it.name), "Sword %d", k);
    }
    p.item[39] = STATS_ITEM1 + 1;
    p.item[38] = STATS_ITEM1 + 2;
    p.citem = r.next(2) ? STATS_ITEM1 + 3 : 0;
    p.depot[61] = r.next(2) ? STATS_ITEM1 + 4 : 0;
}

void drop_uniques(int pa)
{
    struct character &p = world.chars[pa];
    p.citem = 0;
    p.item[39] = p.item[38] = 0;
    p.depot[61] = 0;
}

/* one NPC next to the player: ticks, messages, gifts, a fight */
void exercise(Digest &d, Rng &r, int npc, int pa, int other, Listener &l, const std::vector<int> &uniques)
{
    struct character &n = world.chars[npc];
    if (n.used != USE_ACTIVE || (n.flags & (CF_PLAYER | CF_BODY))) {
        return;
    }
    std::vector<int> both = {npc, pa};

    lift(pa);
    stand(pa, n.x + 2 + r.next(3), n.y + r.next(3) - 1);
    light_around(n.x, n.y, r.next(4) ? 200 : r.range(0, 20));
    world.globals->dlight = r.next(2) ? 255 : r.range(0, 40);
    world.chars[pa].a_hp = world.chars[pa].hp[ST_TOTAL] * 1000;

    /* what it says, made visible: most NPCs have no texts */
    if (r.next(4)) {
        for (int k = 0; k < 10; k++) {
            if (!npc_text(n, k)[0]) {
                snprintf(npc_text(n, k), 160, "Text %d to %%s.", k);
            }
        }
    }
    bool warns = n.npc.special_sub == NSS_UNIQUEWARN;
    if (warns || r.next(2)) { /* talks to whoever comes: the player hasn't been greeted yet */
        n.npc_state.talked_to[0] = other;
        for (int k = 1; k < 4; k++) {
            n.npc_state.talked_to[k] = 0;
        }
    }
    n.flags = (n.flags & ~CF_SHUTUP) | (r.next(8) == 0 ? CF_SHUTUP : 0);
    if (r.next(3) == 0) { /* a kill list, maybe with the player on it */
        for (int k = CHD_ENEMY1ST; k <= CHD_ENEMYZZZ; k++) {
            n.npc_state.enemies[k - CHD_ENEMY1ST] = r.next(3) ? 0 : r.range(1, MAXCHARS - 1) | (r.range(0, 3) << 16);
        }
        if (r.next(2)) {
            n.npc_state.enemies[r.next(12)] = pa | (Character(pa).identity() << 16);
        }
    }

    if (r.next(3) == 0) { /* shouts for help when hurt */
        n.npc.shout_code = r.range(1, 3);
        n.npc_state.shout_time = 0;
    }
    if (r.next(3) == 0) {
        n.a_hp = n.hp[ST_TOTAL] * r.range(200, 1000);
    }
    if (warns || r.next(2)) {
        carry_uniques(r, pa, uniques, warns ? 1 + r.next(3) : r.next(4));
        n.npc_state.greet_time2 = 0;
    }

    /* the player walks about near it */
    world.chars[pa].goto_x = n.x + r.range(-5, 5);
    world.chars[pa].goto_y = n.y + r.range(-5, 5);
    run_ticks(both, 30 + r.next(30));
    world.chars[pa].goto_x = 0;
    fold_all(d, both, l);

    for (int type : messages) {
        int dat1 = r.next(6) ? pa : other;
        int dat2 = type == NT_SHOUT && r.next(2) ? (int)n.npc.help_code : r.range(0, 40);
        if (type == NT_SEEHIT || type == NT_SEEMISS || type == NT_SEEKILL) {
            dat2 = r.next(2) ? npc : pa;
        }
        Character(npc).notify(type, dat1, dat2, r.next(2) ? n.x : 0, r.next(2) ? n.y : 0);
        d.add(type);
        fold_all(d, both, l);
        run_ticks(both, r.next(4));
        fold_all(d, both, l);
    }
    drop_uniques(pa);

    /* what it wants, something else, money */
    for (int k = 0; k < 3; k++) {
        if (world.chars[pa].citem) {
            break;
        }
        int temp = k == 0 ? (int)n.npc.want_item : k == 1 ? 1 + r.next(200) : 0;
        if (k < 2 && (temp <= 0 || temp >= MAXTITEM || world.item_templates[temp].used == USE_EMPTY)) {
            continue;
        }
        if (k == 2) {
            world.chars[pa].citem = 0x80000000 | (unsigned)r.range(1, 5000);
        } else {
            Item it = Item::create(temp);
            if (!it) {
                continue;
            }
            world.chars[pa].citem = it.nr();
            world.items[it.nr()].carried = pa;
        }
        move_next_to(pa, npc);
        Character(pa).give_held_to(Character(npc));
        d.add(world.chars[pa].citem);
        world.chars[pa].citem = 0;
        fold_all(d, both, l);
        run_ticks(both, 5 + r.next(10));
        fold_all(d, both, l);
    }

    /* a fight */
    if (r.next(3) && n.used == USE_ACTIVE) {
        world.chars[pa].attack_cn = npc;
        world.chars[pa].a_hp = world.chars[pa].hp[ST_TOTAL] * 1000;
        run_ticks(both, 40 + r.next(40));
        world.chars[pa].attack_cn = 0;
        fold_all(d, both, l);
        /* both calm down; the player comes back into sight */
        n.attack_cn = 0;
        lift(pa);
        stand(pa, n.x + r.range(4, 9), n.y + r.range(-3, 3));
        world.chars[pa].goto_x = n.x + 1;
        world.chars[pa].goto_y = n.y;
        run_ticks(both, 20 + r.next(20));
        world.chars[pa].goto_x = 0;
        world.chars[pa].attack_cn = 0;
        fold_all(d, both, l);
    }

    /* the gods' view of its kill list (#enemy) */
    if (Npc enemy_of = Character(npc).as_npc()) { /* a dead NPC has no enemy list to ask about */
        d.add(enemy_of.has_enemy(Character(pa)));
        d.add(enemy_of.tell_enemies(Character(pa)));
        if (r.next(2)) {
            d.add(enemy_of.remove_enemy(pa));
            d.add(enemy_of.has_enemy(Character(pa)));
        }
    }
    fold_all(d, both, l);
    world.chars[pa].a_hp = world.chars[pa].hp[ST_TOTAL] * 1000;
}

/* npc among others of its group (some hurt), the player fighting one of
   them, close to npc or farther away */
void group_scene(Digest &d, Rng &r, int npc, int pa, Listener &l)
{
    int group = world.chars[npc].any.group;
    std::vector<int> scene = {npc, pa};
    for (int cn = 1; cn < MAXCHARS && scene.size() < 6; cn++) {
        if (cn != npc && world.chars[cn].used == USE_ACTIVE && is_npc(cn) && world.chars[cn].any.group == group &&
            !world.chars[cn].npc.special) {
            scene.push_back(cn);
        }
    }
    if (scene.size() < 3) {
        return;
    }
    int x = world.chars[npc].x, y = world.chars[npc].y;
    light_around(x, y, 200);
    for (int round = 0; round < 4; round++) {
        for (size_t k = 2; k < scene.size(); k++) {
            struct character &c = world.chars[scene[k]];
            if (c.used != USE_ACTIVE || (c.flags & CF_BODY)) {
                continue;
            }
            lift(scene[k]);
            stand(scene[k], x + r.range(-4, 4), y + r.range(-4, 4));
            c.a_hp = c.hp[ST_TOTAL] * r.range(150, 1000);
        }
        int victim = scene[2 + r.next((int)scene.size() - 2)];
        lift(pa);
        stand(pa, x + (round & 1 ? 1 : r.range(3, 7)), y);
        world.chars[pa].a_hp = world.chars[pa].hp[ST_TOTAL] * 1000;
        world.chars[pa].attack_cn = world.chars[victim].used == USE_ACTIVE ? victim : 0;
        if (round == 3) {
            world.chars[pa].attack_cn = npc;
        }
        run_ticks(scene, 60 + r.next(40));
        world.chars[pa].attack_cn = 0;
        fold_all(d, scene, l);
    }
}

} // namespace

TEST_CASE("characterize: generic NPCs: ticks, messages, gifts, shouts and fights")
{
    OpenWorld w;
    srandom(17);
    game().item_pool.init();
    game().pathfinder.init();
    ensure_see_map();
    cycle_to_zero();
    Digest d;
    Rng r(0x4e9c);

    const int litan = 1344, dorun = 1;
    std::vector<int> npcs = chars_where(is_npc, 2000);
    REQUIRE(npcs.size() > 300);

    std::vector<int> uniques = unique_templates();
    REQUIRE(uniques.size() > 10);
    capture_stderr([&] {
        Listener l(MAXPLAYER - 1);
        l.attach(litan);
        for (size_t i = 0; i < npcs.size(); i += npcs.size() / 90) {
            exercise(d, r, npcs[i], litan, dorun, l, uniques);
        }
    });
    CHECK(d.h == 8135908046584880288ULL);
}

TEST_CASE("characterize: the special NPC brains and see-subdrivers, alone and in a crowd")
{
    OpenWorld w;
    srandom(23);
    game().item_pool.init();
    game().pathfinder.init();
    ensure_see_map();
    cycle_to_zero();
    Digest d;
    Rng r(0x5ec1);

    const int litan = 1344, dorun = 1;
    std::vector<int> temps;
    for (int sp : {NSP_STUNRUN, NSP_CITYATTACK, NSP_MALTE}) {
        for (int t : templates_with(NPD_SPECIAL, sp)) {
            temps.push_back(t);
        }
    }
    for (int sub : {NSS_OUTPOSTGUARD, NSS_SHIVA, NSS_CITYGUARD, NSS_FLAME, NSS_UNIQUEWARN}) {
        for (int t : templates_with(NPD_SPECIALSUB, sub)) {
            temps.push_back(t);
        }
    }
    REQUIRE(temps.size() >= 15);

    std::vector<int> uniques = unique_templates();
    REQUIRE(uniques.size() > 10);
    capture_stderr([&] {
        Listener l(MAXPLAYER - 1);
        l.attach(litan);
        std::vector<int> spawned;
        for (int t : temps) {
            int copies = world.char_templates[t].npc.special_sub == NSS_UNIQUEWARN ? 5 : 2;
            for (int k = 0; k < copies; k++) {
                Npc npc = Npc::spawn(t, 0);
                if (!npc) {
                    continue;
                }
                spawned.push_back(npc.nr());
                d.add(t);
                exercise(d, r, npc.nr(), litan, dorun, l, uniques);
            }
        }
        REQUIRE(spawned.size() >= 20);

        /* the special brains among their own group */
        for (int cn : spawned) {
            if (world.chars[cn].used == USE_ACTIVE && !(world.chars[cn].flags & CF_BODY) &&
                world.chars[cn].npc.special) {
                d.add(cn);
                group_scene(d, r, cn, litan, l);
            }
        }

        /* ghost companions, talkative or not, with their master near */
        for (int k = 0; k < 4; k++) {
            Character gc = Character::create(CT_COMPANION, 0);
            REQUIRE(gc);
            lift(litan);
            stand(litan, 300 + 20 * k, 300);
            stand(gc.nr(), 302 + 20 * k, 300);
            gc->npc_state.master = litan;
            gc->npc.talkative = k & 1 ? -10 : -11;
            gc->npc_state.no_see_master_time = world.globals->ticker + TICKS * 60;
            exercise(d, r, gc.nr(), litan, dorun, l, uniques);
            spawned.push_back(gc.nr());
        }

        /* the crowd: all of them near one spot with both players, and the guards they meet */
        int m0 = 0;
        for (int m = 100 * MAPX; m < (MAPY - 100) * MAPX && !m0; m++) {
            if (m % MAPX >= 100 && m % MAPX < MAPX - 100 && free_tile(m) && !(world.map[m].flags & MF_INDOORS)) {
                m0 = m;
            }
        }
        REQUIRE(m0);
        int x0 = m0 % MAPX, y0 = m0 / MAPX;
        light_around(x0, y0, 200);
        std::vector<int> crowd = {litan, dorun};
        for (int cn : spawned) {
            if (world.chars[cn].used == USE_ACTIVE && !(world.chars[cn].flags & CF_BODY)) {
                lift(cn);
                stand(cn, x0 + r.range(-8, 8), y0 + r.range(-8, 8));
                crowd.push_back(cn);
            }
        }
        lift(litan);
        stand(litan, x0, y0);
        lift(dorun);
        stand(dorun, x0 + 1, y0);
        for (int round = 0; round < 8; round++) {
            world.globals->dlight = round & 1 ? 255 : 0;
            world.chars[litan].a_hp = world.chars[litan].hp[ST_TOTAL] * 1000;
            world.chars[dorun].a_hp = world.chars[dorun].hp[ST_TOTAL] * 1000;
            run_ticks(crowd, 60);
            fold_all(d, crowd, l);
        }
    });
    CHECK(d.h == 3604564982469963276ULL);
}

TEST_CASE("characterize: unknown special drivers, sub-drivers and messages are logged")
{
    OpenWorld w;
    srandom(29);
    game().item_pool.init();
    game().pathfinder.init();
    ensure_see_map();
    cycle_to_zero();
    Digest d;

    const int litan = 1344;
    std::vector<int> npcs = chars_where(is_npc, 40);
    REQUIRE(npcs.size() >= 40);
    TempDir dir;
    {
        LogTo log(dir.path / "npc.log");
        capture_stderr([&] {
            Listener l(MAXPLAYER - 1);
            l.attach(litan);
            for (int k = 0; k < 6; k++) {
                int npc = npcs[5 + 6 * k];
                std::vector<int> both = {npc, litan};
                lift(litan);
                stand(litan, world.chars[npc].x + 1, world.chars[npc].y);
                light_around(world.chars[npc].x, world.chars[npc].y, 200);
                if (k < 3) {
                    world.chars[npc].npc.special = k == 0 ? 4 : k == 1 ? 99 : -1;
                } else {
                    world.chars[npc].npc.special_sub = k == 3 ? 6 : k == 4 ? 77 : -2;
                }
                run_ticks(both, 20);
                for (int type : messages) {
                    Character(npc).notify(type, litan, 3, 0, 0);
                }
                run_ticks(both, 20);
                fold_all(d, both, l);
            }
        });
    }
    std::string text = read_file(dir.path / "npc.log");
    int unknown_special = 0, unknown_msg = 0;
    for (size_t p = 0; (p = text.find("unknown special driver", p)) != std::string::npos; p++) {
        unknown_special++;
    }
    for (size_t p = 0; (p = text.find("Unknown NPC message", p)) != std::string::npos; p++) {
        unknown_msg++;
    }
    d.add(unknown_special);
    d.add(unknown_msg);
    CHECK(unknown_special == 224);
    CHECK(unknown_msg == 6);
    CHECK(d.h == 18000446580743608500ULL);
}

/* ---- the brains branch by branch: each probe sets up one branch's state
   (the earlier branches off, the later ones sometimes on too), calls the
   brain and folds what changed ---- */

namespace {

const int npc_spells[] = {SK_HEAL,  SK_BLESS, SK_PROTECT, SK_MSHIELD, SK_ENHANCE,
                          SK_LIGHT, SK_BLAST, SK_STUN,    SK_CURSE,   SK_GHOST};
const int placements[] = {PL_HEAD,   PL_NECK,   PL_BODY,  PL_ARMS, PL_BELT, PL_LEGS,   PL_FEET,
                          PL_WEAPON, PL_SHIELD, PL_CLOAK, PL_RING, 0,       PL_TWOHAND};

/* a made-up item in a free slot of the item pool */
int new_item(Rng &r, int temp, unsigned long long flags)
{
    int in = Item::create(IT_REDFLOWER).nr();
    REQUIRE(in);
    craft_item(in, r, temp, flags);
    return in;
}

/* a free tile within dist of (x, y), or 0 */
int free_near(Rng &r, int x, int y, int dist)
{
    for (int k = 0; k < 40; k++) {
        int xx = x + r.range(-dist, dist), yy = y + r.range(-dist, dist);
        if (xx < 2 || yy < 2 || xx >= MAPX - 2 || yy >= MAPY - 2) {
            continue;
        }
        if (free_tile(xx + yy * MAPX)) {
            return xx + yy * MAPX;
        }
    }
    return 0;
}

/* item in on tile m (m != 0) */
void put_item(int in, int m)
{
    world.map[m].it = in;
    world.items[in].x = m % MAPX;
    world.items[in].y = m / MAPX;
    world.items[in].carried = 0;
}

void fold_item(Digest &d, unsigned int in)
{
    if (in && in < MAXITEM) {
        fold_bytes(d, &world.items[in], sizeof(world.items[in]));
    } else {
        d.add(in);
    }
}

/* the characters, what they hold, the tiles around (x, y), the effects, what the listener heard */
void fold_probe(Digest &d, const std::vector<int> &who, int x, int y, Listener &l)
{
    for (int cn : who) {
        fold_char(d, cn);
        fold_item(d, world.chars[cn].citem);
        for (int n = 0; n < 40; n++) {
            fold_item(d, world.chars[cn].item[n]);
        }
        for (int n = 0; n < 20; n++) {
            fold_item(d, world.chars[cn].worn[n]);
            fold_item(d, world.chars[cn].spell[n]);
        }
    }
    for (int yy = max(y - 9, 0); yy <= min(y + 9, MAPY - 1); yy++) {
        for (int xx = max(x - 9, 0); xx <= min(x + 9, MAPX - 1); xx++) {
            fold_bytes(d, &world.map[xx + yy * MAPX], sizeof(struct map));
            fold_item(d, world.map[xx + yy * MAPX].it);
        }
    }
    for (int n = 1; n < MAXEFFECT; n++) {
        if (world.effects[n].used) {
            d.add(n);
            fold_bytes(d, &world.effects[n], sizeof(struct effect));
        }
    }
    l.fold(d);
}

/* everything the generic brain looks at, switched off */
void calm(int cn)
{
    struct character &c = world.chars[cn];
    for (int slot : {(int)NPD_INVISATTACK, (int)NPD_DIEAT, (int)NPD_GARBAGE, (int)NPD_JOBPRIO, (int)NPD_MAKELIGHT,
                     (int)CHD_MASTER, (int)NPD_FRIENDHURT, (int)NPD_FOLLOW, (int)NPD_DAYLIGHT, (int)NPD_SPECIALSUB,
                     (int)NPD_SHOUTTIME, (int)NPD_SHOUTPOS, (int)NPD_ENEMYPOSTIME, (int)NPD_PATROL1ST,
                     (int)NPD_RANDWALK, (int)NPD_RESTPOS, (int)CHD_QUEUEDSPELLS, (int)NPD_FRUST}) {
        set_old_slot(c, 'n', slot, 0);
    }
    for (int n = 0; n < DOORS_TO_CLOSE; n++) {
        c.npc.doors_to_close[n] = 0;
    }
    for (int n = 0; n < LIGHTS_TO_KEEP; n++) {
        c.npc.lights_to_keep[n] = 0;
    }
    c.npc_state.greet_time = world.globals->ticker;
    c.attack_cn = 0;
    c.goto_x = c.goto_y = 0;
    c.misc_action = DR_IDLE;
    c.use_nr = c.skill_nr = 0;
    c.citem = 0;
    c.item[38] = c.item[39] = 0;
    c.flags &= ~(CF_NOMAGIC | CF_STONED | CF_ISLOOTING | CF_BODY);
    c.hp[ST_TOTAL] = max((int)c.hp[ST_TOTAL], 40);
    c.end[ST_TOTAL] = max((int)c.end[ST_TOTAL], 40);
    c.a_hp = c.hp[ST_TOTAL] * 1000;
    c.a_end = c.end[ST_TOTAL] * 1000;
    c.a_mana = 0;
    c.alignment = 10;
    c.last_action = 0;
    c.stunned = 0;
    for (int sp : npc_spells) {
        c.skill[sp][0] = 0;
    }
    c.skill[SK_MEDIT][0] = 0;
    for (int n = 0; n < 20; n++) {
        c.spell[n] = 0;
    }
    world.globals->flags &= ~GF_LOOTING;
}

/* spells known and active, mana */
void give_magic(Rng &r, int cn, bool strong)
{
    struct character &c = world.chars[cn];
    for (int sp : npc_spells) {
        c.skill[sp][0] = (strong || r.next(2)) && r.next(5) ? r.range(1, 120) : 0;
        c.skill[sp][ST_TOTAL] = r.range(0, 150);
    }
    c.skill[SK_MEDIT][0] = r.next(3) ? r.range(1, 50) : 0;
    c.mana[ST_TOTAL] = r.range(20, 120);
    switch (r.next(5)) {
    case 0:
        c.a_mana = r.next(2) ? 75000 + r.range(0, 1) : 74000 + r.range(0, 2000);
        break;
    case 1:
        c.a_mana = c.mana[ST_TOTAL] * r.range(800, 1000);
        break;
    case 2:
        c.a_mana = r.range(0, 30000);
        break;
    default:
        c.a_mana = r.range(0, 200000);
        break;
    }
    c.flags = (c.flags & ~CF_NOMAGIC) | (r.next(10) == 0 ? CF_NOMAGIC : 0);
}

/* the target's side of a spell: resistance, immunity, armour, spells on it */
void give_defense(Rng &r, int co)
{
    struct character &c = world.chars[co];
    c.skill[SK_RESIST][ST_TOTAL] = r.range(0, 150);
    c.skill[SK_IMMUN][ST_TOTAL] = r.range(0, 150);
    for (int sp : npc_spells) {
        c.skill[sp][ST_TOTAL] = r.range(0, 150);
    }
    c.armor = r.range(0, 80);
    c.flags = (c.flags & ~CF_STONED) | (r.next(10) == 0 ? CF_STONED : 0);
    c.any.queued_spells = r.next(3) ? 0 : r.next(512);
    for (int k = r.next(4); k > 0; k--) {
        int in = new_item(r, r.next(8) ? npc_spells[r.next(10)] : 254, 0);
        world.items[in].power = r.range(0, 200);
        world.items[in].duration = r.range(1, 1000);
        world.items[in].active = r.next(4) ? r.range(0, 1000) : world.items[in].duration / 2 + r.range(0, 1);
        world.items[in].carried = co;
        c.spell[r.next(20)] = in;
    }
}

/* something to wear: placement, requirements, value */
int wearable(Rng &r, int carrier)
{
    int in = new_item(r, r.range(1, 3000), r.next(2) ? IF_DONATE : 0);
    struct item &it = world.items[in];
    it.placement = placements[r.next((int)(sizeof(placements) / sizeof(placements[0])))] |
                   (r.next(4) == 0 ? placements[r.next(11)] : 0);
    bool demanding = r.next(3) == 0;
    for (int m = 0; m < 5; m++) {
        it.attrib[m][2] = demanding && r.next(3) == 0 ? r.range(1, 60) : 0;
    }
    for (int k = demanding ? r.next(3) : 0; k > 0; k--) {
        it.skill[r.next(50)][2] = r.range(1, 60);
    }
    it.hp[2] = demanding && r.next(3) == 0 ? r.range(1, 200) : 0;
    it.end[2] = demanding && r.next(3) == 0 ? r.range(1, 200) : 0;
    it.mana[2] = demanding && r.next(3) == 0 ? r.range(1, 200) : 0;
    it.value = r.range(0, 5000);
    it.damage_state = r.next(4) ? 0 : r.range(1, 4);
    it.carried = carrier;
    return in;
}

/* a helper character (another NPC) standing at distance dist from cn */
int helper_near(Rng &r, const std::vector<int> &pool, int cn, int dist)
{
    for (int k = 0; k < 20; k++) {
        int co = pool[r.next((int)pool.size())];
        if (co != cn && world.chars[co].used == USE_ACTIVE && !(world.chars[co].flags & (CF_BODY | CF_PLAYER))) {
            lift(co);
            stand(co, world.chars[cn].x + dist, world.chars[cn].y + r.range(-1, 1));
            world.chars[co].attack_cn = 0;
            world.chars[co].goto_x = 0;
            world.chars[co].misc_action = DR_IDLE;
            world.chars[co].hp[ST_TOTAL] = max((int)world.chars[co].hp[ST_TOTAL], 40);
            world.chars[co].a_hp = world.chars[co].hp[ST_TOTAL] * r.range(300, 1000);
            return co;
        }
    }
    return 0;
}

void set_high_stage(Rng &r, int stage, int cn, int co, int cc, int daylight_temp)
{
    struct character &c = world.chars[cn];
    int ticker = world.globals->ticker;
    switch (stage) {
    case 0: /* panic expiry, self-destruct */
        c.npc_state.invisible_attack = r.next(3) == 0 ? 0 : r.next(2) ? ticker : ticker + r.range(-5, 5);
        switch (r.next(4)) {
        case 0:
            c.npc.die_at = ticker - r.range(1, 50);
            break;
        case 1:
            c.npc.die_at = r.range(1, TICKS * 60 * 15 - 1);
            break;
        case 2:
            c.npc.die_at = ticker + r.range(1, 50);
            break;
        default:
            break;
        }
        break;
    case 1: /* heal ourselves */
        give_magic(r, cn, true);
        c.a_hp = c.hp[ST_TOTAL] * (r.next(3) ? r.range(100, 700) : 600);
        break;
    case 2: /* garbage in the hand and in the last backpack slot */
        c.npc.garbage = r.range(1, 3);
        for (int k = 0; k < 2; k++) {
            if (r.next(3)) {
                int in = new_item(r, r.range(1, 3000),
                                  (r.next(2) ? IF_SHOPDESTROY : 0) | (r.next(3) ? IF_DONATE : 0) | IF_TAKE);
                world.items[in].damage_state = r.next(3) ? 0 : r.range(1, 4);
                world.items[in].current_damage = r.range(0, 1000);
                world.items[in].current_age[0] = r.range(0, 1000);
                world.items[in].carried = cn;
                if (k == 0) {
                    c.citem = in;
                } else {
                    c.item[39] = in;
                }
            }
        }
        break;
    case 3: /* spells on ourselves when mana is high */
        give_magic(r, cn, true);
        if (r.next(2)) {
            c.a_mana = max(c.a_mana, c.mana[ST_TOTAL] * 851);
        }
        break;
    case 4: /* endurance and mode */
        c.npc_state.job_priority = r.range(0, 3);
        c.a_end = r.next(2) ? r.range(9000, 11000) : r.range(0, 40000);
        c.mode = r.range(0, 2);
        break;
    case 5: /* make light in the dark */
        give_magic(r, cn, r.next(2));
        c.npc.make_light = r.range(0, 3);
        c.npc_state.job_priority = r.range(0, 2);
        light_around(c.x, c.y, r.next(2) ? r.range(15, 25) : r.range(0, 200));
        world.globals->dlight = r.next(2) ? r.range(0, 30) : 255;
        break;
    case 6: /* our master is hurt */
        give_magic(r, cn, true);
        if (co) {
            c.npc_state.master = co;
            world.chars[co].a_hp = world.chars[co].hp[ST_TOTAL] * (r.next(3) ? r.range(100, 800) : 600);
            give_defense(r, co);
        }
        break;
    case 7: /* a friend is under attack */
        give_magic(r, cn, true);
        if (r.next(2)) {
            c.a_mana = r.range(100000, 300000);
        }
        if (co) {
            c.npc_state.friend_hurt = co;
            world.chars[co].attack_cn = r.next(4) ? cc : 0;
            world.chars[co].a_hp = world.chars[co].hp[ST_TOTAL] * (r.next(3)   ? r.range(300, 900)
                                                                   : r.next(2) ? 600
                                                                               : 650);
            world.chars[co].a_mana = r.range(0, 100000);
            for (int sp : {SK_PROTECT, SK_ENHANCE, SK_BLESS}) {
                world.chars[co].skill[sp][0] = r.next(2) ? r.range(1, 100) : 0;
            }
            give_defense(r, co);
            for (int sp : {SK_PROTECT, SK_ENHANCE, SK_BLESS}) { /* the friend's spell as strong as ours */
                if (r.next(3) == 0) {
                    world.chars[co].skill[sp][ST_TOTAL] = c.skill[sp][ST_TOTAL];
                }
            }
            if (cc && r.next(2)) {
                Character(cn).as_npc().make_enemy(Character(cc), 1);
            }
            if (cc) {
                give_defense(r, cc);
            }
        }
        break;
    case 8: /* fighting: potions and fight magic */
        give_magic(r, cn, true);
        c.attack_cn = r.next(5) ? cc : 0;
        if (!c.attack_cn || r.next(4) == 0) {
            c.npc_state.invisible_attack = ticker + r.range(1, 100);
        }
        for (int k = r.next(3); k > 0; k--) {
            Item pot = Item::create(r.next(2) ? IT_GREENLINGESSENCE : IT_RATLINGESSENCE);
            if (pot) {
                pot->carried = cn;
                c.item[r.next(38)] = pot.nr();
            }
        }
        c.npc_state.stun_time = ticker + r.range(-50, 50);
        c.npc_state.ghost_time = ticker - r.range(0, TICKS * 20);
        c.weapon = r.range(0, 80);
        c.a_hp = c.hp[ST_TOTAL] * (r.next(4) ? r.range(300, 1000) : 600);
        if (cc) {
            give_defense(r, cc);
        }
        break;
    case 9: /* panic: walk somewhere */
        c.npc_state.invisible_attack = ticker + r.range(1, 100);
        c.goto_x = r.next(3) ? 0 : c.x + 1;
        c.goto_y = c.y;
        break;
    case 10: /* follow someone */
        if (co) {
            if (r.next(2)) { /* where abs(x - master's y) can be small */
                lift(cn);
                stand(cn, 400, 400 + r.range(0, 3));
                lift(co);
                stand(co, c.x + r.range(-2, 2), c.y + r.range(-4, 4));
            }
            c.npc_state.follow_target = co;
            c.attack_cn = r.next(6) ? 0 : cc;
        }
        break;
    case 11: /* lights by daylight */
    case 12: /* garbage on the ground, graves to put flowers on */
        if (stage == 11) {
            c.npc.daylight = daylight_temp;
        } else {
            c.npc.garbage = r.range(1, 2);
        }
        if (r.next(4) == 0) {
            c.misc_action = r.next(2) ? DR_USE : DR_PICKUP;
        }
        world.globals->dlight = r.next(3) == 0 ? r.range(195, 205) : r.next(2) ? 255 : r.range(0, 100);
        light_around(c.x, c.y, r.next(5) ? 200 : 0);
        if (r.next(4) == 0) {
            world.map[c.x + c.y * MAPX].flags ^= MF_INDOORS;
        }
        for (int k = r.range(1, 4); k > 0; k--) {
            int m = free_near(r, c.x, c.y, r.next(3) ? 4 : 9);
            if (!m) {
                continue;
            }
            int kind = r.next(4);
            int in = new_item(r,
                              kind == 0   ? daylight_temp
                              : kind == 1 ? IT_REDFLOWER
                                          : r.range(1, 3000),
                              r.next(4) ? IF_TAKE : 0);
            if (kind == 3 || r.next(5) == 0) {
                world.items[in].driver = IDR_TOMB;
            }
            put_item(in, m);
            if (r.next(4) == 0) {
                world.map[m].flags ^= MF_INDOORS;
            }
            if (r.next(4) == 0 && free_tile(m + 1) && cc) { /* the tile right of a grave taken */
                lift(cc);
                stand_on(cc, m + 1);
            }
        }
        break;
    }
}

/* the groups the Shiva probe changed, to put back */
std::vector<std::pair<int, int>> shiva_saved;

/* low priority: frustration, graves, shouts, the enemy's last position, rest,
   doors, lights, patrol, random walk, resting position, greetings, Shiva */
void set_low_stage(Rng &r, int stage, int cn, int co, int body, const std::vector<int> &pool)
{
    struct character &c = world.chars[cn];
    int ticker = world.globals->ticker;
    switch (stage) {
    case 0: /* grave looting */
        c.alignment = -r.range(1, 100);
        if (r.next(5)) {
            world.globals->flags |= GF_LOOTING;
        }
        if (r.next(3)) {
            c.flags |= CF_ISLOOTING;
        } else {
            world.globals->ticker = (ticker & ~15) | ((cn + (r.next(4) == 0)) & 15); /* our turn, or not */
        }
        for (int n = 0; n < 20; n++) {
            c.worn[n] = r.next(3) ? 0 : wearable(r, cn);
        }
        for (int m = 0; m < 5; m++) {
            c.attrib[m][0] = r.range(0, 80);
        }
        for (int s = 0; s < 50; s++) {
            c.skill[s][0] = r.next(3) ? r.range(0, 80) : c.skill[s][0];
        }
        c.hp[0] = r.range(0, 250);
        c.end[0] = r.range(0, 250);
        c.mana[0] = r.range(0, 250);
        if (r.next(4) == 0) { /* a full backpack */
            for (int n = 0; n < 40; n++) {
                if (!c.item[n]) {
                    c.item[n] = new_item(r, r.range(1, 3000), 0);
                    world.items[c.item[n]].carried = cn;
                }
            }
        }
        c.item[38] = r.next(5) == 0 ? new_item(r, 1, 0) : (c.item[38] && r.next(2) ? c.item[38] : 0);
        if (r.next(5) == 0) {
            c.citem = new_item(r, r.range(1, 3000), 0);
            world.items[c.citem].carried = cn;
        }
        if (body) {
            struct character &b = world.chars[body];
            for (int n = 0; n < 20; n++) {
                b.worn[n] = r.next(2) ? 0 : wearable(r, body);
            }
            for (int n = 0; n < 40; n++) {
                int kind = r.next(8);
                b.item[n] = kind == 0   ? wearable(r, body)
                            : kind == 1 ? Item::create(r.next(2) ? IT_GREENLINGESSENCE : IT_RATLINGESSENCE).nr()
                                        : 0;
            }
            b.gold = r.next(2) ? r.range(1, 100000) : 0;
            int dirs[][3] = {{1, 0, DX_RIGHT}, {-1, 0, DX_LEFT}, {0, -1, DX_UP}, {0, 1, DX_DOWN}};
            int k = r.next(4);
            int m = r.next(3) ? c.x + dirs[k][0] + (c.y + dirs[k][1]) * MAPX : free_near(r, c.x, c.y, 6);
            if (m && !world.map[m].it && !world.map[m].ch && !(world.map[m].flags & MF_MOVEBLOCK)) {
                int in = new_item(r, IT_TOMBSTONE, 0);
                world.items[in].driver = IDR_TOMB;
                world.items[in].data[IDD_TOMB_BODY] = body;
                put_item(in, m);
                c.dir = r.next(3) ? dirs[k][2] : r.range(1, 8);
                if (r.next(5) == 0) {
                    memmove(c.npc_state.graves_seen + 1, c.npc_state.graves_seen,
                            sizeof(c.npc_state.graves_seen) - sizeof(int));
                    c.npc_state.graves_seen[0] = in;
                }
            }
            light_around(c.x, c.y, 200);
        }
        break;
    case 1: /* someone shouted for help */
        c.npc_state.shout_time = r.next(5) ? ticker - (r.next(3) ? r.range(0, TICKS * 130) : TICKS * 120) : 0;
        c.npc_state.shout_pos = r.next(4) ? c.x + r.range(-10, 10) + (c.y + r.range(-10, 10)) * MAPX : 0;
        break;
    case 2: /* the enemy's last known position */
        c.npc_state.enemy_pos_time = r.next(5) ? ticker - r.range(0, TICKS * 35) : 0;
        c.npc_state.enemy_pos = c.x + r.range(-10, 10) + (c.y + r.range(-10, 10)) * MAPX;
        c.npc_state.frustration = r.range(0, 25);
        break;
    case 3: /* hurt: rest */
        c.a_hp = c.hp[ST_TOTAL] * r.range(500, 1000);
        break;
    case 4: /* doors to close */
    case 5: /* lights to keep burning */
        for (int n = 0; n < 4; n++) {
            int m = r.next(3) ? free_near(r, c.x, c.y, 8) : 0;
            if (stage == 5 && r.next(8) == 0) {
                m = MAPX * MAPY + r.range(0, 5);
            }
            (stage == 4 ? c.npc.doors_to_close : c.npc.lights_to_keep)[n] = m;
            if (m && m < MAPX * MAPY && r.next(4)) {
                int in = new_item(r, r.range(1, 3000), 0);
                world.items[in].active = r.next(2) ? r.range(1, 100) : 0;
                put_item(in, m);
            }
            if (m && m < MAPX * MAPY && stage == 4 && co && r.next(4) == 0) {
                static const int around[] = {0, 1, -1, MAPX, -MAPX};
                int a = m + around[r.next(5)];
                if (!world.map[a].ch && !(world.map[a].flags & MF_MOVEBLOCK)) {
                    lift(co);
                    stand_on(co, a);
                    if (r.next(2)) {
                        world.map[a].to_ch = world.map[a].ch;
                        world.map[a].ch = 0;
                    }
                }
            }
        }
        break;
    case 6: /* patrol */
        for (int n = NPD_PATROL1ST; n <= NPD_PATROLLAST; n++) {
            c.npc.patrol_stops[n - NPD_PATROL1ST] =
                    n == NPD_PATROL1ST || r.next(3) ? c.x + r.range(-8, 8) + (c.y + r.range(-8, 8)) * MAPX : 0;
        }
        c.npc_state.next_stop = r.range(-2, 10);
        c.npc.rest_time = ticker + r.range(-20, 20);
        c.npc.patrol_rest = r.next(2) ? 0 : r.range(1, 100);
        c.npc_state.frustration = r.range(0, 25);
        if (r.next(3) == 0) { /* standing near the next stop */
            int n = c.npc_state.next_stop >= 0 && c.npc_state.next_stop < PATROL_STOPS ? c.npc_state.next_stop : 0;
            c.npc.patrol_stops[n] = c.x + r.range(-3, 3) + (c.y + r.range(-2, 2)) * MAPX;
        }
        break;
    case 7: /* random walk */
        c.npc.random_walk = r.range(1, 4);
        c.npc_state.elapsed = r.range(-1, 2);
        c.npc.random_walk_distance = r.next(2) ? 0 : r.range(1, 6);
        c.npc.rest_pos = r.next(3) ? c.x + r.range(-12, 12) + (c.y + r.range(-12, 12)) * MAPX : 0;
        if (r.next(4) == 0) { /* the way back blocked */
            int m = c.npc.rest_pos;
            for (int o : {0, 1, -1, MAPX, -MAPX}) {
                if (m + o > 0 && m + o < MAPX * MAPY && r.next(2) && !world.map[m + o].it) {
                    put_item(new_item(r, r.range(1, 3000), IF_MOVEBLOCK), m + o);
                }
            }
        }
        break;
    case 8: /* the resting position and direction */
        c.npc.rest_pos = r.next(4) ? c.x + c.y * MAPX : c.x + r.range(-3, 3) + (c.y + r.range(-3, 3)) * MAPX;
        c.npc.rest_dir = r.range(0, 9);
        c.dir = r.range(1, 8);
        break;
    case 9: /* greetings forgotten after five minutes */
        c.npc_state.greet_time = ticker - (r.next(3) ? r.range(0, TICKS * 60 * 6) : TICKS * 60 * 5);
        c.npc_state.talked_to[0] = r.next(2) ? 0 : r.range(1, 3000);
        for (int n = NPD_TALK1ST + 1; n <= NPD_TALKLAST; n++) {
            c.npc_state.talked_to[n - NPD_TALK1ST] = r.range(0, 3000);
        }
        break;
    case 10: { /* Shiva's candles */
        c.npc.special_sub = NSS_SHIVA;
        c.mana[ST_TOTAL] = r.range(20, 120);
        c.a_mana = c.mana[ST_TOTAL] * (r.next(4) ? r.range(901, 1000) : r.range(500, 900));
        world.globals->mdtime = r.next(2) ? r.range(0, 2000) : r.range(2001, 28800);
        world.globals->mdday = r.range(1, 40);
        c.npc_state.candle_day = world.globals->mdday + r.range(-12, 3);
        static const int candles[][2] = {{446, 347}, {450, 351}, {457, 348}, {457, 340}, {449, 340}};
        for (const auto &p : candles) {
            int m = p[0] + p[1] * MAPX;
            int in = world.map[m].it;
            if (!in && r.next(2)) {
                in = new_item(r, r.range(1, 3000), 0);
                put_item(in, m);
            }
            if (in) {
                world.items[in].active = r.next(2) ? r.range(1, 1000) : 0;
                world.items[in].light[0] = r.range(0, 60);
                world.items[in].light[1] = r.range(0, 60);
            }
        }
        /* how many of its monsters are about (respawning ones don't count): the world's are
           hidden for the probe, then up to 16 others join */
        for (int n = 1; n < MAXCHARS; n++) {
            if (world.chars[n].used == USE_ACTIVE && world.chars[n].any.group == 27 &&
                !(world.chars[n].flags & (CF_BODY | CF_RESPAWN))) {
                shiva_saved.push_back({n, 27});
                world.chars[n].any.group = 0;
            }
        }
        int want = r.next(3) == 0 ? r.range(15, 16) : r.range(0, 14);
        for (int tries = 0; want > 0 && tries < 2000; tries++) {
            int x = pool[r.next((int)pool.size())];
            if (world.chars[x].used == USE_ACTIVE && x != cn &&
                !(world.chars[x].flags & (CF_PLAYER | CF_BODY | CF_RESPAWN)) && world.chars[x].any.group != 27) {
                shiva_saved.push_back({x, (int)world.chars[x].any.group});
                world.chars[x].any.group = 27;
                want--;
            }
        }
        break;
    }
    }
}

std::vector<int> generic_npcs(void)
{
    std::vector<int> out;
    for (int cn : chars_where(is_npc, 4000)) {
        if (!world.chars[cn].npc.special && world.chars[cn].temp != CT_COMPANION && world.chars[cn].x > 20 &&
            world.chars[cn].y > 20 && world.chars[cn].x < MAPX - 20 && world.chars[cn].y < MAPY - 20) {
            out.push_back(cn);
        }
    }
    return out;
}

void npc_test_start(void)
{
    game().item_pool.init();
    game().pathfinder.init();
    ensure_see_map();
    cycle_to_zero();
    world.globals->ticker = 400000;
}

} // namespace

TEST_CASE("characterize: the generic brain's high driver, branch by branch")
{
    OpenWorld w;
    srandom(31);
    npc_test_start();
    Digest d;
    Rng r(0x61b4);

    const int litan = 1344;
    std::vector<int> npcs = generic_npcs();
    REQUIRE(npcs.size() > 300);
    int daylight_temp = 0;
    for (int cn = 1; cn < MAXCHARS && !daylight_temp; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && world.chars[cn].npc.daylight) {
            daylight_temp = world.chars[cn].npc.daylight;
        }
    }
    REQUIRE(daylight_temp);

    capture_stderr([&] {
        Listener l(MAXPLAYER - 1);
        l.attach(litan);
        for (int probe = 0; probe < 700; probe++) {
            int cn = npcs[r.next((int)npcs.size())];
            if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY)) {
                continue;
            }
            calm(cn);
            world.globals->ticker += r.range(1, 40);
            world.globals->dlight = 255;
            light_around(world.chars[cn].x, world.chars[cn].y, 200);
            lift(litan);
            stand(litan, world.chars[cn].x + 3, world.chars[cn].y);
            world.chars[litan].a_hp = world.chars[litan].hp[ST_TOTAL] * 1000;
            int co = r.next(8) ? helper_near(r, npcs, cn, r.range(1, 12)) : litan;
            int cc = r.next(8) ? helper_near(r, npcs, cn, r.range(1, 4)) : litan;
            if (cc == co) {
                cc = 0;
            }
            int target = r.next(13);
            d.add(target);
            for (int stage = 0; stage < 13; stage++) {
                if (stage == target || (stage > target && r.next(4) == 0)) {
                    set_high_stage(r, stage, cn, co, cc, daylight_temp);
                }
            }
            int x = world.chars[cn].x, y = world.chars[cn].y;
            std::vector<int> who = {cn, litan};
            for (int k : {co, cc}) {
                if (k && k != litan) {
                    who.push_back(k);
                }
            }
            unsigned int held = world.chars[cn].citem, last = world.chars[cn].item[39];
            for (int round = 0; round < 2; round++) {
                if (world.chars[cn].used != USE_ACTIVE) {
                    break;
                }
                d.add(npc_brain(0).high(Character(cn).as_npc()));
                fold_probe(d, who, x, y, l);
                fold_item(d, held);
                fold_item(d, last);
            }
        }

        /* ghost companions: a wrong master, a neglectful one, a good one */
        for (int k = 0; k < 24; k++) {
            Character gc = Character::create(CT_COMPANION, 0);
            REQUIRE(gc);
            lift(litan);
            stand(litan, 300 + 6 * k, 320);
            stand(gc.nr(), 302 + 6 * k, 320);
            gc->npc_state.master = k % 6 == 0 ? 0 : litan;
            world.chars[litan].player.companion = k % 3 == 1 ? 0 : gc.nr();
            gc->npc_state.no_see_master_time = world.globals->ticker + r.range(-30, 30);
            gc->npc.die_at = k % 4 == 3 ? world.globals->ticker + 100 : 0;
            d.add(npc_brain(0).high(gc.as_npc()));
            fold_probe(d, {gc.nr(), litan}, 302 + 6 * k, 320, l);
            world.chars[litan].player.companion = 0;
        }
    });
    CHECK(d.h == 5881138324023404463ULL);
}

TEST_CASE("characterize: the generic brain's low driver, branch by branch")
{
    OpenWorld w;
    srandom(37);
    npc_test_start();
    Digest d;
    Rng r(0x10e7);

    const int litan = 1344;
    std::vector<int> npcs = generic_npcs();
    REQUIRE(npcs.size() > 300);

    capture_stderr([&] {
        Listener l(MAXPLAYER - 1);
        l.attach(litan);
        for (int probe = 0; probe < 900; probe++) {
            int cn = npcs[r.next((int)npcs.size())];
            if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY)) {
                continue;
            }
            calm(cn);
            world.globals->ticker += r.range(1, 40);
            world.globals->dlight = 255;
            light_around(world.chars[cn].x, world.chars[cn].y, 200);
            lift(litan);
            stand(litan, world.chars[cn].x + 4, world.chars[cn].y + 1);
            int co = helper_near(r, npcs, cn, r.range(2, 6));
            int body = 0;
            int target = r.next(3) == 0 ? 0 : r.next(11);
            if (target == 0) {
                Character b = Character::create(world.chars[npcs[r.next((int)npcs.size())]].temp, 0);
                REQUIRE(b);
                b->flags |= CF_BODY;
                body = b.nr();
            }
            d.add(target);
            static const int actions[] = {ERR_SUCCESS, ERR_FAILED, 0};
            world.chars[cn].last_action = actions[r.next(3)];
            world.chars[cn].npc_state.frustration = r.next(3) ? 0 : r.range(0, 25);
            for (int stage = 0; stage < 11; stage++) {
                if (stage == target || (stage > target && r.next(4) == 0)) {
                    set_low_stage(r, stage, cn, co, body, npcs);
                }
            }
            int x = world.chars[cn].x, y = world.chars[cn].y;
            std::vector<int> who = {cn, litan};
            if (co) {
                who.push_back(co);
            }
            if (body) {
                who.push_back(body);
            }
            for (int round = 0; round < (target == 0 ? 12 : 3); round++) {
                if (world.chars[cn].used != USE_ACTIVE) {
                    break;
                }
                npc_brain(0).low(Character(cn).as_npc());
                fold_probe(d, who, x, y, l);
                if (target == 10) { /* where Shiva's summons appear */
                    for (int m = 445 + 336 * MAPX; m < 460 + 355 * MAPX; m++) {
                        if (m % MAPX >= 440 && m % MAPX < 465 && world.map[m].ch) {
                            d.add(m);
                            fold_char(d, world.map[m].ch);
                        }
                    }
                }
                world.chars[cn].misc_action = DR_IDLE;
                world.chars[cn].goto_x = 0;
            }
            for (auto it = shiva_saved.rbegin(); it != shiva_saved.rend(); ++it) {
                world.chars[it->first].any.group = it->second;
            }
            shiva_saved.clear();
        }
    });
    /* re-recorded when a full backpack stopped leaving a worn item in the hand as well */
    CHECK(d.h == 16047703209369383758ULL);
}

TEST_CASE("characterize: the action drivers after the brain has decided")
{
    OpenWorld w;
    srandom(41);
    npc_test_start();
    Digest d;
    Rng r(0xac71);

    const int litan = 1344, dorun = 1;
    std::vector<int> npcs = generic_npcs();
    REQUIRE(npcs.size() > 300);

    capture_stderr([&] {
        Listener l(MAXPLAYER - 1);
        l.attach(litan);
        for (int probe = 0; probe < 500; probe++) {
            bool as_player = r.next(6) == 0;
            int cn = as_player ? dorun : npcs[r.next((int)npcs.size())];
            if (as_player) { /* logged out in the test world: put him on the map first */
                lift(dorun);
                stand(dorun, world.chars[npcs[probe % npcs.size()]].x + 1, world.chars[npcs[probe % npcs.size()]].y);
                world.chars[dorun].any.follow_suspend =
                        world.globals->ticker - (r.next(3) ? r.range(0, TICKS * 20) : TICKS * 15);
            }
            if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY)) {
                continue;
            }
            if (!as_player) {
                calm(cn);
            }
            struct character &c = world.chars[cn];
            world.globals->ticker += r.range(1, 40);
            light_around(c.x, c.y, 200);
            lift(litan);
            stand(litan, c.x + r.range(1, 2), c.y + r.range(-1, 1));
            int co = helper_near(r, npcs, cn, as_player ? r.range(2, 8) : r.range(1, 3));
            if (as_player) {
                world.chars[dorun].any.following = r.next(2) ? co : 0;
            }
            static const int actions[] = {DR_IDLE, DR_DROP, DR_PICKUP,      DR_GIVE,       DR_USE,        DR_BOW,
                                          DR_WAVE, DR_TURN, DR_SINGLEBUILD, DR_AREABUILD1, DR_AREABUILD2, 99};
            c.misc_action = actions[r.next(12)];
            c.dir = r.range(1, 8);
            int m = free_near(r, c.x, c.y, r.next(3) ? 1 : 5);
            c.misc_target1 = m ? m % MAPX : r.range(0, 5);
            c.misc_target2 = m ? m / MAPX : r.range(0, 5);
            if (c.misc_action == DR_GIVE) {
                c.misc_target1 = r.next(4) ? litan : co;
            }
            if (c.misc_action == DR_DROP || c.misc_action == DR_GIVE || r.next(5) == 0) {
                c.citem = r.next(5) ? new_item(r, r.range(1, 3000), IF_TAKE) : 0;
                if (c.citem) {
                    world.items[c.citem].carried = cn;
                }
            }
            if (m && (c.misc_action == DR_PICKUP || c.misc_action == DR_USE) && r.next(4)) {
                int in = new_item(r, r.range(1, 3000), r.next(2) ? IF_TAKE : IF_USE);
                world.items[in].driver = r.next(4) ? 0 : IDR_DOOR;
                put_item(in, m);
            }
            switch (r.next(8)) {
            case 0:
                c.use_nr = r.range(1, 59);
                if (r.next(2)) {
                    int in = new_item(r, r.range(1, 3000), IF_USE);
                    world.items[in].carried = cn;
                    if (c.use_nr < 20) {
                        c.worn[c.use_nr] = in;
                    } else {
                        c.item[c.use_nr - 20] = in;
                    }
                }
                break;
            case 1:
                give_magic(r, cn, true);
                c.skill_nr = npc_spells[r.next(10)];
                c.skill_target1 = r.next(2) ? cn : litan;
                break;
            case 2:
                c.goto_x = c.x + r.range(-4, 4);
                c.goto_y = c.y + r.range(-4, 4);
                break;
            case 3:
                c.attack_cn = r.next(2) ? litan : co;
                break;
            default:
                break;
            }
            std::vector<int> who = {cn, litan};
            if (co) {
                who.push_back(co);
            }
            int x = c.x, y = c.y;
            Character(cn).follow_orders();
            fold_probe(d, who, x, y, l);
            run_ticks(who, r.range(1, 6));
            fold_probe(d, who, x, y, l);
            c.attack_cn = 0;
            c.goto_x = 0;
            world.chars[litan].attack_cn = 0;
            if (co) {
                world.chars[co].attack_cn = 0;
            }
        }
        world.chars[dorun].any.following = 0;
    });
    CHECK(d.h == 7682128227960916052ULL);
}

TEST_CASE("characterize: Grolmy, the city attackers, Malte and the shops, state by state")
{
    OpenWorld w;
    srandom(43);
    npc_test_start();
    Digest d;
    Rng r(0x9a3d);

    const int litan = 1344;
    std::vector<int> npcs = generic_npcs();
    REQUIRE(npcs.size() > 300);

    capture_stderr([&] {
        Listener l(MAXPLAYER - 1);
        l.attach(litan);

        /* Grolmy: whom it saw, who got hurt, who attacked it, where it is on its run */
        std::vector<int> grolms;
        for (int t : templates_with(NPD_SPECIAL, NSP_STUNRUN)) {
            for (int k = 0; k < 4; k++) {
                Npc g = Npc::spawn(t, 0);
                if (g) {
                    grolms.push_back(g.nr());
                }
            }
        }
        REQUIRE(grolms.size() >= 4);
        static const int places[][2] = {{220, 327}, {264, 317}, {217, 349}, {240, 330}, {300, 300}};
        for (int probe = 0; probe < 300; probe++) {
            int cn = grolms[r.next((int)grolms.size())];
            if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY)) {
                continue;
            }
            struct character &c = world.chars[cn];
            world.globals->ticker += r.range(1, 40);
            int ticker = world.globals->ticker;
            const int *p = places[r.next(5)];
            lift(cn);
            stand(cn, p[0] + r.range(-3, 3), p[1] + r.range(-3, 3));
            light_around(c.x, c.y, 200);
            for (int n = 0; n < 20; n++) {
                c.spell[n] = 0;
            }
            give_magic(r, cn, true);
            c.hp[ST_TOTAL] = max((int)c.hp[ST_TOTAL], 40);
            c.a_hp = c.hp[ST_TOTAL] * (r.next(4) ? r.range(300, 1000) : 666);
            c.a_end = r.range(0, 30000);
            c.mana[ST_TOTAL] = r.range(20, 120);
            if (r.next(3) == 0) {
                c.a_mana = c.mana[ST_TOTAL] * r.range(0, 130);
            }
            c.dir = r.range(1, 8);
            std::vector<int> who = {cn, litan};
            for (int n = 0; n < 20; n++) {
                c.npc_state.stunrun.seen[n] = 0;
                c.npc_state.stunrun.seen_time[n] = ticker - r.range(0, TICKS * 3);
            }
            for (int k = r.next(6); k > 0; k--) {
                int co;
                if (r.next(3) == 0) { /* a fellow Grolmy */
                    co = grolms[r.next((int)grolms.size())];
                    if (co == cn || world.chars[co].used != USE_ACTIVE) {
                        continue;
                    }
                    lift(co);
                    stand(co, c.x + r.range(-6, 6), c.y + r.range(-6, 6));
                    world.chars[co].a_hp = world.chars[co].hp[ST_TOTAL] * r.range(200, 1000);
                } else {
                    co = r.next(3) ? helper_near(r, npcs, cn, r.range(1, 8)) : litan;
                    if (!co) {
                        continue;
                    }
                    if (co == litan) {
                        lift(litan);
                        stand(litan, c.x + r.range(-6, 6), c.y + r.range(-6, 6));
                    }
                }
                give_defense(r, co);
                if (r.next(3) == 0) { /* stunned or blessed already */
                    int in = new_item(r, r.next(2) ? SK_STUN : SK_BLESS, 0);
                    world.items[in].carried = co;
                    world.chars[co].spell[r.next(20)] = in;
                }
                c.npc_state.stunrun.seen[r.next(20)] = co;
                if (r.next(3) == 0) {
                    int n = r.next(5);
                    c.npc_state.stunrun.hurt[n] = co;
                    c.npc_state.stunrun.hurt_time[n] = ticker - r.range(0, TICKS * 3);
                }
                if (r.next(4) == 0) {
                    c.npc_state.stunrun.attacker = co;
                    c.npc_state.stunrun.attack_time = ticker - r.range(0, TICKS * 3);
                }
                who.push_back(co);
            }
            if (r.next(6) == 0) { /* attacked by someone it hasn't seen */
                c.npc_state.stunrun.attacker = litan;
            }
            c.npc_state.stunrun.state = r.range(0, 2);
            c.npc_state.stunrun.home_time = r.next(4) == 0 ? 0 : ticker - r.range(0, TICKS * 60 * 70);
            c.npc_state.stunrun.slow_time = ticker - r.range(0, TICKS * 20);
            if (r.next(3) == 0) {
                c.citem = new_item(r, r.range(1, 3000), 0);
                world.items[c.citem].carried = cn;
            } else {
                c.citem = 0;
            }
            int x = c.x, y = c.y;
            d.add(npc_brain(Character(cn)).high(Character(cn).as_npc()));
            npc_brain(Character(cn)).low(Character(cn).as_npc());
            fold_probe(d, who, x, y, l);
        }

        /* the city attackers: on their way, waiting for midnight */
        std::vector<int> attackers;
        for (int t : templates_with(NPD_SPECIAL, NSP_CITYATTACK)) {
            for (int k = 0; k < 3; k++) {
                Npc a = Npc::spawn(t, 0);
                if (a) {
                    attackers.push_back(a.nr());
                }
            }
        }
        REQUIRE(attackers.size() >= 3);
        static const int stops[][2] = {{456, 356}, {447, 356}, {447, 362}, {474, 362}, {474, 362},
                                       {486, 362}, {509, 362}, {526, 362}, {531, 386}, {534, 403}};
        for (int probe = 0; probe < 200; probe++) {
            int cn = attackers[r.next((int)attackers.size())];
            if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY)) {
                continue;
            }
            struct character &c = world.chars[cn];
            world.globals->ticker += r.range(1, 40);
            int state = r.range(0, 10);
            const int *p = stops[min(state, 9)];
            lift(cn);
            stand(cn, p[0] + (r.next(2) ? r.range(-2, 2) : r.range(-10, 10)), p[1] + r.range(-2, 2));
            light_around(c.x, c.y, 200);
            c.npc_state.cityattack.state = state;
            c.npc_state.cityattack.failed_moves = r.range(0, 12);
            world.globals->mdtime = r.next(2) ? 28800 * r.range(0, 2) + r.range(0, 25) : r.range(0, 28799);
            for (int n = 0; n < 20; n++) {
                c.spell[n] = 0;
            }
            give_magic(r, cn, r.next(2));
            c.hp[ST_TOTAL] = max((int)c.hp[ST_TOTAL], 40);
            c.a_hp = c.hp[ST_TOTAL] * r.range(300, 1000);
            c.a_end = r.range(0, 30000);
            c.mode = r.range(0, 2);
            int co = r.next(2) ? helper_near(r, npcs, cn, r.range(1, 3)) : 0;
            c.attack_cn = co;
            c.goto_x = 0;
            c.npc_state.stun_time = world.globals->ticker + r.range(-50, 50);
            c.npc_state.ghost_time = world.globals->ticker - r.range(0, TICKS * 20);
            c.weapon = r.range(0, 80);
            std::vector<int> who = {cn, litan};
            if (co) {
                give_defense(r, co);
                who.push_back(co);
            }
            int x = c.x, y = c.y;
            d.add(npc_brain(Character(cn)).high(Character(cn).as_npc()));
            fold_probe(d, who, x, y, l);
            for (int k = 0; k < 3; k++) {
                c.goto_x = 0;
                npc_brain(Character(cn)).low(Character(cn).as_npc());
                fold_probe(d, who, x, y, l);
            }
            c.attack_cn = 0;
        }

        /* Malte's farewell, line by line */
        std::vector<int> maltes = templates_with(NPD_SPECIAL, NSP_MALTE);
        REQUIRE(!maltes.empty());
        for (int probe = 0; probe < 40; probe++) {
            Npc m = Npc::spawn(maltes[r.next((int)maltes.size())], 0);
            REQUIRE(m);
            lift(m.nr());
            stand(m.nr(), 400 + r.range(0, 20), 400);
            lift(litan);
            stand(litan, m.x() + 1, m.y());
            world.globals->ticker += r.range(1, 40);
            m->npc_state.malte.saver = litan;
            m->npc_state.malte.state = r.range(0, 7);
            m->npc_state.malte.timer = world.globals->ticker + r.range(-20, 20);
            int x = m.x(), y = m.y();
            for (int k = 0; k < 3; k++) {
                if (m->used != USE_ACTIVE) {
                    break;
                }
                npc_brain(Character(m.nr())).low(Character(m.nr()).as_npc());
                fold_probe(d, {m.nr(), litan}, x, y, l);
                world.globals->ticker += r.range(0, TICKS * 10);
            }
            if (m->used == USE_ACTIVE) {
                game().map.remove(Character(m.nr()));
                Character(m.nr()).destroy_items();
                m->used = USE_EMPTY;
            }
        }

        /* the shops: restocked, cleaned up, full */
        std::vector<int> merchants;
        for (int cn : npcs) {
            if (world.chars[cn].flags & CF_MERCHANT) {
                merchants.push_back(cn);
            }
        }
        REQUIRE(merchants.size() >= 5);
        for (int probe = 0; probe < 120; probe++) {
            int cn = merchants[r.next((int)merchants.size())];
            struct character &c = world.chars[cn];
            bool full = r.next(2);
            for (int n = 0; n < 40; n++) {
                int kind = full ? 1 + r.next(5) : r.next(6);
                if (kind == 0) {
                    c.item[n] = 0;
                } else if (kind == 1 && c.npc.sale[r.next(10)]) {
                    int temp = c.npc.sale[r.next(10)];
                    if (temp > 0 && temp < MAXTITEM && world.item_templates[temp].used != USE_EMPTY) {
                        Item it = Item::create(temp);
                        if (it) {
                            it->carried = cn;
                            c.item[n] = it.nr();
                        }
                    }
                }
                if (kind == 2 || (!c.item[n] && (full || r.next(2)))) {
                    int in = new_item(r, r.range(1, 3000),
                                      (r.next(3) ? 0 : IF_SHOPDESTROY) | (r.next(2) ? IF_DONATE : 0));
                    world.items[in].damage_state = r.next(4) ? 0 : r.range(1, 4);
                    world.items[in].current_damage = r.range(0, 500);
                    world.items[in].current_age[1] = r.range(0, 500);
                    world.items[in].value = r.range(0, 5000);
                    world.items[in].carried = cn;
                    c.item[n] = in;
                }
            }
            unsigned int before[40];
            memcpy(before, c.item, sizeof(before));
            Character(cn).as_npc().restock_shop();
            fold_probe(d, {cn}, c.x, c.y, l);
            for (unsigned int in : before) { /* donated or thrown away */
                fold_item(d, in);
            }
        }
    });
    CHECK(d.h == 238015128756557118ULL);
}

TEST_CASE("characterize: the generic brain's message handlers, case by case")
{
    OpenWorld w;
    srandom(47);
    npc_test_start();
    game().riddles.init();
    Digest d;
    Rng r(0x3e55);

    const int litan = 1344, dorun = 1;
    std::vector<int> npcs = generic_npcs();
    REQUIRE(npcs.size() > 300);
    std::vector<int> uniques = unique_templates();
    REQUIRE(uniques.size() > 10);
    const int black_candle = world.char_templates[CT_CANDLEGUARD].npc.want_item;
    REQUIRE(black_candle);
    static const int types[] = {NT_GOTHIT, NT_GOTMISS, NT_DIDHIT, NT_DIDMISS, NT_DIDKILL, NT_GOTEXP, NT_SEEKILL,
                                NT_SEEHIT, NT_SEEMISS, NT_GIVE,   NT_SEE,     NT_DIED,    NT_SHOUT,  NT_HITME};

    capture_stderr([&] {
        Listener l(MAXPLAYER - 1);
        l.attach(litan);
        for (int probe = 0; probe < 1400; probe++) {
            int cn = npcs[r.next((int)npcs.size())];
            if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY)) {
                continue;
            }
            struct character &c = world.chars[cn];
            calm(cn);
            int temp = c.temp;
            char name[sizeof(c.name)];
            memcpy(name, c.name, sizeof(name));
            world.globals->ticker += r.range(1, 40);
            int ticker = world.globals->ticker;
            light_around(c.x, c.y, r.next(8) ? 200 : 0);
            c.any.awake = r.next(6) ? TICKS * 60 : 0;
            world.globals->flags = (world.globals->flags & ~GF_CLOSEENEMY) | (r.next(2) ? GF_CLOSEENEMY : 0);

            /* the other side: a player or another NPC, the third party another NPC */
            bool to_player = r.next(3) != 0;
            int co = to_player ? (r.next(4) ? litan : dorun) : helper_near(r, npcs, cn, r.range(1, 8));
            if (!co) {
                continue;
            }
            if (to_player) {
                lift(co);
                stand(co, c.x + r.range(1, 8), c.y + r.range(-2, 2));
                world.chars[co].kindred = (r.next(2) ? KIN_SEYAN_DU : 0) | (r.next(3) ? 0 : KIN_TEMPLAR) |
                                          (r.next(4) ? 0 : KIN_ARCHTEMPLAR) | (r.next(3) ? 0 : KIN_PURPLE);
                world.chars[co].skill[SK_STUN][0] = r.next(2) ? 0 : r.range(1, 20);
                world.chars[co].skill[SK_CURSE][0] = r.next(2) ? 0 : r.range(1, 20);
            }
            int cc = helper_near(r, npcs, cn, r.range(1, 6));
            if (cc == co) {
                cc = 0;
            }
            int co_temp = world.chars[co].temp, cc_temp = cc ? (int)world.chars[cc].temp : 0;
            if (r.next(8) == 0) { /* someone the NPC can't see */
                light_around(world.chars[co].x, world.chars[co].y, 0);
            }
            world.chars[co].alignment = r.range(-1000, 1000);
            if (cc) {
                world.chars[cc].alignment = world.chars[co].alignment + 50 + r.range(-2, 2);
            }
            c.any.group = r.next(6) == 0 ? (int)world.chars[co].any.group : r.next(4) == 0 ? 1 : r.range(2, 40);
            if (r.next(6) == 0) {
                world.chars[co].any.group = r.next(2) ? 0x10000 + r.range(1, 100) : 27;
            }
            c.points_tot = r.range(0, 100000);
            world.chars[co].points_tot = r.next(2) ? r.range(0, 100000) : (c.points_tot + 500) * 25 + r.range(-2, 2);
            if (r.next(3) == 0) { /* a kill list, maybe with co on it */
                for (int k = CHD_ENEMY1ST; k <= CHD_ENEMYZZZ; k++) {
                    c.npc_state.enemies[k - CHD_ENEMY1ST] = r.next(2) ? 0 : r.range(1, MAXCHARS - 1);
                }
                if (r.next(2)) {
                    c.npc_state.enemies[r.next(12)] = co | (Character(co).identity() << 16);
                }
            }
            if (r.next(3) == 0) {
                c.attack_cn = r.next(2) ? cc : co;
                if (cc && r.next(2)) {
                    world.chars[cc].attack_cn = cn;
                }
                if (r.next(2)) {
                    world.chars[co].attack_cn = cn;
                }
            }
            if (r.next(4) == 0) {
                for (int k = 0; k < 10; k++) {
                    if (!npc_text(c, k)[0]) {
                        snprintf(npc_text(c, k), 160, "Text %d to %%s.", k);
                    }
                }
            }

            int type = types[r.next(14)];
            int dat1 = co, dat2 = 0, dat3 = 0, dat4 = 0;
            switch (type) {
            case NT_GOTHIT:
            case NT_GOTMISS:
                c.alignment = r.next(3) == 0 ? 10000 : r.next(2) ? r.range(1001, 5000) : r.range(-100, 1000);
                if (r.next(3) == 0) {
                    snprintf(c.name, sizeof(c.name), "Peacekeeper");
                }
                c.a_hp = c.hp[ST_TOTAL] * r.range(300, 1000);
                c.mana[ST_TOTAL] = r.range(20, 120);
                c.a_mana = c.mana[ST_TOTAL] * r.range(200, 500);
                c.npc_state.god_call_time = ticker + r.range(-5, 5);
                c.npc.shout_code = r.next(2) ? r.range(1, 3) : 0;
                c.npc_state.shout_time = ticker - r.range(0, TICKS * 70);
                dat2 = r.range(0, 40);
                break;
            case NT_DIDKILL:
            case NT_SEEKILL:
                c.npc_state.enemy_pos = r.range(1, 1000);
                c.npc_state.enemy_pos_time = ticker;
                if (type == NT_SEEKILL) {
                    dat1 = r.next(3) ? cc : cn;
                    dat2 = co;
                }
                break;
            case NT_SEEHIT:
            case NT_SEEMISS:
                dat1 = r.next(2) ? cc : co;  /* attacker */
                dat2 = dat1 == cc ? co : cc; /* defender */
                if (!dat1 || !dat2) {
                    continue;
                }
                c.npc.fight_mode = r.next(2) ? 0 : r.next(2) ? 1 : -1;
                c.npc.protect_template = r.next(4) ? 0 : (int)world.chars[r.next(2) ? dat1 : dat2].temp;
                c.npc_state.master = r.next(4) ? 0 : r.next(2) ? dat1 : dat2;
                c.npc.help_group = r.next(4) ? 0 : (int)world.chars[r.next(2) ? dat1 : dat2].any.group;
                c.npc_state.friend_hurt = r.next(4) ? 0 : r.range(1, 3000);
                if (r.next(5) == 0) { /* one of them is my ghost companion */
                    int g = r.next(2) ? dat1 : dat2;
                    if (!(world.chars[g].flags & CF_PLAYER)) {
                        world.chars[g].temp = CT_COMPANION;
                        world.chars[g].npc_state.master = cn;
                    }
                }
                break;
            case NT_GIVE: {
                if (r.next(2)) {
                    c.npc.want_item = r.next(6) == 0 ? black_candle : r.range(1, 3000);
                    if (r.next(6) == 0) {
                        c.temp = CT_CANDLEGUARD;
                    }
                }
                c.npc.teach_skill = r.next(3) ? 0 : r.next(2) ? (r.next(2) ? SK_STUN : SK_CURSE) : r.range(1, 40);
                c.npc.teach_exp = r.next(2) ? 0 : r.range(1, 5000);
                c.npc.give_item = r.next(3) ? 0 : 1 + r.next(200);
                if (c.npc.give_item && world.item_templates[c.npc.give_item].used == USE_EMPTY) {
                    c.npc.give_item = 0;
                }
                c.npc.know_area = r.next(5) == 0 ? r.range(RIDDLE_MIN_AREA - 1, RIDDLE_MAX_AREA + 1) : 0;
                if (r.next(5) == 0) {
                    dat3 = r.range(1, 5000); /* money */
                    c.gold = dat3;
                } else {
                    int in = new_item(r, r.next(2) ? (int)c.npc.want_item : r.range(1, 3000), IF_TAKE);
                    world.items[in].carried = cn;
                    c.citem = in;
                    dat2 = in;
                }
                break;
            }
            case NT_SEE:
                if (r.next(4) == 0) {
                    c.temp = CT_COMPANION;
                    c.npc_state.master = r.next(2) ? co : 0;
                } else if (r.next(4) == 0) {
                    c.temp = CT_PRIEST;
                }
                c.npc.special_sub = r.next(3) ? 0 : r.range(0, 6);
                c.npc_state.shout_time = ticker - TICKS * 180 + r.range(-2, 2);
                c.npc.shout_code = r.range(0, 3);
                if (r.next(3) == 0) {
                    world.map[c.x + c.y * MAPX].flags ^= MF_INDOORS;
                }
                if (r.next(3) == 0) {
                    c.npc.attack_groups[0] = r.next(3) ? r.range(1, 40) : 65536;
                    for (int n = NPD_ATTACKGROUP1ST + 1; n <= NPD_ATTACKGROUPLAST; n++) {
                        c.npc.attack_groups[n - NPD_ATTACKGROUP1ST] = r.next(2)   ? 0
                                                                      : r.next(3) ? r.range(1, 40)
                                                                                  : 65536;
                    }
                    if (r.next(3) == 0) {
                        c.npc.attack_groups[r.next(4)] = world.chars[co].any.group;
                    }
                } else {
                    c.npc.attack_groups[0] = 0;
                }
                c.npc.keyword = r.range(0, 2);
                c.npc.attack_distance = r.next(3) ? r.range(1, 8) : 0;
                c.npc.rest_pos = c.x + r.range(-3, 3) + (c.y + r.range(-3, 3)) * MAPX;
                c.npc_state.stop_time = ticker - TICKS * 120 + r.range(-3, 3);
                c.npc_state.warn_time = ticker - TICKS * 15 + r.range(-3, 3);
                c.npc_state.talked_to[0] = r.next(4) ? r.range(1, 3000) : 0;
                for (int n = NPD_TALK1ST + 1; n <= NPD_TALKLAST; n++) {
                    c.npc_state.talked_to[n - NPD_TALK1ST] = r.next(5) == 0 ? co : r.range(0, 3000);
                }
                c.npc_state.greet_time2 = ticker + r.range(-3, 3);
                if (r.next(4) == 0) {
                    snprintf(c.npc.special_command, sizeof(c.npc.special_command), "%s",
                             r.next(2) ? "#stunspec" : "#cursespec");
                }
                if (r.next(4) == 0) {
                    c.npc.special_sub = NSS_UNIQUEWARN;
                }
                if (to_player && r.next(2)) {
                    carry_uniques(r, co, uniques, r.next(4));
                }
                break;
            case NT_DIED:
                c.npc.death_talk = r.next(3) ? r.range(1, 100) : 0;
                dat1 = r.next(4) ? co : 0;
                break;
            case NT_SHOUT:
                c.npc.help_code = r.range(0, 3);
                dat1 = cc ? cc : co;
                dat2 = r.range(0, 3);
                dat3 = c.x + r.range(-5, 5);
                dat4 = c.y + r.range(-5, 5);
                break;
            case NT_HITME:
                c.npc.special_sub = r.next(3) ? r.range(0, 5) : NSS_FLAME;
                break;
            default:
                dat2 = r.range(0, 40);
                break;
            }
            d.add(type);
            std::vector<int> who = {cn, co};
            if (cc) {
                who.push_back(cc);
            }
            if (co != litan) {
                who.push_back(litan);
            }
            d.add(npc_brain(0).msg(Character(cn).as_npc(), type, dat1, dat2, dat3, dat4));
            fold_probe(d, who, c.x, c.y, l);
            if (to_player) {
                drop_uniques(co);
            }
            c.attack_cn = 0;
            c.temp = temp;
            memcpy(c.name, name, sizeof(name));
            world.chars[co].attack_cn = 0;
            world.chars[co].temp = co_temp;
            if (cc) {
                world.chars[cc].attack_cn = 0;
                world.chars[cc].temp = cc_temp;
            }
        }
    });
    CHECK(d.h == 861634941245052308ULL);
}

TEST_CASE("characterize: the fight steps at their edges, the attackers' script and the closer enemy")
{
    /* the thresholds the generic brain and the city attackers share (heal below 60%, buffs
       above 85% mana and 75 mana, pace at 10 endurance, the stun and ghost timers, blast
       when the armour beats the weapon), each at the edge and one either side */
    OpenWorld w;
    srandom(47);
    npc_test_start();
    Digest d;
    Rng r(0xed9e);

    const int litan = 1344;
    std::vector<int> npcs = generic_npcs();
    REQUIRE(npcs.size() > 300);

    capture_stderr([&] {
        Listener l(MAXPLAYER - 1);
        l.attach(litan);

        std::vector<int> attackers;
        for (int t : templates_with(NPD_SPECIAL, NSP_CITYATTACK)) {
            for (int k = 0; k < 3; k++) {
                Npc a = Npc::spawn(t, 0);
                if (a) {
                    attackers.push_back(a.nr());
                }
            }
        }
        REQUIRE(attackers.size() >= 3);

        for (int probe = 0; probe < 3000; probe++) {
            bool city = r.next(2);
            int cn = city ? attackers[r.next((int)attackers.size())] : npcs[r.next((int)npcs.size())];
            if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & (CF_BODY | CF_PLAYER))) {
                continue;
            }
            struct character &c = world.chars[cn];
            if (!city) {
                calm(cn);
            } else { /* nothing queued or under way from an earlier probe */
                c.any.queued_spells = 0;
                c.skill_nr = 0;
                c.use_nr = 0;
            }
            world.globals->ticker += r.range(1, 40);
            lift(cn);
            stand(cn, 420 + r.range(0, 30), 420 + r.range(0, 30));
            light_around(c.x, c.y, 200);
            c.misc_action = DR_IDLE;
            c.goto_x = 0;
            for (int n = 0; n < 20; n++) {
                c.spell[n] = 0;
            }
            /* a few spells known, so that the later steps are reached too */
            for (int sp : npc_spells) {
                c.skill[sp][0] = r.next(3) == 0 ? r.range(1, 120) : 0;
                c.skill[sp][ST_TOTAL] = r.range(1, 150);
            }
            c.skill[SK_MEDIT][0] = r.next(3) ? r.range(1, 50) : 0;
            c.mana[ST_TOTAL] = r.range(20, 120);
            c.hp[ST_TOTAL] = max((int)c.hp[ST_TOTAL], 40);
            c.end[ST_TOTAL] = max((int)c.end[ST_TOTAL], 40);
            c.a_hp = c.hp[ST_TOTAL] * r.range(300, 1000);
            c.a_mana = r.range(0, 200000);
            c.a_end = r.range(0, 30000);
            c.mode = r.range(0, 2);
            c.npc_state.job_priority = r.range(0, 2);
            c.npc_state.stun_time = world.globals->ticker + r.range(-50, 50);
            c.npc_state.ghost_time = world.globals->ticker - r.range(0, TICKS * 20);
            c.weapon = r.range(0, 80);
            int co = r.next(4) ? helper_near(r, npcs, cn, r.range(1, 3)) : 0;
            if (co) {
                give_defense(r, co);
            }
            c.attack_cn = co;

            int edge = r.range(-1, 1);
            switch (r.next(7)) {
            case 0:
                c.a_hp = c.hp[ST_TOTAL] * 600 + edge;
                break;
            case 1:
                c.a_mana = c.mana[ST_TOTAL] * 850 + edge;
                break;
            case 2: /* bless first needs more than 75 mana: bless and protect known; with meditation
                       the self-spells decide it, without it the fight spells (the order shows) */
                c.a_mana = 75000 + edge;
                c.mana[ST_TOTAL] = 60;
                c.skill[SK_MEDIT][0] = r.next(2) ? 10 : 0;
                c.skill[SK_BLESS][0] = r.range(1, 120);
                c.skill[SK_PROTECT][0] = r.range(1, 120);
                c.skill[SK_STUN][0] = 0;
                break;
            case 3:
                c.a_end = 10000 + edge;
                break;
            case 4: /* stun known, the target free of queued and active spells */
                c.npc_state.stun_time = world.globals->ticker + edge;
                c.skill[SK_STUN][0] = r.range(50, 120);
                c.a_hp = c.hp[ST_TOTAL] * 1000;
                if (co) {
                    world.chars[co].any.queued_spells = 0;
                    for (int n = 0; n < 20; n++) {
                        world.chars[co].spell[n] = 0;
                    }
                }
                break;
            case 5: /* only ghost known, not losing: its timer decides */
                c.npc_state.ghost_time = world.globals->ticker - seconds(10) + edge;
                for (int sp : npc_spells) {
                    c.skill[sp][0] = 0;
                }
                c.skill[SK_GHOST][0] = r.range(50, 120);
                c.a_hp = c.hp[ST_TOTAL] * 1000;
                if (co) {
                    world.chars[co].any.queued_spells = 0;
                }
                break;
            default: /* only blast known, not losing: the last step decides */
                if (co) {
                    c.weapon = world.chars[co].armor + 5 + edge;
                    for (int sp : npc_spells) {
                        c.skill[sp][0] = 0;
                    }
                    c.skill[SK_BLAST][0] = r.range(50, 120);
                    c.a_hp = c.hp[ST_TOTAL] * 1000;
                    world.chars[co].any.queued_spells = 0;
                }
                break;
            }

            std::vector<int> who = {cn, litan};
            if (co) {
                who.push_back(co);
            }
            int x = c.x, y = c.y;
            d.add(npc_brain(Character(cn)).high(Character(cn).as_npc()));
            fold_probe(d, who, x, y, l);
            c.attack_cn = 0;
        }

        /* the attackers' script: midnight's window, the failed moves around a blocked stop */
        static const int stops[][2] = {{456, 356}, {447, 356}, {447, 362}, {474, 362}, {474, 362},
                                       {486, 362}, {509, 362}, {526, 362}, {531, 386}, {534, 403}};
        for (int probe = 0; probe < 200; probe++) {
            int cn = attackers[r.next((int)attackers.size())];
            if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY)) {
                continue;
            }
            struct character &c = world.chars[cn];
            int state = r.range(0, 9);
            const int *p = stops[state];
            lift(cn);
            stand(cn, p[0] + r.range(4, 12), p[1] + r.range(-2, 2));
            c.npc_state.cityattack.state = state;
            c.npc_state.cityattack.failed_moves = 0;
            world.globals->mdtime = 28800 * r.range(0, 2) + r.range(17, 23);
            /* some tiles around the stop taken */
            std::vector<int> blocked;
            for (int yy = -2; yy <= 2; yy++) {
                for (int xx = -2; xx <= 2; xx++) {
                    int m = (p[0] + xx) + (p[1] + yy) * MAPX;
                    if (r.next(2) && !(world.map[m].flags & MF_MOVEBLOCK)) {
                        world.map[m].flags |= MF_MOVEBLOCK;
                        blocked.push_back(m);
                    }
                }
            }
            for (int k = 0; k < 14; k++) {
                c.goto_x = 0;
                npc_brain(Character(cn)).low(Character(cn).as_npc());
                d.add(c.npc_state.cityattack.state);
                d.add(c.npc_state.cityattack.failed_moves);
                d.add(c.goto_x);
                d.add(c.goto_y);
            }
            for (int m : blocked) {
                world.map[m].flags &= ~(unsigned long long)MF_MOVEBLOCK;
            }
        }

        /* the closer enemy: Malte when attacked, the attackers when they see someone; ties */
        std::vector<int> maltes = templates_with(NPD_SPECIAL, NSP_MALTE);
        REQUIRE(!maltes.empty());
        Npc malte = Npc::spawn(maltes[0], 0);
        REQUIRE(malte);
        for (int probe = 0; probe < 400; probe++) {
            bool is_malte = r.next(2);
            int cn = is_malte ? malte.nr() : attackers[r.next((int)attackers.size())];
            if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY)) {
                continue;
            }
            struct character &c = world.chars[cn];
            lift(cn);
            stand(cn, 600, 600 + r.range(0, 20));
            light_around(c.x, c.y, 200);
            int dt = r.range(1, 4);
            int target = r.next(4) ? helper_near(r, npcs, cn, dt) : 0;
            int other = helper_near(r, npcs, cn, -(dt + r.range(-1, 1)));
            if (!other || other == target) {
                continue;
            }
            c.attack_cn = target;
            c.goto_x = 77;
            world.chars[other].any.group = r.next(4) ? c.any.group + 1 : c.any.group;
            if (is_malte) {
                d.add(npc_brain(Character(cn)).on_got_hit(Character(cn).as_npc(), Character(other), 5));
            } else {
                d.add(npc_brain(Character(cn)).on_see(Character(cn).as_npc(), Character(other)));
            }
            d.add(c.attack_cn == other);
            d.add(c.attack_cn == target);
            d.add(c.goto_x);
            c.attack_cn = 0;
        }
    });
    CHECK(d.h == 12020255279202386177ULL);
}
