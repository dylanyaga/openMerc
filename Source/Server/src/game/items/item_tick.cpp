/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Item ageing, damage to worn items, expiry and the per-tick item sweep (ItemTicker, item_ticker.h). */

#include <iterator>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "core/helper.h"
#include "game/items/item_data.h"
#include "game/items/item_pentagram.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"
#include "app/game.h"
#include "game/items/item_ticker.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

namespace {

/* the last step of wear: with it the item is gone */
constexpr int WORN_OUT = 5;

/* what a step of wear leaves of an armor or weapon value: so much less, unless it is down to `least` already */
int after_wear(int value, int least, int less)
{
    return value > least ? max(value - less, 0) : value;
}

} // namespace

bool Item::step_down() const
{
    const Item it = *this;
    const int on = it.on();

    if ((it->max_age[on] && it->current_age[on] > it->max_age[on]) ||
        (it->max_damage && it->current_damage > it->max_damage)) {
        it->flags |= IF_UPDATE;
        it->current_damage = 0;
        it->current_age[0] = 0;
        it->current_age[1] = 0;
        it->damage_state++;
        it->value /= 2;

        const int least = max(0, 4 - it->damage_state);
        for (int n = 0; n < 2; n++) {
            if (it->damage_state > 1) {
                it->armor[n] = after_wear(it->armor[n], least, 1);
                it->weapon[n] = after_wear(it->weapon[n], least * 2, 2);
            }
            if (it->max_age[n]) {
                it->sprite[n]++;
            }
        }
        return true;
    }

    /* what has no age is gone in one step after half an hour, a lag scroll after two minutes */
    if (!it->max_age[on] &&
        (it->current_age[on] > minutes(30) || (it->temp == IT_LAGSCROLL && it->current_age[on] > minutes(2)))) {
        it->damage_state = WORN_OUT;
        return true;
    }
    return false;
}

namespace {

/* what the bearer is told at each step that a fight wears his item down, and in which colour (0 red, 1 green) */
constexpr struct {
    int font;
    const char *text;
} BLOW_STEPS[] = {{1, ""},
                  {1, "The %s you are using is showing signs of use.\n"},
                  {1, "The %s you are using was slightly damaged.\n"},
                  {1, "The %s you are using was damaged.\n"},
                  {0, "The %s you are using was badly damaged.\n"},
                  {0, "The %s you were using was destroyed.\n"}};

/* a blow wears the item down, if it can; true: a step further, and cn was told (the last one destroyed it) */
bool damaged(Character cn, Item it, int dam)
{
    if (!it || !it->max_damage) {
        return false;
    }
    it->current_damage += dam;
    if (!it.step_down()) {
        return false;
    }
    if (it->damage_state == WORN_OUT) {
        it->used = USE_EMPTY;
    }
    if (it->damage_state < (int)std::size(BLOW_STEPS)) {
        const auto &step = BLOW_STEPS[it->damage_state];
        cn.log(step.font, "%s", filled(step.text, {it->reference}).c_str());
    }
    return true;
}

} // namespace

void Character::damage_worn(int n, int dam) const
{
    const Character c = *this;
    const Item it((int)c->worn[n]);

    if (damaged(c, it, dam)) {
        if (!it.used()) {
            c->worn[n] = 0;
        }
        c.update();
    }
}

void Character::damage_held(int dam) const
{
    const Item it = hand().item();

    if (damaged(*this, it, dam) && !it.used()) {
        hand().clear();
    }
}

void Character::damage_armor(int dam) const
{
    Character cn = *this;
    int n;

    dam = dam / 4 + 1;

    for (n = 0; n < MAXWORN; n++) {
        if (n != WN_RHAND && n != WN_LHAND) {
            if (RANDOM(3)) {
                cn.damage_worn(n, dam);
            }
        }
    }
}

void Character::damage_weapon(int dam) const
{
    Character cn = *this;
    dam = dam / 4 + 1;
    cn.damage_worn(WN_RHAND, dam);
}

/* light wears the item too: so many ticks of it, where it lies or its bearer stands */
static void lightage(Item it, int ticks)
{
    const Character bearer = it.carried();
    const Tile t(bearer ? XY2M(bearer->x, bearer->y) : XY2M(it->x, it->y));

    if (t.nr() < 1 || !t.sane() || t->light < 1) {
        return;
    }
    it->current_age[it.on()] += min((int)t->light, 250) * ticks * 2;
}

/* tells cn that the item, where it is, wore down a step */
static void age_message(Character cn, Item it, const char *where)
{
    const int state = it->damage_state;
    const int font = state == 4 || state == WORN_OUT ? 0 : 1;

    cn.log(font, "%s", filled(item_kind(it->driver).wear_message(state), {it->reference, where}).c_str());
}

/* the item ages, if it does that as it is (switched on or off); true: it wore down a step */
static bool ages(Item it)
{
    const int on = it.on();

    if (!it.has(on ? IF_ALWAYSEXP2 : IF_ALWAYSEXP1)) {
        return false;
    }
    it->current_age[on]++;
    if (it.has(IF_LIGHTAGE)) {
        lightage(it, 1);
    }
    return it.step_down();
}

void ItemTicker::age_carried(Character c)
{
    int &clock4 = carried_clock; /* for items that age more slowly in a backpack */
    bool worn_down = false;

    clock4++;
    /* true: it is gone (the caller empties the slot) */
    const auto age = [&](Item it, bool in_use) {
        if (!ages(it)) {
            return false;
        }
        const bool gone = it->damage_state == WORN_OUT;

        worn_down = true;
        age_message(c, it, !in_use ? "in your backpack" : gone ? "you were using" : "you are using");
        if (gone) {
            it->used = USE_EMPTY;
        }
        return gone;
    };

    for (auto [slot, it] : c.inventory()) {
        // some age more slowly when not worn or held (ice)
        if (item_kind(it->driver).ages_in_backpack(clock4) && age(it, false)) {
            c->item[slot] = 0;
        }
    }
    for (auto [slot, it] : c.worn()) {
        if (age(it, true)) {
            c->worn[slot] = 0;
        }
    }
    if (Item held = c.hand().item(); held && age(held, true)) {
        c.hand().clear();
    }
    if (worn_down) {
        c.update();
    }
}

/* a thing that is on may go off again: a skull that opened walls only when they all stand again, as the fast kind */
static bool may_go_off(Item it)
{
    if (it->driver != IDR_CREATEITEM) {
        return true;
    }
    for (int n = 1; n < 10 && it->data[n]; n++) {
        const Item wall = Tile((int)it->data[n]).item();
        if (!wall || wall->driver != IDR_MINEWALLFAST) {
            return false;
        }
    }
    return true;
}

namespace {

/* an item that keeps up to 3 guards around it (a spider web, a green ball):
   now and then one that is missing, dead or not its own is made anew */
struct Nest {
    /* a 1 in odds chance per visit */
    int odds;
    /* the guard's template */
    int (*creature)(Item nest);
    void tick(Item nest) const;
};

/* the ticks from one visit of a map row to the next: 4 rows are visited in each tick */
constexpr int VISIT_TICKS = MAPY / 4;

void Nest::tick(Item nest) const
{
    if (nest->active) {
        return;
    }
    /* a wanted time is so many visits */
    const int seconds_wanted = (int)NestData(nest).seconds();

    if (RANDOM(seconds_wanted ? max(1, (seconds_wanted * TICKS + VISIT_TICKS / 2) / VISIT_TICKS) : odds)) {
        return;
    }

    const int wanted = (int)NestData(nest).guards();

    for (int n = 1; n <= (wanted ? min(wanted, 3) : 3); n++) {
        if (guard_missing(nest, n)) {
            report_lost_guards(nest);
            const Character guard = Npc::spawn(creature(nest), 0);
            if (!guard) {
                continue;
            }
            if (post_guard(guard, nest)) {
                nest->data[n] = (unsigned)guard.nr();
            }
            break;
        }
    }
}

const Nest spider_web{.odds = 60, .creature = [](Item nest) -> int {
                          const int chosen = chosen_spawn_template(nest);
                          return chosen ? chosen : CT_SPIDER1ST + RANDOM(3);
                      }};
const Nest green_ball{.odds = 20, .creature = [](Item nest) -> int {
                          const int chosen = chosen_spawn_template(nest);
                          return chosen ? chosen : CT_GREENLING1ST + GreenBallData(nest).kind();
                      }};

} // namespace

void Item::expire() const
{
    item_kind(driver()).expire(*this);
}

namespace {

/* what is off by itself goes on again, what is on goes off when its time is over: while nobody stands there or comes */
void switch_by_itself(Item it, Tile t)
{
    const bool nobody = !t->ch && !t->to_ch;

    if (it.has(IF_REACTIVATE) && !it->active && nobody) {
        it.switch_to(it->duration);
    }
    if (!it->active || it->active == 0xffffffff) { /* off, or on for ever */
        return;
    }
    if (it->active > VISIT_TICKS) {
        it->active -= VISIT_TICKS;
    } else if (may_go_off(it) && nobody) {
        it.use(Character(), false);
        it.switch_to(0);
    }
}

/* what makes creatures or changes with time does so */
void run_by_itself(Item it)
{
    // legacy drivers, replace by IF_EXPIREPROC!
    if (it->driver == IDR_PENTAGRAM) {
        pentagram(it.nr());
    }
    if (it->driver == IDR_SPIDERWEB) {
        spider_web.tick(it);
    }
    if (it->driver == IDR_GREENBALL) {
        green_ball.tick(it);
    }
    if (it.has(IF_EXPIREPROC)) {
        it.expire();
    }
}

/* it gets old where it lies: what can be taken, unless the place or the thing itself says no; a grave anywhere */
bool gets_old(Item it, Tile t)
{
    if (it.has(IF_NOEXPIRE)) {
        return false;
    }
    return it->driver == IDR_TOMB || (it->driver != IDR_TRAP && it.has(IF_TAKE) && !t.has(MF_NOEXPIRE));
}

/* it is older by a visit; at the end of its last age it is gone, a grave with its body */
void get_older(Item it, Tile t)
{
    it->current_age[it.on()] += VISIT_TICKS;
    if (it.has(IF_LIGHTAGE)) {
        lightage(it, VISIT_TICKS);
    }
    if (!it.step_down() || it->damage_state != WORN_OUT) {
        return;
    }

    if (it.light_now()) {
        game().map.add_light(t.x(), t.y(), -it.light_now());
    }
    t->it = 0;
    it->used = USE_EMPTY;
    if (it->driver == IDR_TOMB) {
        make_way(Character((int)TombData(it).body()), minutes(1), minutes(1));
    }
}

/* the tile forgets who or what is not there any more */
void put_right(Tile t)
{
    const int x = t.x(), y = t.y();

    if (Character c = t.character(); c && (c->x != x || c->y != y || c->used != USE_ACTIVE)) {
        xlog("map[%d,%d].ch reset from %d (%s) to 0", x, y, c.nr(), c->reference);
        t->ch = 0;
    }
    if (Character c = t.to_character(); c && (c->tox != x || c->toy != y || c->used != USE_ACTIVE)) {
        xlog("map[%d,%d].to_ch reset from %d (%s) to 0", x, y, c.nr(), c->reference);
        t->to_ch = 0;
    }
    if (Item it = t.item(); it && (it->x != x || it->y != y || it->used != USE_ACTIVE)) {
        xlog("map[%d,%d].it reset from %d (%s) to 0", x, y, it.nr(), it->reference);
        t->it = 0;
    }
}

} // namespace

void ItemTicker::expire_row(void)
{
    for (int x = 0; x < MAPX; x++) {
        const Tile t = Tile::at(x, row);

        if (const Item it = t.item()) {
            switch_by_itself(it, t);
            run_by_itself(it);
            if (gets_old(it, t)) {
                get_older(it, t);
            }
        }
        put_right(t);
    }

    row++;
    if (row >= MAPY) {
        row = 0;
    }
}

namespace {

/* a Seyan'Du sword that belongs to nobody (any more) becomes the void sword where it is */
void make_void(Item sword)
{
    const struct item was = sword.rec();
    const Character bearer = sword.carried();

    sword.rec() = ItemTemplate(IT_SEYANSWORD_VOID).rec();
    sword->x = was.x;
    sword->y = was.y;
    sword->carried = was.carried;
    sword->temp = IT_SEYANSWORD_VOID;
    sword->flags |= IF_UPDATE;
    if (bearer) {
        bearer.update();
    }
    xlog("reset sword from %s (%d)", bearer->name, bearer.nr());
}

/* whoever is said to have it has it, or it lies where it says */
bool is_somewhere(Item it)
{
    if (const Character bearer = it.carried()) {
        return bearer.sane_used() && bearer.keeps(it);
    }
    return Tile::at(it->x, it->y).item() == it;
}

} // namespace

void ItemTicker::sweep(void)
{
    const int end = min(sweep_from + 256, MAXITEM);

    for (int n = sweep_from; n < end; n++) {
        const Item it(n);

        if (!it.used()) {
            continue;
        }
        counted++;
        if (it->driver == IDR_SEYANSWORD && !SeyanSwordData(it).owner()) {
            make_void(it);
        }
        if (!is_somewhere(it)) {
            xlog("Garbage: Item %d (%s) (%d, %d,%d)", n, it->reference, it->carried, it->x, it->y);
            it->used = USE_EMPTY;
        }
    }

    sweep_from += 256;
    if (sweep_from >= MAXITEM) {
        sweep_from = 0;
        globals()->item_cnt = counted;
        counted = 0;
    }
}

void ItemTicker::tick(void)
{
    for (int n = 0; n < 4; n++) { /* so each row's turn comes every VISIT_TICKS */
        expire_row();
    }
    sweep();
}
