/*
 * Characterisation test for the NPC brains (driver.cpp's generic AI, the
 * special drivers in stunrun.cpp, cityattack.cpp and npc_malte.cpp, the
 * see-subdrivers of npc_special.cpp): NPCs of many kinds tick next to a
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
#include "core/funcs.h"
#include "app/game.h"
#include "app/app.h"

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
            if (!(world.chars[cn].flags & CF_PLAYER)) {
                world.chars[cn].data[CHD_AWAKE] = TICKS * 60;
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
        if (world.char_templates[t].used != USE_EMPTY && world.char_templates[t].data[slot] == value) {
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
    world.chars[pa].a_hp = world.chars[pa].hp[5] * 1000;

    /* what it says, made visible: most NPCs have no texts */
    if (r.next(4)) {
        for (int k = 0; k < 10; k++) {
            if (!n.text[k][0]) {
                snprintf(n.text[k], sizeof(n.text[k]), "Text %d to %%s.", k);
            }
        }
    }
    bool warns = n.data[NPD_SPECIALSUB] == NSS_UNIQUEWARN;
    if (warns || r.next(2)) { /* talks to whoever comes: the player hasn't been greeted yet */
        n.data[NPD_TALK1ST] = other;
        for (int k = 1; k < 4; k++) {
            n.data[NPD_TALK1ST + k] = 0;
        }
    }
    n.flags = (n.flags & ~CF_SHUTUP) | (r.next(8) == 0 ? CF_SHUTUP : 0);
    if (r.next(3) == 0) { /* a kill list, maybe with the player on it */
        for (int k = CHD_ENEMY1ST; k <= CHD_ENEMYZZZ; k++) {
            n.data[k] = r.next(3) ? 0 : r.range(1, MAXCHARS - 1) | (r.range(0, 3) << 16);
        }
        if (r.next(2)) {
            n.data[CHD_ENEMY1ST + r.next(12)] = pa | (Character(pa).identity() << 16);
        }
    }

    if (r.next(3) == 0) { /* shouts for help when hurt */
        n.data[NPD_SHOUTCODE] = r.range(1, 3);
        n.data[NPD_SHOUTTIME] = 0;
    }
    if (r.next(3) == 0) {
        n.a_hp = n.hp[5] * r.range(200, 1000);
    }
    if (warns || r.next(2)) {
        carry_uniques(r, pa, uniques, warns ? 1 + r.next(3) : r.next(4));
        n.data[NPD_GREETTIME2] = 0;
    }

    /* the player walks about near it */
    world.chars[pa].goto_x = n.x + r.range(-5, 5);
    world.chars[pa].goto_y = n.y + r.range(-5, 5);
    run_ticks(both, 30 + r.next(30));
    world.chars[pa].goto_x = 0;
    fold_all(d, both, l);

    for (int type : messages) {
        int dat1 = r.next(6) ? pa : other;
        int dat2 = type == NT_SHOUT && r.next(2) ? (int)n.data[NPD_HELPCODE] : r.range(0, 40);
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
        int temp = k == 0 ? (int)n.data[NPD_WANTITEM] : k == 1 ? 1 + r.next(200) : 0;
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
        world.chars[pa].a_hp = world.chars[pa].hp[5] * 1000;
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
    d.add(npc_is_enemy(npc, pa));
    d.add(npc_list_enemies(npc, pa));
    if (r.next(2)) {
        d.add(npc_remove_enemy(npc, pa));
        d.add(npc_is_enemy(npc, pa));
    }
    fold_all(d, both, l);
    world.chars[pa].a_hp = world.chars[pa].hp[5] * 1000;
}

/* npc among others of its group (some hurt), the player fighting one of
   them, close to npc or farther away */
void group_scene(Digest &d, Rng &r, int npc, int pa, Listener &l)
{
    int group = world.chars[npc].data[CHD_GROUP];
    std::vector<int> scene = {npc, pa};
    for (int cn = 1; cn < MAXCHARS && scene.size() < 6; cn++) {
        if (cn != npc && world.chars[cn].used == USE_ACTIVE && is_npc(cn) && world.chars[cn].data[CHD_GROUP] == group &&
            !world.chars[cn].data[NPD_SPECIAL]) {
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
            c.a_hp = c.hp[5] * r.range(150, 1000);
        }
        int victim = scene[2 + r.next((int)scene.size() - 2)];
        lift(pa);
        stand(pa, x + (round & 1 ? 1 : r.range(3, 7)), y);
        world.chars[pa].a_hp = world.chars[pa].hp[5] * 1000;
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
    CHECK(d.h == 3536475931663667473ULL);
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
            int copies = world.char_templates[t].data[NPD_SPECIALSUB] == NSS_UNIQUEWARN ? 5 : 2;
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
                world.chars[cn].data[NPD_SPECIAL]) {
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
            gc->data[CHD_MASTER] = litan;
            gc->data[CHD_TALKATIVE] = k & 1 ? -10 : -11;
            gc->data[NPD_NOSEEMASTER] = world.globals->ticker + TICKS * 60;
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
            world.chars[litan].a_hp = world.chars[litan].hp[5] * 1000;
            world.chars[dorun].a_hp = world.chars[dorun].hp[5] * 1000;
            run_ticks(crowd, 60);
            fold_all(d, crowd, l);
        }
    });
    CHECK(d.h == 6726189530065706174ULL);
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
                    world.chars[npc].data[NPD_SPECIAL] = k == 0 ? 4 : k == 1 ? 99 : -1;
                } else {
                    world.chars[npc].data[NPD_SPECIALSUB] = k == 3 ? 6 : k == 4 ? 77 : -2;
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
    CHECK(d.h == 4786065563665188533ULL);
}
