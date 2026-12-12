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
 * The misc actions, the table of them by code (status2), and Action's shared
 * parts (game/actions/action.h).
 */
#include <stdio.h>
#include <string.h>
#include "core/server.h"
#include "core/entity.h"
#include "game/actions/action.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/npc/driver.h"
#include "game/skills/skill_driver.h"
#include "storage/storage.h"

namespace {

/* an attack on the character in front; also an NPC's, a swing at once at
   those attacking it from the sides (surround) */
class AttackAction final : public Action {
  public:
    constexpr AttackAction(int code_nr, int with_surround) : code(code_nr), surround(with_surround)
    {}
    void start(Character cn) const override;
    void finish(Character cn) const override;

  private:
    int code;
    int surround; /* 1: also hits those attacking it from the sides */
};

/* the misc actions that start the same way: not for a simple character,
   some not while it can't flee. Each keeps its own order of the checks
   (can_flee() changes the character). */
class MiscAction final : public Action {
  public:
    struct Parts {
        int code; /* ACT_* */
        /* a simple character is refused before the error state is cleared */
        bool simple_first = true;
        /* after clearing it, one that can't flee (or is simple) is refused */
        bool needs_flee = false;
        void (*finish)(Character cn);
        /* one tick of the NPC order for it; nullptr: no order */
        void (*follow)(Character cn) = nullptr;
    };

    constexpr explicit MiscAction(Parts p) : p_(p)
    {}
    void start(Character cn) const override;
    void finish(Character cn) const override
    {
        p_.finish(cn);
    }
    void follow(Character cn) const override
    {
        if (p_.follow) {
            p_.follow(cn);
        }
    }

  private:
    Parts p_;
};

/* the skill in skill_target2, towards the tile in front (on or off the map) */
class SkillAction final : public Action {
  public:
    void start(Character cn) const override;
    void finish(Character cn) const override;
};

void AttackAction::finish(Character cn) const
{
    int co, x, y;

    game().map.notice_see(cn);

    x = cn->x;
    y = cn->y;

    switch (cn->dir) {
    case DX_UP:
        y--;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_RIGHT:
        x++;
        break;
    default:
        xlog("plr_attack (act.cpp): unknown dir %d for char %d", cn->dir, cn.nr());
        cn->cerrno = ERR_FAILED;
        return;
    }

    co = Tile::at(x, y)->ch;
    if (!co) {
        co = Tile::at(x, y)->to_ch;
    }
    if (!co) {
        co = cn->attack_cn;
        if (Character(co)->frx != x || Character(co)->fry != y) {
            co = 0;
        }
    }
    if (!co) {
        cn.log(2, "Your target moved away!\n");
        return;
    }

    if (cn->attack_cn == (unsigned int)co) {
        cn.attack(Character(co), surround);
    }
}

void AttackAction::start(Character cn) const
{
    start_toward_front(cn, code);
}

void MiscAction::start(Character cn) const
{
    if (p_.simple_first && cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    if (p_.needs_flee && (!cn.can_flee() || cn.has(CF_SIMPLE))) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    start_toward_front(cn, p_.code);
}

void SkillAction::finish(Character cn) const
{
    game().map.notice_see(cn);

    cn.use_skill(cn->skill_target2); // skill_driver sets errno
}

void SkillAction::start(Character cn) const
{
    if (cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    switch (cn->dir) {
    case DX_UP:
        cn->status = 160;
        cn->status2 = ACT_SKILL;
        return;
    case DX_DOWN:
        cn->status = 168;
        cn->status2 = ACT_SKILL;
        return;
    case DX_LEFT:
        cn->status = 176;
        cn->status2 = ACT_SKILL;
        return;
    case DX_RIGHT:
        cn->status = 184;
        cn->status2 = ACT_SKILL;
        return;
    }
    cn->cerrno = ERR_FAILED;
}

/* an NPC order to make a gesture: squared up to a straight facing first
   (npc/driver_generic.cpp) */
template <void (Character::*Gesture)() const> void follow_gesture(Character c)
{
    if (c.turn_straight()) {
        return;
    }

    (c.*Gesture)(); // HACK!! this should go through npc_actions.cpp like moveto!
    c->misc_action = DR_IDLE;
    c->cerrno = ERR_NONE;
    c->last_action = ERR_SUCCESS;
}

bool never_keeps(int, int)
{
    return false;
}

/* an NPC order that walks to its target and does it there
   (npc/driver_generic.cpp): done or failed ends the order. Go is one step
   with its targets (misc_target1/2): -1 failed, 0 on its way, 1 done. Keeps:
   the order goes on after a result. */
template <int (*Go)(Character, int, int), bool (*Keeps)(int, int) = never_keeps> void follow_go(Character c)
{
    int target1 = c->misc_target1, target2 = c->misc_target2;
    int ret;

    ret = Go(c, target1, target2);
    if (ret && !Keeps(target1, target2)) {
        c->misc_action = DR_IDLE;
    }
    if (ret == -1) {
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}

void bow_finish(Character cn)
{
    game().map.notice_see(cn);

    cn.log(2, "You bow deeply.\n");
    game().map.area_log(cn, Character(), cn->x, cn->y, 1, "%s bows deeply.\n", cn->reference);
    chlog(cn.nr(), "Bows");
    cn->cerrno = ERR_SUCCESS;
}

void wave_finish(Character cn)
{
    game().map.notice_see(cn);

    cn.log(2, "You wave happily.\n");
    game().map.area_log(cn, Character(), cn->x, cn->y, 1, "%s waves happily.\n", cn->reference);
    chlog(cn.nr(), "Waves");
    cn->cerrno = ERR_SUCCESS;
}

void pickup_finish(Character cn)
{
    int m, in, x, y, n;

    game().map.notice_see(cn);

    if (!cn.hand().empty()) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (cn->dir == DX_UP && cn->y > 0) {
        m = XY2M(cn->x, cn->y) - MAPX;
        x = cn->x;
        y = cn->y - 1;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = XY2M(cn->x, cn->y) + MAPX;
        x = cn->x;
        y = cn->y + 1;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = XY2M(cn->x, cn->y) - 1;
        x = cn->x - 1;
        y = cn->y;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = XY2M(cn->x, cn->y) + 1;
        x = cn->x + 1;
        y = cn->y;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    in = Tile(m)->it;
    if (!in) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if (!(Item(in)->flags & IF_TAKE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_SUCCESS;
    cn.update();

    // support for money:
    if (Item(in)->flags & IF_MONEY) {
        cn->gold += Item(in)->value;

        cn.log(2, "You got %dG %dS\n", Item(in)->value / 100, Item(in)->value % 100);
        chlog(cn.nr(), "Took %dG %dS", Item(in)->value / 100, Item(in)->value % 100);

        Tile(m)->it = 0;

        Item(in)->used = USE_EMPTY;
        Item(in)->x = 0;
        Item(in)->y = 0;

        if (Item(in)->active) {
            if (Item(in)->light[1]) {
                game().map.add_light(x, y, -Item(in)->light[1]);
            }
        } else {
            if (Item(in)->light[0]) {
                game().map.add_light(x, y, -Item(in)->light[0]);
            }
        }
        return;
    }

    Tile(m)->it = 0;

    if (cn.is_player()) {
        for (n = 0; n < MAXINV; n++) {
            if (!cn->item[n]) {
                break;
            }
        }
        if (n < MAXINV) {
            cn->item[n] = in;
        } else {
            cn.hand().hold(Item(in));
        }
        chlog(cn.nr(), "Took %s", Item(in)->name);
    } else {
        cn.hand().hold(Item(in));
    }

    Item(in)->x = 0;
    Item(in)->y = 0;
    Item(in)->carried = cn.nr();

    if (Item(in)->active) {
        if (Item(in)->light[1]) {
            game().map.add_light(x, y, -Item(in)->light[1]);
        }
    } else {
        if (Item(in)->light[0]) {
            game().map.add_light(x, y, -Item(in)->light[0]);
        }
    }
}

int pickup_go(Character c, int x, int y)
{
    return c.go_pick_up(x, y);
}

void drop_finish(Character cn)
{
    int m, in, x, y, tmp, in2;

    game().map.notice_see(cn);

    if (cn.hand().empty()) {
        return;
    }
    int money = cn.hand().money();
    in = cn.hand().item().nr();
    if (!money && !in) { /* a builder's marker: no item to drop, the hand keeps it */
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (cn->dir == DX_UP && cn->y > 0) {
        m = XY2M(cn->x, cn->y) - MAPX;
        x = cn->x;
        y = cn->y - 1;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = XY2M(cn->x, cn->y) + MAPX;
        x = cn->x;
        y = cn->y + 1;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = XY2M(cn->x, cn->y) - 1;
        x = cn->x - 1;
        y = cn->y;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = XY2M(cn->x, cn->y) + 1;
        x = cn->x + 1;
        y = cn->y;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    if ((in2 = Tile(m)->it) != 0 && (Item(in2)->flags & IF_STEPACTION)) {
        Item(in2).step_on(cn);
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (Tile(m)->ch || Tile(m)->to_ch || Tile(m)->it || (Tile(m)->flags & MF_MOVEBLOCK)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn.hand().clear();

    cn->cerrno = ERR_SUCCESS;
    cn.update();

    if (money) {
        tmp = money;
        in = Item::create(IT_BLANK).nr(); // blank template
        if (!in) {
            cn->cerrno = ERR_FAILED;
            return;
        }
        Item(in)->flags |= IF_TAKE | IF_LOOK | IF_MONEY;
        Item(in)->value = tmp;
        copy_text(Item(in)->reference, "some money");
        if (tmp > 999999) {
            copy_text(Item(in)->description, "A huge pile of gold coins");
            Item(in)->sprite[0] = 121;
        } else if (tmp > 99999) {
            copy_text(Item(in)->description, "A very large pile of gold coins");
            Item(in)->sprite[0] = 120;
        } else if (tmp > 9999) {
            copy_text(Item(in)->description, "A large pile of gold coins");
            Item(in)->sprite[0] = 41;
        } else if (tmp > 999) {
            copy_text(Item(in)->description, "A small pile of gold coins");
            Item(in)->sprite[0] = 40;
        } else if (tmp > 99) {
            copy_text(Item(in)->description, "Some gold coins");
            Item(in)->sprite[0] = 39;
        } else if (tmp > 9) {
            copy_text(Item(in)->description, "A pile of silver coins");
            Item(in)->sprite[0] = 38;
        } else if (tmp > 2) {
            copy_text(Item(in)->description, "A few silver coins");
            Item(in)->sprite[0] = 37;
        } else if (tmp == 2) {
            copy_text(Item(in)->description, "A couple of silver coins");
            Item(in)->sprite[0] = 37;
        } else if (tmp == 1) {
            copy_text(Item(in)->description, "A lonely silver coin");
            Item(in)->sprite[0] = 37;
        }

        chlog(cn.nr(), "Dropped %dG %dS", tmp / 100, tmp % 100);
    } else {
        if (!Item(in).may_give()) {
            cn.log(0, "You are not allowed to do that!\n");
            cn.hand().hold(Item(in));
            cn->cerrno = ERR_FAILED;
            return;
        }
        chlog(cn.nr(), "Dropped %s", Item(in)->name);
    }

    Tile(m)->it = in;

    Item(in)->x = (short)x;
    Item(in)->y = (short)y;
    Item(in)->carried = 0;

    if (Item(in)->active) {
        if (Item(in)->light[1]) {
            game().map.add_light(x, y, Item(in)->light[1]);
        }
    } else {
        if (Item(in)->light[0]) {
            game().map.add_light(x, y, Item(in)->light[0]);
        }
    }
}

int drop_go(Character c, int x, int y)
{
    return c.go_drop(x, y);
}

void give_finish(Character cn)
{
    int co, x, y;

    game().map.notice_see(cn);

    if (cn.is_building() && !cn.hand().empty()) { // a build marker or template in the hand, not an item
        cn->cerrno = ERR_FAILED;
        return;
    }

    x = cn->x;
    y = cn->y;

    switch (cn->dir) {
    case DX_UP:
        y--;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_RIGHT:
        x++;
        break;
    default:
        xlog("plr_give (act.cpp): Unknown dir %d for char %d", cn->dir, cn.nr());
        cn->cerrno = ERR_FAILED;
        return;
    }

    co = Tile::at(x, y)->ch;
    if (!co) {
        co = Tile::at(x, y)->to_ch;
    }
    if (!co) {
        cn.log(2, "Your target moved away!\n");
        return;
    }

    cn.give_held_to(Character(co));
    storage().transfer(cn.nr(), co);
}

int give_go(Character c, int target1, int)
{
    return c.go_give(Character(target1)); /* the one to give to */
}

void use_finish(Character cn)
{
    int m, in;

    game().map.notice_see(cn);

    if (cn->dir == DX_UP && cn->y > 0) {
        m = XY2M(cn->x, cn->y) - MAPX;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = XY2M(cn->x, cn->y) + MAPX;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = XY2M(cn->x, cn->y) - 1;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = XY2M(cn->x, cn->y) + 1;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    in = Tile(m)->it;
    if (!in) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if (!(Item(in)->flags & (IF_USE | IF_USESPECIAL))) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    Item(in).use(cn, false); // sets cerrno
}

int use_go(Character c, int x, int y)
{
    return c.go_use(x, y);
}

/* using a mine wall goes on: the NPC keeps digging */
bool use_keeps_at_it(int x, int y)
{
    int m, in;

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        x = y = 0;
    }

    m = XY2M(x, y);
    in = Tile(m)->it;

    return in && Item(in)->driver == IDR_MINEWALL;
}

const AttackAction attack_action(ACT_ATTACK, 0);
const AttackAction attack_surround_action(ACT_ATTACK_SURROUND, 1);
const AttackAction attack_other_action(ACT_ATTACK_OTHER, 0);
const MiscAction pickup_action{
        {.code = ACT_PICKUP, .needs_flee = true, .finish = pickup_finish, .follow = follow_go<pickup_go>}};
const MiscAction drop_action{{.code = ACT_DROP,
                              .simple_first = false,
                              .needs_flee = true,
                              .finish = drop_finish,
                              .follow = follow_go<drop_go>}};
const MiscAction give_action{{.code = ACT_GIVE, .finish = give_finish, .follow = follow_go<give_go>}};
const MiscAction use_action{{.code = ACT_USE,
                             .simple_first = false,
                             .needs_flee = true,
                             .finish = use_finish,
                             .follow = follow_go<use_go, use_keeps_at_it>}};
const MiscAction bow_action{{.code = ACT_BOW, .finish = bow_finish, .follow = follow_gesture<&Character::act_bow>}};
const MiscAction wave_action{{.code = ACT_WAVE, .finish = wave_finish, .follow = follow_gesture<&Character::act_wave>}};
const SkillAction skill_action;

/* by code (status2) */
const Action *const actions[] = {
        &attack_action,          &pickup_action,       &drop_action, &give_action, &use_action,
        &attack_surround_action, &attack_other_action, &bow_action,  &wave_action, &skill_action};
static_assert(ACT_ATTACK == 0 && ACT_PICKUP == 1 && ACT_DROP == 2 && ACT_GIVE == 3 && ACT_USE == 4 &&
                      ACT_ATTACK_SURROUND == 5 && ACT_ATTACK_OTHER == 6 && ACT_BOW == 7 && ACT_WAVE == 8 &&
                      ACT_SKILL == 9,
              "actions[] follows the codes");

} // namespace

void Action::follow(Character) const
{}

const Action *action_by_code(int code)
{
    return code >= 0 && code < (int)ARRAYSIZE(actions) ? actions[code] : nullptr;
}

/* start misc action <what> (status2, see MiscMotion::end) towards the tile in
   front: the four straight facings only, not off the map. Facing right,
   the edge is checked with y against MAPX, as it always was. */
void Action::start_toward_front(Character cn, int what)
{
    switch (cn->dir) {
    case DX_UP:
        if (cn->y > 0) {
            cn->status = 160;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    case DX_DOWN:
        if (cn->y < MAPY - 1) {
            cn->status = 168;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    case DX_LEFT:
        if (cn->x > 0) {
            cn->status = 176;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    case DX_RIGHT:
        if (cn->y < MAPX - 1) {
            cn->status = 184;
            cn->status2 = what;
        } else {
            cn->cerrno = ERR_FAILED;
        }
        break;
    default:
        cn->cerrno = ERR_FAILED;
        break;
    }
}
