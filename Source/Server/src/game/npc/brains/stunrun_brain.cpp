/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "core/server.h"
#include "game/npc/brain_data.h"
#include "game/npc/driver.h"
#include "game/npc/npc.h"
#include "game/npc/brains/stunrun_brain.h"
#include "app/game_log.h"

// NOTE: Even though we don't use the data[] array, we may only use it as it is used in driver.c, since a lot
//	 of other functions rely on the data in there being either absent or correct.

// data[0] to data[24] are safe to use:

// data[0] to data[19] are used to remember whom we saw last turn
// data[20] contains the last one who attacked us
// data[21] timer for above
// data[22] current state
// data[23] timer for staying at home (state 0)
// data[24] timer for moving slowly

// data[29] to data[41] are safe to use:

// data[30] to data[34] contain any members of the same group who got attacked last turn
// data[35] to data[39] timer for above
// data[40] number of runs we survived

// data[50] to data[70] are safe to use:
// data[50] to data[69]: timer for seen array

/* whom Grolmy remembers, each with the time it was last noted: noting one
   refreshes its time, or takes the first free place (none: forgotten) */
struct StunrunMemory {
    /* how many it can remember */
    int size;
    /* the one in place i, setting it, and setting its time */
    int (*who)(Npc npc, int i);
    void (*set_who)(Npc npc, int i, int v);
    void (*set_time)(Npc npc, int i, int v);
    void note(Npc npc, Character co) const;
};

void StunrunMemory::note(Npc npc, Character co) const
{
    int n;

    for (n = 0; n < size; n++) {
        if (who(npc, n) == co.nr()) {
            set_time(npc, n, globals()->ticker);
            return;
        }
    }

    for (n = 0; n < size; n++) {
        if (!who(npc, n)) {
            break;
        }
    }
    if (n < size) {
        set_who(npc, n, co.nr());
        set_time(npc, n, globals()->ticker);
    }
}

/* whom it saw (20) */
const StunrunMemory seen_memory{.size = 20,
                                .who = [](Npc npc, int i) -> int { return StunrunData(npc).seen(i); },
                                .set_who = [](Npc npc, int i, int v) { StunrunData(npc).set_seen(i, v); },
                                .set_time = [](Npc npc, int i, int v) { StunrunData(npc).set_seentime(i, v); }};

/* the group members it saw attacked (5) */
const StunrunMemory hurt_memory{.size = 5,
                                .who = [](Npc npc, int i) -> int { return StunrunData(npc).hurt(i); },
                                .set_who = [](Npc npc, int i, int v) { StunrunData(npc).set_hurt(i, v); },
                                .set_time = [](Npc npc, int i, int v) { StunrunData(npc).set_hurttime(i, v); }};

static int npc_stunrun_gotattack(Npc cn, Character co)
{
    seen_memory.note(cn, co);

    StunrunData(cn).set_attacker(co.nr());

    return 1;
}

static int npc_stunrun_seeattack(Npc cn, Character cc, Character co)
{
    if (cn.sees(co)) {
        seen_memory.note(cn, co);
        hurt_memory.note(cn, co);
    }
    if (cn.sees(cc)) {
        seen_memory.note(cn, cc);
        hurt_memory.note(cn, cc);
    }

    return 1;
}

static int npc_stunrun_see(Npc cn, Character co)
{
    if (!cn.sees(co)) {
        return 1; // processed it: we cannot see him, so ignore him
    }
    seen_memory.note(cn, co);

    return 1;
}

int StunrunBrain::on_got_hit(Npc npc, Character attacker, int) const
{
    return npc_stunrun_gotattack(npc, attacker);
}

int StunrunBrain::on_got_miss(Npc npc, Character attacker) const
{
    return npc_stunrun_gotattack(npc, attacker);
}

int StunrunBrain::on_see_hit(Npc npc, Character attacker, Character victim) const
{
    return npc_stunrun_seeattack(npc, attacker, victim);
}

int StunrunBrain::on_see_miss(Npc npc, Character attacker, Character victim) const
{
    return npc_stunrun_seeattack(npc, attacker, victim);
}

int StunrunBrain::on_see(Npc npc, Character other) const
{
    return npc_stunrun_see(npc, other);
}

int npc_check_target(int x, int y)
{
    int in, m;

    if (x < 1 || x >= MAPX) {
        return 0;
    }
    if (y < 1 || y >= MAPY) {
        return 0;
    }

    m = XY2M(x, y);

    if (((unsigned int)Tile(m)->flags & (MF_MOVEBLOCK | MF_NOMONST)) || Tile(m)->ch || Tile(m)->to_ch ||
        ((in = Tile(m)->it) && (Item(in)->flags & IF_MOVEBLOCK) && Item(in)->driver != IDR_DOOR)) {
        return 0;
    }

    return 1;
}

namespace {

/* one character Grolmy knows of this turn */
struct Seen {
    int co;
    int dist;
    int is_friend;
    int stun; /* how much it wants to stun it (0: not at all) */
    int help; /* how much it wants to help it */
};

/* what Grolmy makes of the turn: whom it saw, and how much it wants to flee, help and stun */
struct Situation {
    Seen seen[30];
    int count = 0;
    int flee = 0;
    int help = 0;
    int stun = 0;
};

/* whom it saw last turn (data 0-19): friends of its group may need help, others
   may be stunned, and every one near makes it want to stay away */
void size_up_the_seen(Npc npc, Situation &s)
{
    int n, co;

    for (n = 0; n < 20; n++) {
        if ((co = npc->npc_state.stunrun.seen[n]) && Character(co).sane()) {
            Seen &e = s.seen[s.count];
            if (Character(co)->any.group == npc->any.group) {
                e.co = co;
                e.dist = npc.distance_to(Character(co));
                e.is_friend = 1;
                e.stun = 0;
                e.help = (Character(co)->a_hp < Character(co)->hp[ST_TOTAL] * 400);
                s.help = max(e.help, s.help);
                s.count++;
            } else {
                e.co = co;
                e.dist = npc.distance_to(Character(co));
                e.is_friend = 0;
                if (!Character(co).has_spell(SK_STUN)) {
                    e.stun = (npc->skill[SK_STUN][ST_TOTAL] * 12 > Character(co)->skill[SK_RESIST][ST_TOTAL] * 10);
                } else {
                    e.stun = 0;
                }
                s.stun = max(e.stun, s.stun);
                e.help = 0;
                if (e.dist < 6) {
                    s.flee++; // we dont like infights, try to stay away from enemies
                }
                if (e.dist < 4) {
                    s.flee++;
                }
                if (e.dist < 2) {
                    s.flee += 2;
                    if (e.stun) {
                        e.stun += 5;
                        s.stun = max(e.stun, s.stun);
                    }
                }
                s.count++;
            }
        }
    }
}

/* the members of its group that got attacked (data 30-34) want help more, the enemies that did it stunning */
void note_who_got_attacked(Npc npc, Situation &s)
{
    int n, m, co;

    for (n = 0; n < 5; n++) {
        if ((co = npc->npc_state.stunrun.hurt[n]) && Character(co).sane()) {
            for (m = 0; m < s.count; m++) {
                if (s.seen[m].co == co) {
                    if (Character(co)->any.group == npc->any.group) {
                        s.seen[m].help++;
                        s.help = max(s.seen[m].help, s.help);
                    } else {
                        if (s.seen[m].stun) {
                            s.seen[m].stun += 2;
                        }
                        s.stun = max(s.seen[m].stun, s.stun);
                    }
                    break;
                }
            }
        }
    }
}

/* whoever attacked it last: it wants to flee, and to stun him if it can */
void note_the_attacker(Npc npc, Situation &s)
{
    int m, co;

    if ((co = StunrunData(npc).attacker()) && Character(co).sane()) {
        s.flee += 5; // we dont like infights, try to flee if attacked
        for (m = 0; m < s.count; m++) {
            if (s.seen[m].co == co) {
                if (s.seen[m].stun) {
                    s.seen[m].stun += 5;
                } else {
                    s.flee += 2;
                }
                s.stun = max(s.seen[m].stun, s.stun);
                break;
            }
        }
        if (m == s.count) {
            Seen &e = s.seen[s.count];
            e.co = co;
            e.dist = npc.distance_to(Character(co));
            e.is_friend = 0;
            e.stun = (npc->skill[SK_STUN][ST_TOTAL] * 12 > Character(co)->skill[SK_RESIST][ST_TOTAL] * 10);
            if (e.stun) {
                e.stun += 5;
            } else {
                s.flee += 2;
            }
            s.stun = max(s.seen[m].stun, s.stun);
            e.help = 0;
            s.count++;
        }
    }
}

/* a tile three steps of a direction look at: x = x0 + nx * n + cx, y = y0 + ny * n + cy */
struct Probe {
    int nx, cx, ny, cy;
};

/* how bad a way is, looking one to four steps out: a blocked first tile costs 20, a blocked
   second as well costs 20 more, and a blocked third as well costs 10000 more and ends the
   look (the left and right ways look at (x -+ n, y - n) for the third tile: kept as it was) */
int blocked_ahead(Npc npc, const Probe (&p)[3])
{
    int penalty = 0;

    for (int n = 1; n < 5; n++) {
        if (!npc_check_target(npc->x + p[0].nx * n + p[0].cx, npc->y + p[0].ny * n + p[0].cy)) {
            penalty -= 20;
            if (!npc_check_target(npc->x + p[1].nx * n + p[1].cx, npc->y + p[1].ny * n + p[1].cy)) {
                penalty -= 20;
                if (!npc_check_target(npc->x + p[2].nx * n + p[2].cx, npc->y + p[2].ny * n + p[2].cy)) {
                    penalty -= 10000;
                    break;
                }
            }
        }
    }
    return penalty;
}

const Probe probe_up[3] = {{0, 0, -1, 0}, {0, 1, -1, 0}, {0, -1, -1, 0}};
const Probe probe_down[3] = {{0, 0, 1, 0}, {0, 1, 1, 0}, {0, -1, 1, 0}};
const Probe probe_left[3] = {{-1, 0, 0, 0}, {-1, 0, 0, 1}, {-1, 0, -1, 0}};
const Probe probe_right[3] = {{1, 0, 0, 0}, {1, 0, 0, 1}, {1, 0, -1, 0}};

/* a step to go to: the first of three tiles next to it that is free */
struct Step {
    int dx, dy;
};

const Step step_up[3] = {{0, -1}, {1, -1}, {-1, -1}};
const Step step_down[3] = {{0, 1}, {1, 1}, {-1, 1}};
const Step step_left[3] = {{-1, 0}, {-1, 1}, {-1, -1}};
const Step step_right[3] = {{1, 0}, {1, 1}, {1, -1}};

int step_to_first_free(Npc npc, const Step (&steps)[3])
{
    for (const Step &st : steps) {
        if (npc_check_target(npc->x + st.dx, npc->y + st.dy)) {
            npc->goto_x = npc->x + st.dx;
            npc->goto_y = npc->y + st.dy;
            return 1;
        }
    }
    return 0;
}

/* it runs from the others: away from the enemies, towards its friends, where there is room;
   hemmed in, it stuns whoever attacked it. Returns whether it did something */
int run_away(Npc npc, const Situation &s)
{
    int n, co, tmp, done = 0;
    int up = 0, down = 0, left = 0, right = 0; // directions to move in

    if (npc->a_end > 15000) {
        npc->mode = 2;
    } else {
        npc->mode = 1;
    }

    for (n = 0; n < s.count; n++) {
        if (!s.seen[n].is_friend) {
            if (s.seen[n].dist < 6) {
                tmp = -2000;
            } else {
                tmp = -1000;
            }
        } else {
            tmp = 150;
        }

        co = s.seen[n].co;
        if (Character(co)->x > npc->x) {
            right += tmp / (Character(co)->x - npc->x);
        }
        if (Character(co)->x < npc->x) {
            left += tmp / (npc->x - Character(co)->x);
        }
        if (Character(co)->y > npc->y) {
            down += tmp / (Character(co)->y - npc->y);
        }
        if (Character(co)->y < npc->y) {
            up += tmp / (npc->y - Character(co)->y);
        }
    }

    up += blocked_ahead(npc, probe_up);
    down += blocked_ahead(npc, probe_down);
    left += blocked_ahead(npc, probe_left);
    right += blocked_ahead(npc, probe_right);

    if (npc->dir == DX_UP) {
        up += 20;
    }
    if (npc->dir == DX_DOWN) {
        down += 20;
    }
    if (npc->dir == DX_LEFT) {
        left += 20;
    }
    if (npc->dir == DX_RIGHT) {
        right += 20;
    }

    if (!done && up >= down && up >= left && up >= right) {
        done = step_to_first_free(npc, step_up);
    }
    if (!done && down >= up && down >= left && down >= right) {
        done = step_to_first_free(npc, step_down);
    }
    if (!done && left >= up && left >= down && left >= right) {
        done = step_to_first_free(npc, step_left);
    }
    if (!done && right >= up && right >= down && right >= left) {
        done = step_to_first_free(npc, step_right);
    }

    if (!done) {
        if ((co = StunrunData(npc).attacker())) {
            npc->attack_cn = co;
            npc.try_spell(Character(co), SK_STUN);
            done = 1;
        }
    }
    return done;
}

/* the spells it casts on itself, the first that works */
int cast_on_itself(Npc npc)
{
    int done = npc.try_spell(npc, SK_BLESS);

    if (!done) {
        done = npc.try_spell(npc, SK_MSHIELD);
    }
    if (!done) {
        done = npc.try_spell(npc, SK_PROTECT);
    }
    if (!done) {
        done = npc.try_spell(npc, SK_ENHANCE);
    }
    return done;
}

/* stuns (or else curses) the one it most wants to stun, the nearest on a tie */
int stun_the_best_target(Npc npc, const Situation &s)
{
    int n, m, tmp, done = 0;

    for (m = n = tmp = 0; n < s.count; n++) {
        if (s.seen[n].stun > tmp || (s.seen[n].stun && s.seen[n].stun == tmp && s.seen[n].dist < s.seen[m].dist)) {
            tmp = s.seen[n].stun;
            m = n;
        }
    }
    if (tmp > 0) {
        done = npc.try_spell(Character(s.seen[m].co), SK_STUN);
        if (!done) {
            done = npc.try_spell(Character(s.seen[m].co), SK_CURSE);
        }
        StunrunData(npc).set_slowtime(globals()->ticker);
    }
    return done;
}

/* heals, blesses, protects or enhances the friend it most wants to help, the nearest on a tie */
int help_the_best_friend(Npc npc, const Situation &s)
{
    int n, m, tmp, done = 0;

    for (m = n = tmp = 0; n < s.count; n++) {
        if (s.seen[n].help > tmp || (s.seen[n].help && s.seen[n].help == tmp && s.seen[n].dist < s.seen[m].dist)) {
            if (!Character(s.seen[n].co).has_spell(SK_BLESS) ||
                Character(s.seen[n].co)->a_hp < Character(s.seen[n].co)->hp[ST_TOTAL] * 400) {
                tmp = s.seen[n].help;
                m = n;
            }
        }
    }
    if (tmp > 0) {
        if (Character(s.seen[m].co)->a_hp < Character(s.seen[m].co)->hp[ST_TOTAL] * 400) {
            done = npc.try_spell(Character(s.seen[m].co), SK_HEAL);
        }
        if (!done) {
            done = npc.try_spell(Character(s.seen[m].co), SK_BLESS);
        }
        if (!done) {
            done = npc.try_spell(Character(s.seen[m].co), SK_PROTECT);
        }
        if (!done) {
            done = npc.try_spell(Character(s.seen[m].co), SK_ENHANCE);
        }
        StunrunData(npc).set_slowtime(globals()->ticker);
    }
    return done;
}

/* state 0, staying at home: after an hour, and when nobody else is in the home area, it sets out */
void stay_at_home(Npc npc)
{
    int in, co, tmp;

    if (StunrunData(npc).state() == 0) // staying at home
    {
        if ((in = npc.hand().item().nr())) {
            npc.hand().clear();
            Item(in)->used = USE_EMPTY;
        }
        if (StunrunData(npc).hometime() == 0) {
            StunrunData(npc).set_hometime(globals()->ticker); // init
        }
        if (StunrunData(npc).hometime() + hours(1) < globals()->ticker) {
            int x, y;

            for (y = 322, tmp = 0; y <= 332 && !tmp; y++) {
                for (x = 212; x <= 232 && !tmp; x++) {
                    if ((co = Tile::at(x, y)->ch) && Character(co)->any.group != npc->any.group) {
                        tmp = 1;
                    }
                }
            }
            if (!tmp) {
                StunrunData(npc).set_state(1); // set state for moving towards entry
            }
            StunrunData(npc).set_hometime(globals()->ticker);
        }
    }
}

/* state 1, moving towards the entry (with the key in its hand), slowly until it is out of the home area */
void walk_to_the_entry(Npc npc)
{
    int in;

    if (StunrunData(npc).state() == 1 &&
        globals()->ticker > StunrunData(npc).slowtime() + seconds(10)) // moving towards entry
    {
        if (npc.hand().empty()) {
            in = Item::create_or_log(IT_GROLMLABKEY, "walk_to_the_entry").nr();
            if (in) {
                npc.hand().hold(Item(in));
                Item(in)->carried = npc.nr();
            }
        }
        if (abs(npc->x - 264) + abs(npc->y - 317) < 20) {
            StunrunData(npc).set_state(2);
            StunrunData(npc).set_hometime(globals()->ticker);
        } else {
            if (npc_check_target(264, 317)) {
                npc->goto_x = 264;
                npc->goto_y = 317;
            } else if (npc_check_target(265, 318)) {
                npc->goto_x = 265;
                npc->goto_y = 318;
            }
            if (npc->x > 232) {
                StunrunData(npc).set_slowtime(globals()->ticker);
            } else {
                StunrunData(npc).set_slowtime(0);
            }
        }
    }
}

/* state 2, moving towards home: a run is survived when it gets there */
void walk_home(Npc npc)
{
    if (StunrunData(npc).state() == 2) // moving towards home
    {
        if (abs(npc->x - 217) + abs(npc->y - 349) < 3) {
            StunrunData(npc).set_state(0);
            StunrunData(npc).set_hometime(globals()->ticker);
            StunrunData(npc).set_runs(StunrunData(npc).runs() + 1);
        } else {
            npc->goto_x = 217;
            npc->goto_y = 349;
        }
    }
}

/* what it saw, what it saw hit and who attacked it is forgotten after two seconds */
void forget_the_old(Npc npc)
{
    int n;

    for (n = 0; n < 20; n++) {
        if (npc->npc_state.stunrun.seen_time[n] + seconds(2) < globals()->ticker) {
            npc->npc_state.stunrun.seen[n] = 0; // erase all chars we saw
        }
    }
    for (n = 0; n < 5; n++) {
        if (npc->npc_state.stunrun.hurt_time[n] + seconds(2) < globals()->ticker) {
            npc->npc_state.stunrun.hurt[n] = 0; // erase all fellows that got hit
        }
    }
    if (StunrunData(npc).attacktime() + seconds(2) < globals()->ticker) {
        StunrunData(npc).set_attacker(0); // forget who hit us
    }
}

} // namespace

int StunrunBrain::high(Npc npc) const
{
    Situation s;
    int done = 0;

    npc->any.awake = minutes(1);

    size_up_the_seen(npc, s);
    note_who_got_attacked(npc, s);
    note_the_attacker(npc, s);

    if (npc->a_mana < npc->mana[ST_TOTAL] * 125) {
        s.stun -= 3;
        s.help -= 3;
        s.flee++;
    }

    // reset former orders
    npc->use_nr = 0;
    npc->skill_nr = 0;
    npc->attack_cn = 0;
    npc->goto_x = 0;
    npc->goto_y = 0;
    npc->misc_action = 0;
    npc->cerrno = 0;

    if (npc->a_hp < npc->hp[ST_TOTAL] * 666) {
        s.flee += 5;
    }

    if (!done && npc->a_hp < npc->hp[ST_TOTAL] * 666) {
        done = npc.try_spell(npc, SK_HEAL);
    }

    if (npc->a_end > 15000) {
        npc->mode = 1;
    } else {
        npc->mode = 0;
    }

    if (!done && s.flee > 1 && s.flee >= s.help && s.flee >= s.stun) {
        done = run_away(npc, s);
    }

    if (!done) {
        done = cast_on_itself(npc);
    }

    if (!done && s.stun > 1 && s.stun >= s.help) {
        done = stun_the_best_target(npc, s);
    }

    if (!done && s.help > 0) {
        done = help_the_best_friend(npc, s);
    }

    if (!done) {
        stay_at_home(npc);
        walk_to_the_entry(npc);
        walk_home(npc);
    }

    forget_the_old(npc);
    return 0;
}

void StunrunBrain::low(Npc) const
{
    ;
}
