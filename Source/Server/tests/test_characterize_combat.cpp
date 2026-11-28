/*
 * Characterisation tests for combat: attacks, who may attack whom, hurting,
 * deaths (NPC bodies, a player's body and what it keeps), experience and
 * new ranks, fleeing. Recorded on the code before it moved into classes;
 * see test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "core/funcs.h"
#include "app/game.h"
#include "app/app.h"

#include "characterize.h"

namespace {

/* a fake connection on player[nr] that collects what its character is told */
struct Listener {
    int nr;
    Connection &c;
    bool own;
    int cn = 0;

    explicit Listener(int n) : nr(n), c(player[n]), own(!player[n].tbuf)
    {
        if (own) {
            c.allocate();
        }
        c.sock = 1000000; /* "connected": nothing here reads or writes it */
        c.tptr = 0;
        c.iptr = c.optr = 0;
    }
    void attach(int who)
    {
        cn = who;
        c.usnr = who;
        world.chars[who].player = nr;
    }
    void fold(Digest &d)
    {
        for (int i = 0; i < c.tptr; i++) {
            d.add(c.tbuf[i]);
        }
        c.tptr = 0;
        c.iptr = c.optr = 0;
    }
    ~Listener()
    {
        if (cn) {
            world.chars[cn].player = 0;
        }
        c.usnr = 0;
        c.sock = 0;
        c.tptr = 0;
        c.iptr = c.optr = 0;
        if (own) {
            free(c.tbuf);
            free(c.obuf);
            c.tbuf = c.obuf = nullptr;
        }
    }
};

bool free_tile(int m)
{
    return !world.map[m].ch && !world.map[m].to_ch && !world.map[m].it &&
           !(world.map[m].flags & (MF_MOVEBLOCK | MF_NOFIGHT | MF_ARENA | MF_TAVERN | MF_DEATHTRAP | MF_NOMAGIC));
}

/* put cn (a logged-out player, say) on a free tile near (x, y), by hand */
void stand(int cn, int x, int y)
{
    for (int r = 0; r < 20; r++) {
        for (int yy = y - r; yy <= y + r; yy++) {
            for (int xx = x - r; xx <= x + r; xx++) {
                if (xx < 2 || yy < 2 || xx >= MAPX - 2 || yy >= MAPY - 2) {
                    continue;
                }
                int m = xx + yy * MAPX;
                if (free_tile(m)) {
                    world.chars[cn].used = USE_ACTIVE;
                    world.chars[cn].x = world.chars[cn].tox = xx;
                    world.chars[cn].y = world.chars[cn].toy = yy;
                    world.map[m].ch = cn;
                    return;
                }
            }
        }
    }
    FAIL("no free tile near ", x, ",", y);
}

/* put cn exactly on tile m (whoever stands there steps aside), else near it */
void stand_on(int cn, int m)
{
    if (int other = world.map[m].ch; other && other != cn && world.chars[other].x + world.chars[other].y * MAPX == m) {
        world.map[m].ch = 0;
        stand(other, m % MAPX + 8, m / MAPX);
    }
    if (!world.map[m].ch && !world.map[m].to_ch && !(world.map[m].flags & MF_MOVEBLOCK)) {
        world.chars[cn].used = USE_ACTIVE;
        world.chars[cn].x = world.chars[cn].tox = m % MAPX;
        world.chars[cn].y = world.chars[cn].toy = m / MAPX;
        world.map[m].ch = cn;
        return;
    }
    stand(cn, m % MAPX, m / MAPX);
}

/* move cn (standing on the map) next to co if there is room: true if moved */
bool move_next_to(int cn, int co)
{
    int m = world.chars[co].x + world.chars[co].y * MAPX;
    for (int o : {1, -1, MAPX, -MAPX, 2, -2, 2 * MAPX, -2 * MAPX}) {
        if (!world.map[m + o].ch && !world.map[m + o].to_ch && !(world.map[m + o].flags & MF_MOVEBLOCK)) {
            int old = world.chars[cn].x + world.chars[cn].y * MAPX;
            if (world.map[old].ch == (unsigned)cn) {
                world.map[old].ch = 0;
            }
            world.chars[cn].x = world.chars[cn].tox = (m + o) % MAPX;
            world.chars[cn].y = world.chars[cn].toy = (m + o) / MAPX;
            world.map[m + o].ch = cn;
            return true;
        }
    }
    return false;
}

/* a tile with these flags (and none of the blocking ones) */
int tile_with(unsigned long long flags)
{
    for (int m = MAPX * 5; m < MAPX * (MAPY - 5); m++) {
        if ((world.map[m].flags & flags) == flags && !world.map[m].ch && !world.map[m].it &&
            !(world.map[m].flags & (MF_MOVEBLOCK | MF_TAVERN | MF_DEATHTRAP))) {
            return m;
        }
    }
    return 0;
}

std::vector<int> the_players(void)
{
    std::vector<int> out;
    for (int cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used != USE_EMPTY && (world.chars[cn].flags & CF_PLAYER)) {
            out.push_back(cn);
        }
    }
    return out;
}

void fold_char(Digest &d, int cn)
{
    fold_bytes(d, &world.chars[cn], sizeof(world.chars[cn]));
}

/* the effects in use, folded (type, place, data) */
void fold_effects(Digest &d)
{
    for (int n = 1; n < MAXEFFECT; n++) {
        if (world.effects[n].used) {
            fold_bytes(d, &world.effects[n], sizeof(world.effects[n]));
        }
    }
}

} // namespace

TEST_CASE("rules: attacks: hit chances, damage, bonuses, surround hits and hitting back")
{
    OpenWorld w;
    Digest d;
    Rng r(0xa77ac);

    ensure_see_map();
    game().item_pool.init();
    srandom(31);
    std::vector<int> npcs = chars_where(is_npc, 300);
    REQUIRE(npcs.size() == 300);
    int hits = 0, misses = 0, surround = 0, deaths = 0, refused = 0;

    capture_stderr([&] {
        for (int round = 0; round < 12; round++) {
            for (size_t i = 0; i + 1 < npcs.size(); i += 2) {
                int cn = npcs[i], co = npcs[i + 1];
                if (world.chars[cn].used != USE_ACTIVE || world.chars[co].used != USE_ACTIVE ||
                    (world.chars[cn].flags & CF_BODY) || (world.chars[co].flags & CF_BODY)) {
                    continue;
                }
                struct character &a = world.chars[cn];
                struct character &v = world.chars[co];
                for (int sk : {SK_HAND, SK_KARATE, SK_SWORD, SK_DAGGER, SK_AXE, SK_STAFF, SK_TWOHAND}) {
                    a.skill[sk][5] = r.range(0, 120);
                    v.skill[sk][5] = r.range(0, 120);
                }
                if (r.next(4) == 0) { /* even fighters */
                    for (int sk : {SK_HAND, SK_KARATE, SK_SWORD, SK_DAGGER, SK_AXE, SK_STAFF, SK_TWOHAND}) {
                        v.skill[sk][5] = a.skill[sk][5];
                    }
                }
                if (r.next(3)) { /* face to face, or from the side or back */
                    move_next_to(co, cn);
                }
                for (int m = 0; m < 4; m++) {
                    v.enemy[m] = r.next(3) == 0 ? npcs[r.next(300)] : 0;
                }
                int shield = 0;
                if (r.next(4) == 0) {
                    shield = STATS_ITEM1 + 500 + (int)(i % 64);
                    craft_item(shield, r, SK_MSHIELD, IF_SPELL);
                    world.items[shield].active = r.range(1, 30000);
                    world.items[shield].carried = co;
                    v.spell[r.next(20)] = shield;
                }
                a.weapon = r.range(0, 60);
                a.attrib[AT_STREN][5] = r.range(0, 120);
                v.armor = r.range(0, 40);
                v.a_hp = r.next(4) == 0 ? r.range(0, 20000) : v.hp[5] * 1000;
                v.luck = r.next(3) == 0 ? r.range(-3000, 3000) : 0;
                a.luck = r.next(3) == 0 ? r.range(-3000, 0) : 0;
                v.dir = r.range(1, 8);
                v.stunned = r.next(5) == 0;
                v.attack_cn = r.next(2) ? cn : 0;
                v.gethit_dam = r.next(4) == 0 ? r.range(1, 20) : 0;
                unsigned long long vf = v.flags & ~(CF_STONED | CF_IMMORTAL);
                v.flags = vf | (r.next(25) == 0 ? CF_STONED : 0) | (r.next(15) == 0 ? CF_IMMORTAL : 0);
                world.globals->flags =
                        (world.globals->flags & ~GF_MAYHEM) | (r.next(6) == 0 ? (unsigned)GF_MAYHEM : 0u);
                a.skill[SK_SURROUND][0] = r.next(2) ? r.range(1, 50) : 0;
                a.skill[SK_SURROUND][5] = r.range(0, 120);
                a.current_enemy = r.next(2) ? co : 0;
                /* the neighbours: some attack cn */
                int m = a.x + a.y * MAPX;
                std::vector<int> around;
                for (int o : {1, -1, MAPX, -MAPX}) {
                    int cc = world.map[m + o].ch;
                    if (cc && cc != cn && cc != co) {
                        around.push_back(cc);
                        world.chars[cc].attack_cn = r.next(2) ? cn : world.chars[cc].attack_cn;
                    }
                }
                int before = v.a_hp;
                bool was_dead = v.flags & CF_BODY;

                Character(cn).attack(Character(co), r.next(3) != 0);

                hits += v.a_hp < before;
                misses += v.a_hp == before;
                deaths += !was_dead && (v.flags & CF_BODY);
                refused += a.cerrno == ERR_FAILED;
                fold_char(d, cn);
                fold_char(d, co);
                for (int cc : around) {
                    surround += world.chars[cc].a_hp != world.chars[cc].hp[5] * 1000;
                    fold_char(d, cc);
                }
                d.add((long long)world.map[v.x + v.y * MAPX].flags);
                if (shield) {
                    d.add(world.items[shield].used);
                    d.add(world.items[shield].active);
                    d.add(world.items[shield].power);
                    d.add(world.items[shield].armor[1]);
                    for (int n = 0; n < 20; n++) {
                        if (v.spell[n] == (unsigned)shield) {
                            v.spell[n] = 0;
                        }
                    }
                    world.items[shield].used = USE_EMPTY;
                }
            }
        }

        /* players: pb is hit, pa hits NPCs and tries to hit pb */
        std::vector<int> pl = the_players();
        REQUIRE(pl.size() >= 2);
        int pa = pl[0], pb = pl[1];
        Listener la(MAXPLAYER - 1), lb(MAXPLAYER - 2);
        stand(pa, world.chars[npcs[4]].x, world.chars[npcs[4]].y); /* near each other: they hear the blows */
        stand(pb, world.chars[npcs[4]].x, world.chars[npcs[4]].y);
        la.attach(pa);
        lb.attach(pb);
        for (int round = 0; round < 2000; round++) {
            int x = npcs[r.next(300)];
            if (world.chars[x].used != USE_ACTIVE || (world.chars[x].flags & CF_BODY) || x == pa || x == pb) {
                continue;
            }
            int body = 0;
            for (int cc = 1; cc < MAXCHARS; cc++) {
                if (world.chars[cc].used == USE_EMPTY) {
                    body = cc;
                    break;
                }
            }
            for (int who : {pa, pb}) {
                struct character &c = world.chars[who];
                c.luck = r.next(2) ? r.range(-3000, 0) : r.range(0, 400);
                c.dir = r.range(1, 8);
                c.armor = r.range(0, 30);
                c.kindred = (c.kindred & ~KIN_PURPLE) | (r.next(2) ? KIN_PURPLE : 0);
                c.attack_cn = r.next(2) ? x : 0;
                for (int sk : {SK_HAND, SK_KARATE, SK_SWORD}) {
                    c.skill[sk][5] = r.range(1, 120);
                }
            }
            world.chars[x].skill[SK_MEDIT][0] = r.next(2) ? 0 : 10;
            int k = r.next(4);
            if (k == 0) { /* an NPC attacks pb; pa is close enough to hear it */
                move_next_to(pa, pb);
                if (r.next(2)) {
                    move_next_to(x, pb);
                }
                world.chars[pb].a_hp = r.range(500, 60000);
                Character(x).attack(Character(pb), 1);
            } else if (k == 1) { /* pa attacks an NPC, maybe blessed, where fighting is allowed */
                if (world.map[world.chars[x].x + world.chars[x].y * MAPX].flags & MF_NOFIGHT) {
                    continue;
                }
                move_next_to(pa, x);
                world.chars[x].a_hp = r.range(0, 4000);
                for (int n = 0; n < 3; n++) {
                    int in = STATS_ITEM1 + 600 + n;
                    craft_item(in, r, n == 0 ? SK_BLESS : n == 1 ? SK_PROTECT : SK_ENHANCE, IF_SPELL);
                    world.items[in].carried = x;
                    world.chars[x].spell[17 + n] = r.next(2) ? in : 0;
                }
                Character(pa).attack(Character(x), 1);
                for (int n = 0; n < 3; n++) {
                    world.chars[x].spell[17 + n] = 0;
                }
            } else if (k == 2) { /* pa tries to attack pb */
                Character(pa).attack(Character(pb), 0);
            } else { /* a blow, blast, holy water or a hit back on pb */
                world.chars[pb].a_hp = r.range(500, 60000);
                Character(pb).hurt(Character(r.next(5) ? x : 0), r.range(0, 60), r.next(4));
            }
            fold_char(d, pa);
            fold_char(d, pb);
            fold_char(d, x);
            la.fold(d);
            lb.fold(d);
            if (body && world.chars[body].used != USE_EMPTY && (world.chars[body].flags & CF_BODY)) {
                game().map.remove(Character(body));
                god_destroy_items(body);
                world.chars[body].used = USE_EMPTY;
            }
        }
    });
    d.add(random());
    MESSAGE("hits ", hits, ", misses ", misses, ", deaths ", deaths, ", refused ", refused, ", hurt around ", surround);
    CHECK(hits > 100);
    CHECK(misses > 100);
    CHECK(deaths > 10);
    MESSAGE("digest ", d.h);
    CHECK(d.h == 8495746362731772293ULL);
}

TEST_CASE("rules: who may attack whom, and who remembers an attack on a player")
{
    OpenWorld w;
    Digest d;

    ensure_see_map();
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 2);
    int pa = pl[0], pb = pl[1];
    std::vector<int> npcs = chars_where(is_npc, 6);
    int npc = npcs[0], comp_a = npcs[1], comp_b = npcs[2], god = npcs[3];
    Listener la(MAXPLAYER - 1), lb(MAXPLAYER - 2);
    la.attach(pa);
    lb.attach(pb);

    int plain = tile_with(0), nofight = tile_with(MF_NOFIGHT), arena = tile_with(MF_ARENA);
    REQUIRE(nofight);
    REQUIRE(arena);
    const int tiles[] = {plain, nofight, arena};

    /* the companions: comp_a follows pa, comp_b follows pb */
    world.chars[comp_a].temp = CT_COMPANION;
    world.chars[comp_a].data[CHD_MASTER] = pa;
    world.chars[comp_b].temp = CT_COMPANION;
    world.chars[comp_b].data[CHD_MASTER] = pb;

    struct character save_pa = world.chars[pa], save_pb = world.chars[pb];
    int allowed = 0, refused = 0;
    /* attackers: pa, pa's companion (dies or not), an NPC, an unsafe god NPC, a safe god pa, nobody, an
       unsafe god pa */
    for (int ak = 0; ak < 7; ak++) {
        for (int vk = 0; vk < 7; vk++) {
            for (int at = 0; at < 3; at++) {
                for (int vt = 0; vt < 3; vt++) {
                    for (int purple = 0; purple < 4; purple++) {
                        for (int rd : {0, 3, 4, -4}) {
                            world.chars[pa] = save_pa;
                            world.chars[pb] = save_pb;
                            world.chars[pa].player = la.nr;
                            world.chars[pb].player = lb.nr;
                            world.chars[pa].kindred =
                                    (world.chars[pa].kindred & ~KIN_PURPLE) | ((purple & 1) ? KIN_PURPLE : 0);
                            world.chars[pb].kindred = (world.chars[pb].kindred & ~(KIN_PURPLE | KIN_FEMALE)) |
                                                      ((purple & 2) ? KIN_PURPLE : 0) | (rd < 0 ? KIN_FEMALE : 0);
                            int ra = 8, rb = 8 + rd;
                            world.chars[pa].points_tot = Ranks::start[ra - 1];
                            world.chars[pb].points_tot = Ranks::start[rb - 1];
                            world.chars[comp_a].data[NPD_DIEAT] = ak == 2 ? 1000 : 0;
                            world.chars[comp_b].data[NPD_DIEAT] = vk == 2 ? 1000 : 0;
                            world.chars[god].flags = (world.chars[god].flags & ~(CF_GOD | CF_SAFE)) | CF_GOD;
                            /* 6: pa an unsafe god / pa itself as the victim */
                            int roles[7] = {pa, comp_a, comp_a, npc, god, 0, pa};
                            int vroles[7] = {pb, comp_b, comp_b, npc, god, 0, pa};
                            if (ak == 6) {
                                world.chars[pa].flags |= CF_GOD;
                            }
                            if (ak == 4) {
                                roles[4] = pa;
                                world.chars[pa].flags |= CF_GOD | CF_SAFE;
                            }
                            if (vk == 4 && ak != 4) {
                                vroles[4] = pb;
                                world.chars[pb].flags |= CF_GOD | (rd == 3 ? CF_SAFE : 0);
                            }
                            int cn = roles[ak], co = vroles[vk];
                            for (int who : {cn, co, pa, pb}) {
                                if (who) {
                                    int m = who == cn || who == pa ? tiles[at] : tiles[vt];
                                    world.chars[who].x = m % MAPX;
                                    world.chars[who].y = m / MAPX;
                                }
                            }
                            for (int msg = 0; msg < 2; msg++) {
                                int ok = Character(cn).may_attack(Character(co), msg);
                                d.add(ok);
                                ok ? allowed++ : refused++;
                                la.fold(d);
                            }
                            world.chars[pa].data[CHD_ATTACKTIME] = 0;
                            world.chars[pa].data[CHD_ATTACKVICT] = 0;
                            Character(cn).remember_pvp(Character(co));
                            Character(co).remember_pvp(Character(cn));
                            d.add(world.chars[pa].data[CHD_ATTACKTIME]);
                            d.add(world.chars[pa].data[CHD_ATTACKVICT]);
                            d.add(world.chars[pb].data[CHD_ATTACKTIME]);
                            d.add(world.chars[pb].data[CHD_ATTACKVICT]);
                            world.chars[pb].data[CHD_ATTACKTIME] = 0;
                            world.chars[pb].data[CHD_ATTACKVICT] = 0;
                            la.fold(d);
                            lb.fold(d);
                        }
                    }
                }
            }
        }
    }
    world.chars[pa] = save_pa;
    world.chars[pb] = save_pb;
    MESSAGE("allowed ", allowed, ", refused ", refused);
    CHECK(allowed > 1000);
    CHECK(refused > 1000);
    MESSAGE("digest ", d.h);
    CHECK(d.h == 14352551383474652101ULL);
}

TEST_CASE("rules: deaths: NPC bodies, a player's body and what it keeps, kill statistics, first kills, "
          "priests and shopkeepers")
{
    OpenWorld w;
    Digest d;
    Rng r(0xdead);

    ensure_see_map();
    game().item_pool.init();
    srandom(41);
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 2);
    int pa = pl[0], pb = pl[1];
    std::vector<int> npcs = chars_where(is_npc, 400);
    REQUIRE(npcs.size() == 400);
    int follower = npcs[0], usurper_body = npcs[1];
    Listener la(MAXPLAYER - 1), lb(MAXPLAYER - 2), lu(MAXPLAYER - 3);

    /* pa and pb stand near the first NPCs; the follower follows pa */
    stand(pa, world.chars[npcs[5]].x, world.chars[npcs[5]].y);
    stand(pb, world.chars[npcs[6]].x, world.chars[npcs[6]].y);
    la.attach(pa);
    lb.attach(pb);
    world.chars[follower].data[CHD_MASTER] = pa;
    int arena = tile_with(MF_ARENA);
    REQUIRE(arena);
    world.globals->mdyear = 3; /* the date of death */
    world.globals->mdday = 17;
    const int item_temps[] = {IT_LAGSCROLL, 1, 18, 100, 101, 102, 127, 131, 143, 144, 145};
    int npc_deaths = 0, player_deaths = 0, bodies = 0, kept = 0, dropped = 0;

    std::string err = capture_stderr([&] {
        /* NPCs die, killed by pa, the follower, another NPC or nobody */
        for (size_t i = 10; i < npcs.size(); i++) {
            int co = npcs[i];
            struct character &v = world.chars[co];
            if (v.used != USE_ACTIVE || (v.flags & CF_BODY)) {
                continue;
            }
            int k = r.next(4);
            int cn = k == 0 ? pa : k == 1 ? follower : k == 2 ? npcs[i - 1] : 0;
            if (cn && (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY))) {
                cn = 0;
            }
            int c2 = 0;
            switch (r.next(10)) {
            case 0:
                v.temp = CT_PRIEST;
                break;
            case 1:
                v.alignment = 10000;
                break;
            case 2:
                v.temp = CT_COMPANION;
                v.data[CHD_MASTER] = pb;
                world.chars[pb].data[CHD_COMPANION] = co;
                break;
            case 3:
                v.data[CHD_GROUP] = 27;
                break;
            case 4: /* usurped: the player goes back to their own body */
                v.flags |= CF_USURP;
                c2 = usurper_body;
                world.chars[c2].flags |= CF_CCP;
                v.data[CHD_USURP] = c2;
                lu.attach(co);
                break;
            case 5:
                if (cn) {
                    v.flags |= CF_LABKEEPER;
                    v.data[0] = r.next(2) ? cn : 0;
                    v.data[1] = v.x;
                    v.data[2] = v.y;
                }
                break;
            default:
                break;
            }
            v.flags ^= r.next(3) == 0 ? CF_RESPAWN : 0;
            world.chars[pa].enemy[r.next(4)] = co; /* the dead are no one's enemy */
            if (cn) {
                world.chars[cn].enemy[r.next(4)] = co;
            }
            if (r.next(3) == 0) { /* alignment near its limits */
                world.chars[pa].alignment = (r.next(2) ? 7490 : -7490) + r.range(-20, 20);
            }
            v.alignment = r.next(4) == 0 ? r.range(-5000, 5000) : v.alignment;
            v.monster_class = r.next(3) == 0 ? r.range(1, 40) : v.monster_class;
            v.points_tot = r.range(0, 3000000);
            world.chars[pa].kindred = (world.chars[pa].kindred & ~KIN_PURPLE) | (r.next(3) == 0 ? KIN_PURPLE : 0);
            world.chars[pa].points_tot = r.range(0, 3000000);
            if (r.next(3) == 0) { /* a spell, maybe a guardian angel */
                int in = STATS_ITEM1 + (int)(i % 64);
                craft_item(in, r, r.next(2) ? SK_WIMPY : SK_BLESS, IF_SPELL);
                world.items[in].power = r.range(0, 300);
                world.items[in].carried = co;
                v.spell[r.next(20)] = in;
            }

            Character(co).die(Character(cn));

            npc_deaths++;
            bodies += (v.flags & CF_BODY) != 0;
            fold_char(d, co);
            if (cn) {
                fold_char(d, cn);
            }
            fold_char(d, pa);
            fold_char(d, pb);
            if (c2) {
                fold_char(d, c2);
                d.add(player[lu.nr].usnr);
                lu.c.usnr = 0;
                world.chars[c2].player = 0;
                lu.cn = 0;
            }
            la.fold(d);
            lb.fold(d);
            lu.fold(d);
        }

        /* pb dies again and again, with things to lose */
        for (int round = 0; round < 400; round++) {
            struct character &v = world.chars[pb];
            int k = r.next(4);
            int cn = k == 0 ? pa : k == 1 ? follower : k == 2 ? npcs[7 + round % 300] : 0;
            if (cn && (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY))) {
                cn = 0;
            }
            /* stand somewhere, maybe in the arena or at the temple */
            game().map.remove(Character(pb));
            int place = r.next(4);
            if (place == 0) {
                stand(pb, arena % MAPX, arena / MAPX);
            } else if (place == 1) {
                stand_on(pb, v.temple_x + v.temple_y * MAPX);
            } else {
                int near = npcs[8 + round % 300];
                stand(pb, world.chars[near].x, world.chars[near].y);
            }
            v.flags = (v.flags & ~CF_GOD) | (r.next(8) == 0 ? CF_GOD : 0);
            v.gold = r.next(8) ? r.range(1, 100000) : 0;
            v.luck = r.range(-200, 200);
            v.hp[0] = r.next(3) == 0 ? r.range(54, 57) : r.range(40, 300); /* 55: 55 - 5 = 50 */
            v.mana[0] = r.next(3) == 0 ? r.range(54, 57) : r.range(40, 300);
            v.hp[3] = v.mana[3] = r.range(1, 4);
            v.points_tot = r.range(1000, 5000000);
            std::vector<int> things;
            for (int n = 0; n < 40; n++) {
                v.item[n] = 0;
                if (r.next(3) == 0) {
                    int in = god_create_item(item_temps[r.next(11)]);
                    if (in) {
                        world.items[in].carried = pb;
                        v.item[n] = in;
                        things.push_back(in);
                    }
                }
            }
            for (int n = 0; n < 20; n++) {
                v.worn[n] = 0;
                v.spell[n] = 0;
                if (r.next(4) == 0) {
                    int in = god_create_item(item_temps[r.next(11)]);
                    if (in) {
                        world.items[in].carried = pb;
                        v.worn[n] = in;
                        things.push_back(in);
                    }
                }
            }
            v.citem = 0;
            if (r.next(2)) {
                int in = god_create_item(item_temps[r.next(11)]);
                if (in) {
                    world.items[in].carried = pb;
                    v.citem = in;
                    things.push_back(in);
                }
            }
            if (r.next(3) == 0) {
                int in = STATS_ITEM1 + 100 + round % 300;
                craft_item(in, r, SK_WIMPY, IF_SPELL);
                world.items[in].power = r.range(0, 200);
                world.items[in].carried = pb;
                v.spell[r.next(20)] = in;
            }
            int body = 0;
            for (int cc = 1; cc < MAXCHARS; cc++) {
                if (world.chars[cc].used == USE_EMPTY) {
                    body = cc;
                    break;
                }
            }

            Character(pb).die(Character(cn));

            player_deaths++;
            fold_char(d, pb);
            fold_char(d, body);
            if (cn) {
                fold_char(d, cn);
            }
            for (int in : things) {
                d.add(world.items[in].used);
                d.add(world.items[in].carried);
                world.items[in].carried == (unsigned)body ? dropped++ : kept++;
            }
            la.fold(d);
            lb.fold(d);
            /* the body goes, so the slots don't run out */
            game().map.remove(Character(body));
            god_destroy_items(body);
            world.chars[body].used = USE_EMPTY;
        }
    });
    d.add((long long)world.globals->players_died);
    d.add((long long)world.globals->npcs_died);
    fold_effects(d);
    d.add(random());
    for (int in = STATS_ITEM1; in < STATS_ITEM1 + 700; in++) {
        world.items[in].used = USE_EMPTY;
    }
    MESSAGE("npc deaths ", npc_deaths, " (bodies ", bodies, "), player deaths ", player_deaths, ", kept ", kept,
            ", dropped ", dropped, ", stderr ", err.size());
    CHECK(npc_deaths > 300);
    CHECK(kept > 30);
    CHECK(dropped > 30);
    MESSAGE("digest ", d.h);
    CHECK(d.h == 10881651698856693716ULL);
}

TEST_CASE("rules: experience: shares in a group, followers, rank scaling, new ranks and their announcement; "
          "fleeing; fight skills")
{
    OpenWorld w;
    Digest d;
    Rng r(0xe4e4);

    ensure_see_map();
    game().item_pool.init();
    srandom(43);
    std::vector<int> pl = the_players();
    REQUIRE(pl.size() >= 2);
    int pa = pl[0], pb = pl[1];
    std::vector<int> npcs = chars_where(is_npc, 200);
    REQUIRE(npcs.size() == 200);
    int follower = npcs[0];
    Listener la(MAXPLAYER - 1), lb(MAXPLAYER - 2);
    stand(pa, world.chars[npcs[5]].x, world.chars[npcs[5]].y);
    stand(pb, world.chars[pa].x + 1, world.chars[pa].y);
    la.attach(pa);
    lb.attach(pb);
    world.chars[follower].data[CHD_MASTER] = pa;
    const int kindreds[] = {KIN_TEMPLAR,  KIN_ARCHTEMPLAR, KIN_MERCENARY,
                            KIN_SORCERER, KIN_WARRIOR,     KIN_SEYAN_DU,
                            KIN_HARAKIM,  KIN_ARCHHARAKIM, 0};

    std::string err = capture_stderr([&] {
        for (int round = 0; round < 300; round++) {
            /* the group: pa and pb in each other's group, or not */
            for (int n = 1; n < 10; n++) {
                world.chars[pa].data[n] = 0;
                world.chars[pb].data[n] = 0;
            }
            if (r.next(3)) {
                world.chars[pa].data[r.range(1, 9)] = pb;
                if (r.next(4)) {
                    world.chars[pb].data[r.range(1, 9)] = pa;
                }
            }
            for (int who : {pa, pb}) {
                struct character &c = world.chars[who];
                c.kindred = (c.kindred & KIN_FEMALE) | kindreds[r.next(9)] | (r.next(4) == 0 ? KIN_PURPLE : 0);
                c.points_tot = r.next(3) == 0 ? Ranks::start[r.next(RANKS - 1)] - r.range(0, 30) : r.range(0, 8e7);
                c.points = r.range(0, 1000);
                c.data[CHD_RANKBONUS] = r.next(2) ? Ranks::rank_of(c.points_tot) : r.range(0, 23);
            }
            world.chars[follower].points_tot = r.range(0, 8e7);
            world.chars[follower].data[NPD_EXP] = 0;
            int cn = r.next(4) == 0 ? follower : r.next(2) ? pa : npcs[1 + r.next(100)];
            int p = r.next(20) == 0 ? -5 : r.range(0, 100000);
            int rank = r.range(-1, 25);
            int gflag = r.next(2);

            Character(cn).give_exp(p, gflag, rank);

            fold_char(d, pa);
            fold_char(d, pb);
            fold_char(d, cn);
            fold_char(d, follower);
            la.fold(d);
            lb.fold(d);
            world.chars[pa].hp[1] = world.chars[pb].hp[1] = 0;
            world.chars[pa].end[1] = world.chars[pb].end[1] = 0;
            world.chars[pa].mana[1] = world.chars[pb].mana[1] = 0;
        }

        /* fleeing from up to four enemies */
        for (int round = 0; round < 3000; round++) {
            int cn = npcs[r.next(200)];
            struct character &c = world.chars[cn];
            for (int m = 0; m < 4; m++) {
                int co = r.next(2) ? npcs[r.next(200)] : 0;
                c.enemy[m] = co;
                if (co) {
                    world.chars[co].current_enemy = r.next(4) ? cn : 0;
                    world.chars[co].attack_cn = r.next(4) ? cn : 0;
                    world.chars[co].skill[SK_PERCEPT][5] = r.range(1, 120); /* [5] is at least 1 in the game */
                }
            }
            c.escape_timer = r.next(4) == 0 ? r.range(1, 18) : 0;
            c.skill[SK_STEALTH][5] = r.range(0, 120);
            if (c.enemy[0] == cn || c.enemy[1] == cn || c.enemy[2] == cn || c.enemy[3] == cn) {
                continue; /* fleeing from oneself: not a case the game has */
            }
            d.add(Character(cn).can_flee());
            fold_bytes(d, c.enemy, sizeof(c.enemy));
            d.add(c.escape_timer);
        }

        /* fight skills by weapon kind */
        const unsigned long long wp[] = {IF_WP_SWORD, IF_WP_DAGGER, IF_WP_AXE, IF_WP_STAFF, IF_WP_TWOHAND, 0};
        for (int round = 0; round < 60; round++) {
            int cn = npcs[round];
            int old = world.chars[cn].worn[WN_RHAND];
            int in = STATS_ITEM1 + round;
            craft_item(in, r, 1, IF_TAKE | wp[round % 6]);
            for (int sk : {SK_HAND, SK_KARATE, SK_SWORD, SK_DAGGER, SK_AXE, SK_STAFF, SK_TWOHAND}) {
                world.chars[cn].skill[sk][5] = r.range(0, 120);
            }
            world.chars[cn].worn[WN_RHAND] = round % 7 == 6 ? 0 : in;
            d.add(Character(cn).fight_skill());
            d.add(Character(cn).score());
            world.chars[cn].worn[WN_RHAND] = old;
            world.items[in].used = USE_EMPTY;
        }

        /* sense magic over corpses */
        const int carried[] = {700, 175, 101, 449, 1, 18};
        for (int round = 0; round < 400; round++) {
            int co = npcs[round % 200];
            int old[3];
            for (int n = 0; n < 3; n++) { /* made-up magic things in its pack */
                old[n] = world.chars[co].item[n];
                int in = STATS_ITEM1 + 700 + n;
                craft_item(in, r, carried[r.next(6)], r.next(4) ? IF_MAGIC : 0);
                world.items[in].carried = co;
                world.chars[co].item[n] = in;
            }
            world.chars[pa].skill[SK_SENSE][5] = r.range(0, 200);
            Character(pa).sense_corpse(Character(co), "You see %s.\n");
            la.fold(d);
            for (int n = 0; n < 3; n++) {
                world.chars[co].item[n] = old[n];
                world.items[STATS_ITEM1 + 700 + n].used = USE_EMPTY;
            }
        }
    });
    d.add((long long)std::hash<std::string>()(err));
    d.add(random());
    MESSAGE("digest ", d.h);
    CHECK(d.h == 12564190821566700459ULL);
}
