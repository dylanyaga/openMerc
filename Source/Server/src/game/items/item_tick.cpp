/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Item ageing, damage to worn items, expiry and the per-tick item sweep (ItemTicker, item_ticker.h). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "game/items/item_kind.h"
#include "app/game.h"
#include "game/items/item_ticker.h"
#include "app/game_log.h"
#include "game/effect_kind.h"

int item_age(int in)
{
    int act, st;

    if (Item(in)->active) {
        act = 1;
    } else {
        act = 0;
    }

    if ((Item(in)->max_age[act] && Item(in)->current_age[act] > Item(in)->max_age[act]) ||
        (Item(in)->max_damage && Item(in)->current_damage > Item(in)->max_damage)) {
        Item(in)->flags |= IF_UPDATE;

        Item(in)->current_damage = 0;

        Item(in)->current_age[0] = 0;
        Item(in)->current_age[1] = 0;

        Item(in)->damage_state++;

        Item(in)->value /= 2;

        if (Item(in)->damage_state > 1) {
            st = max(0, 4 - Item(in)->damage_state);

            if (Item(in)->armor[0] > st) {
                Item(in)->armor[0]--;
            }
            if (Item(in)->armor[1] > st) {
                Item(in)->armor[1]--;
            }

            if (Item(in)->weapon[0] > st * 2) {
                Item(in)->weapon[0]--;
                if (Item(in)->weapon[0] > 0) {
                    Item(in)->weapon[0]--;
                }
            }
            if (Item(in)->weapon[1] > st * 2) {
                Item(in)->weapon[1]--;
                if (Item(in)->weapon[1] > 0) {
                    Item(in)->weapon[1]--;
                }
            }
        }

        if (Item(in)->max_age[0]) {
            Item(in)->sprite[0]++;
        }
        if (Item(in)->max_age[1]) {
            Item(in)->sprite[1]++;
        }

        return 1;
    }

    // expire no-age items in one jump after thirty minutes
    // lag scrolls vanish after 60 seconds
    if (!Item(in)->max_age[act] && (Item(in)->current_age[act] > minutes(30) ||
                                    (Item(in)->temp == IT_LAGSCROLL && Item(in)->current_age[act] > minutes(2)))) {
        Item(in)->damage_state = 5;
        return 1;
    }

    return 0;
}

namespace {

/* a slot whose item wears down when it is used (in a fight) */
class DamagedSlot {
  public:
    /* the item takes dam; a step down is told, the last one destroys it */
    void damage(Character cn, int dam) const;

  protected:
    ~DamagedSlot() = default;
    /* the item in it; 0: none (or money in the hand) */
    virtual int item(Character cn) const = 0;
    virtual void empty(Character cn) const = 0;
    /* a step down updates the character */
    virtual bool updates() const
    {
        return true;
    }
};

void DamagedSlot::damage(Character cn, int dam) const
{
    int in;

    if ((in = item(cn)) != 0 && Item(in)->max_damage) {
        Item(in)->current_damage += dam;
        if (item_age(in)) {
            if (Item(in)->damage_state == 1) {
                cn.log(1, "The %s you are using is showing signs of use.\n", Item(in)->reference);
            } else if (Item(in)->damage_state == 2) {
                cn.log(1, "The %s you are using was slightly damaged.\n", Item(in)->reference);
            } else if (Item(in)->damage_state == 3) {
                cn.log(1, "The %s you are using was damaged.\n", Item(in)->reference);
            } else if (Item(in)->damage_state == 4) {
                cn.log(0, "The %s you are using was badly damaged.\n", Item(in)->reference);
            } else if (Item(in)->damage_state == 5) {
                empty(cn);
                Item(in)->used = USE_EMPTY;
                cn.log(0, "The %s you were using was destroyed.\n", Item(in)->reference);
            }
            if (updates()) {
                cn.update();
            }
        }
    }
}

/* worn slot n */
class WornSlot final : public DamagedSlot {
  public:
    constexpr explicit WornSlot(int n) : n_(n)
    {}

  protected:
    int item(Character cn) const override
    {
        return cn->worn[n_];
    }
    void empty(Character cn) const override
    {
        cn->worn[n_] = 0;
    }

  private:
    int n_;
};

/* the hand */
class HeldSlot final : public DamagedSlot {
  protected:
    int item(Character cn) const override
    {
        int in = cn->citem;
        return in && !(in & 0x80000000) ? in : 0;
    }
    void empty(Character cn) const override
    {
        cn->citem = 0;
    }
    bool updates() const override
    {
        return false;
    }
};

} // namespace

void Character::damage_worn(int n, int dam) const
{
    WornSlot(n).damage(*this, dam);
}

void Character::damage_held(int dam) const
{
    HeldSlot().damage(*this, dam);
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

static void lightage(int in, int multi)
{
    int m, cn, light, act;

    if ((cn = Item(in)->carried) != 0) {
        m = XY2M(Character(cn)->x, Character(cn)->y);
    } else {
        m = XY2M(Item(in)->x, Item(in)->y);
    }

    if (m < 1 || m >= MAPX * MAPY) {
        return;
    }

    light = Tile(m)->light;
    if (light < 1) {
        return;
    }
    if (light > 250) {
        light = 250;
    }

    light *= multi;

    if (Item(in)->active) {
        act = 1;
    } else {
        act = 0;
    }

    Item(in)->current_age[act] += light * 2;
}

/* what an item's holder is told when it wears down (item_kind.h) */
const char *ItemKind::wear_message(int state) const
{
    switch (state) {
    case 1:
        return "The %s %s is showing signs of age.\n";
    case 2:
        return "The %s %s is getting fairly old.\n";
    case 3:
        return "The %s %s is getting old.\n";
    case 4:
        return "The %s %s is getting very old and battered.\n";
    case 5:
        return "The %s %s was so old and battered that it finally vanished.\n";
    default:
        return "whatzit";
    }
}

bool ItemKind::ages_in_backpack(int clock) const
{
    return true;
}

/* CS, 991114: ice melts */
const char *IceKind::wear_message(int state) const
{
    switch (state) {
    case 1:
        return "The %s %s is beginning to melt.\n";
    case 2:
        return "The %s %s is melting fairly rapidly.\n";
    case 3:
        return "The %s %s is melting down as you look and dripping water everywhere.\n";
    case 4:
        return "The %s %s has melted down to a small icy lump and large puddles of water.\n";
    case 5:
        return "The %s %s has completely melted away, leaving you all wet.\n";
    default:
        return "whatzit";
    }
}

/* CS, 991114: Age ice cloak more slowly if not worn */
bool IceKind::ages_in_backpack(int clock) const
{
    return clock % 4 == 0;
}

/* tells cn that item in, where it is, wore down a step */
static void age_message(Character cn, int in, const char *where)
{
    int state = Item(in)->damage_state;
    int font = state == 4 || state == 5 ? 0 : 1;

    cn.log(font, item_kind(Item(in)->driver).wear_message(state), Item(in)->reference, where);
}

void ItemTicker::age_carried(Character c)
{
    int cn = c.nr();
    int n, in, act;
    int &clock4 = carried_clock; /* for items that age more slowly in a backpack */
    int must_update = 0;

    if (Character(cn).is_building()) {
        return;
    }

    clock4++;
    /* age items in backpack */
    for (n = 0; n < MAXINV; n++) {
        in = Character(cn)->item[n];
        if (in) {
            if (Item(in)->active) {
                act = 1;
            } else {
                act = 0;
            }

            if ((act == 0 && (Item(in)->flags & IF_ALWAYSEXP1)) || (act == 1 && (Item(in)->flags & IF_ALWAYSEXP2))) {
                // some age more slowly when not worn or held (ice)
                if (!item_kind(Item(in)->driver).ages_in_backpack(clock4)) {
                    continue;
                }
                Item(in)->current_age[act]++;
                if (Item(in)->flags & IF_LIGHTAGE) {
                    lightage(in, 1);
                }
                if (item_age(in)) {
                    must_update = 1;
                    age_message(Character(cn), in, "in your backpack");
                    if (Item(in)->damage_state == 5) {
                        Character(cn)->item[n] = 0;
                        Item(in)->used = USE_EMPTY;
                    }
                }
            }
        }
    }

    /* age items in inventory */
    for (n = 0; n < MAXWORN; n++) {
        in = Character(cn)->worn[n];
        if (in) {
            if (Item(in)->active) {
                act = 1;
            } else {
                act = 0;
            }

            if ((act == 0 && (Item(in)->flags & IF_ALWAYSEXP1)) || (act == 1 && (Item(in)->flags & IF_ALWAYSEXP2))) {
                Item(in)->current_age[act]++;
                if (Item(in)->flags & IF_LIGHTAGE) {
                    lightage(in, 1);
                }
                if (item_age(in)) {
                    must_update = 1;
                    if (Item(in)->damage_state == 5) {
                        age_message(Character(cn), in, "you were using");
                        Character(cn)->worn[n] = 0;
                        Item(in)->used = USE_EMPTY;
                    } else {
                        age_message(Character(cn), in, "you are using");
                    }
                }
            }
        }
    }

    /* age item under mouse cursor (held) */
    in = Character(cn)->citem;
    if (in && !(in & 0x80000000)) {
        if (Item(in)->active) {
            act = 1;
        } else {
            act = 0;
        }

        if ((act == 0 && (Item(in)->flags & IF_ALWAYSEXP1)) || (act == 1 && (Item(in)->flags & IF_ALWAYSEXP2))) {
            Item(in)->current_age[act]++;
            if (Item(in)->flags & IF_LIGHTAGE) {
                lightage(in, 1);
            }
            if (item_age(in)) {
                must_update = 1;
                if (Item(in)->damage_state == 5) {
                    age_message(Character(cn), in, "you were using");
                    Character(cn)->citem = 0;
                    Item(in)->used = USE_EMPTY;
                } else {
                    age_message(Character(cn), in, "you are using");
                }
            }
        }
    }
    if (must_update) {
        Character(cn).update();
    }
}

static int may_deactivate(int in)
{
    int n, m, in2;

    if (Item(in)->driver != IDR_CREATEITEM) {
        return 1;
    }

    for (n = 1; n < 10; n++) {
        if ((m = Item(in)->data[n]) == 0) {
            return 1;
        }
        if ((in2 = Tile(m)->it) == 0) {
            return 0;
        }
        if (Item(in2)->driver != IDR_MINEWALLFAST) {
            return 0;
        }
    }
    return 1;
}

static void spiderweb(int in)
{
    int n, cn;

    if (Item(in)->active) {
        return;
    }
    if (RANDOM(60)) {
        return;
    }

    for (n = 1; n < 4; n++) {
        if ((cn = Item(in)->data[n]) == 0 || Character(cn)->data[0] != in || Character(cn)->used == USE_EMPTY ||
            Character(cn).is_body()) {
            cn = Npc::spawn(CT_SPIDER1ST + RANDOM(3), 0).nr();
            if (!cn) {
                continue;
            }
            Character(cn)->flags &= ~CF_RESPAWN;
            Character(cn)->data[0] = in;
            Character(cn)->data[NPD_RESTPOS] = XY2M(Item(in)->x, Item(in)->y);
            Character(cn)->data[NPD_RANDWALK] = minutes(2);
            Character(cn)->data[NPD_RANDWALKDIST] = 8;
            Character(cn)->dir = 1;
            if (!Character(cn).place_near(Item(in)->x, Item(in)->y)) {
                Character(cn).destroy_items();
                Character(cn)->used = USE_EMPTY;
            } else {
                Item(in)->data[n] = cn;
            }
            break;
        }
    }
}

static void greenlingball(int in)
{
    int n, cn;

    if (Item(in)->active) {
        return;
    }
    if (RANDOM(20)) {
        return;
    }

    for (n = 1; n < 4; n++) {
        if ((cn = Item(in)->data[n]) == 0 || Character(cn)->data[0] != in || Character(cn)->used == USE_EMPTY ||
            Character(cn).is_body()) {
            cn = Npc::spawn(CT_GREENLING1ST + GreenBallData(Item(in)).kind(), 0).nr();
            if (!cn) {
                continue;
            }
            Character(cn)->flags &= ~CF_RESPAWN;
            Character(cn)->data[0] = in;
            Character(cn)->data[NPD_RESTPOS] = XY2M(Item(in)->x, Item(in)->y);
            Character(cn)->data[NPD_RANDWALK] = minutes(2);
            Character(cn)->data[NPD_RANDWALKDIST] = 8;
            Character(cn)->dir = 1;
            if (!Character(cn).place_near(Item(in)->x, Item(in)->y)) {
                Character(cn).destroy_items();
                Character(cn)->used = USE_EMPTY;
            } else {
                Item(in)->data[n] = cn;
            }
            break;
        }
    }
}

void Item::expire() const
{
    item_kind(driver()).expire(*this);
}

#define EXP_TIME (MAPY / 4)

void ItemTicker::expire_row(void)
{
    int &y = row;
    int x, in, m, act, cn;

    for (x = 0, m = y * MAPX; x < MAPX; x++, m++) {
        if ((in = Tile(m)->it) != 0) {
            if ((Item(in)->flags & IF_REACTIVATE) && !Item(in)->active) {
                if (!Tile(m)->ch && !Tile(m)->to_ch) {
                    Item(in)->active = Item(in)->duration;
                    if (Item(in)->light[0] != Item(in)->light[1]) {
                        game().map.add_light(x, y, Item(in)->light[1] - Item(in)->light[0]);
                    }
                }
            }
            // active and expire
            if (Item(in)->active && Item(in)->active != 0xffffffff) {
                if (Item(in)->active <= EXP_TIME) {
                    if (may_deactivate(in) && !Tile(m)->ch && !Tile(m)->to_ch) {
                        Item(in).use(Character(), false);
                        Item(in)->active = 0;
                        if (Item(in)->light[0] != Item(in)->light[1]) {
                            game().map.add_light(x, y, Item(in)->light[0] - Item(in)->light[1]);
                        }
                    }
                } else {
                    Item(in)->active -= EXP_TIME;
                }
            }

            // legacy drivers, replace by IF_EXPIREPROC!
            if (Item(in)->driver == IDR_PENTAGRAM) {
                pentagram(in);
            }
            if (Item(in)->driver == IDR_SPIDERWEB) {
                spiderweb(in);
            }
            if (Item(in)->driver == IDR_GREENBALL) {
                greenlingball(in);
            }

            if (Item(in)->flags & IF_EXPIREPROC) {
                Item(in).expire();
            }

            if (!(Item(in)->flags & IF_TAKE) && Item(in)->driver != IDR_TOMB) {
                goto noexpire;
            }
            if ((Tile(m)->flags & MF_NOEXPIRE) && Item(in)->driver != IDR_TOMB) {
                goto noexpire; // yuck!
            }
            if (Item(in)->driver == IDR_TRAP) {
                goto noexpire;
            }

            if (Item(in)->flags & IF_NOEXPIRE) {
                goto noexpire;
            }

            if (Item(in)->active) {
                act = 1;
            } else {
                act = 0;
            }

            Item(in)->current_age[act] += EXP_TIME; // each place is only checked every MAPY ticks
                                                    // so we add MAPY instead of one

            if (Item(in)->flags & IF_LIGHTAGE) {
                lightage(in, EXP_TIME);
            }

            if (item_age(in) && Item(in)->damage_state == 5) {
                if (Item(in)->light[act]) {
                    game().map.add_light(x, y, -Item(in)->light[act]);
                }
                Tile(m)->it = 0;
                Item(in)->used = USE_EMPTY;
                globals()->expire_cnt++;

                if (Item(in)->driver == IDR_TOMB) // tomb
                {
                    int co, temp;

                    co = TombData(Item(in)).body();
                    temp = Character(co)->temp;

                    Character(co).destroy_items();
                    Character(co)->used = USE_EMPTY;

                    if (temp && Character(co).has(CF_RESPAWN)) {
                        if (temp == CT_RATLINGKING || temp == CT_GREENLINGKING) {
                            fx_add_effect(FX_RESPAWNTIMER, minutes(20) + RANDOM(minutes(5)), CharTemplate(temp)->x,
                                          CharTemplate(temp)->y, temp);
                        } else {
                            fx_add_effect(FX_RESPAWNTIMER, minutes(1) + RANDOM(minutes(1)), CharTemplate(temp)->x,
                                          CharTemplate(temp)->y, temp);
                        }
                        xlog("respawn %d (%s): YES", co, Character(co)->name);
                    } else {
                        xlog("respawn %d (%s): NO", co, Character(co)->name);
                    }
                }
            }
        }

    noexpire:
        // checker
        if ((cn = Tile(m)->ch) != 0) {
            if (Character(cn)->x != x || Character(cn)->y != y || Character(cn)->used != USE_ACTIVE) {
                xlog("map[%d,%d].ch reset from %d (%s) to 0", x, y, cn, Character(cn)->reference);
                Tile(m)->ch = 0;
                globals()->lost_cnt++;
            }
        }
        if ((cn = Tile(m)->to_ch) != 0) {
            if (Character(cn)->tox != x || Character(cn)->toy != y || Character(cn)->used != USE_ACTIVE) {
                xlog("map[%d,%d].to_ch reset from %d (%s) to 0", x, y, cn, Character(cn)->reference);
                Tile(m)->to_ch = 0;
                globals()->lost_cnt++;
            }
        }
        if ((in = Tile(m)->it) != 0) {
            if (Item(in)->x != x || Item(in)->y != y || Item(in)->used != USE_ACTIVE) {
                xlog("map[%d,%d].it reset from %d (%s) to 0", x, y, in, Item(in)->reference);
                Tile(m)->it = 0;
                globals()->lost_cnt++;
            }
        }
    }

    y++;
    if (y >= MAPY) {
        globals()->expire_run++;
        globals()->lost_run++;
        y = 0;
    }
}

void ItemTicker::sweep(void)
{
    int &off = sweep_from, &cnt = counted;
    int n, m, cn, z, in2;

    m = min(off + 256, MAXITEM);

    for (n = off; n < m; n++) {
        if (Item(n)->used == USE_EMPTY) {
            continue;
        }
        cnt++;

        // hack: make reset seyan swords unuable
        if (Item(n)->driver == IDR_SEYANSWORD && !SeyanSwordData(Item(n)).owner()) {
            struct item tmp;

            tmp = ItemTemplate(IT_SEYANSWORD_VOID).rec();
            tmp.x = Item(n)->x;
            tmp.y = Item(n)->y;
            tmp.carried = Item(n)->carried;
            tmp.temp = IT_SEYANSWORD_VOID;
            Item(n).rec() = tmp;
            Item(n)->flags |= IF_UPDATE;

            cn = Item(n)->carried;

            if (cn) {
                Character(cn).update();
            }

            xlog("reset sword from %s (%d)", Character(cn)->name, cn);
        }

        if ((cn = Item(n)->carried) != 0) {
            if (Character(cn).sane() && Character(cn)->used) {
                for (z = 0; z < MAXINV; z++) {
                    if (Character(cn)->item[z] == (unsigned int)n) {
                        break;
                    }
                }
                if (z < MAXINV) {
                    continue;
                }
                for (z = 0; z < MAXWORN; z++) {
                    if (Character(cn)->worn[z] == (unsigned int)n) {
                        break;
                    }
                    if (Character(cn)->spell[z] == (unsigned int)n) {
                        break;
                    }
                }
                if (z < MAXWORN) {
                    continue;
                }
                if (Character(cn)->citem == (unsigned int)n) {
                    continue;
                }
                if (Character(cn).is_player()) {
                    for (z = 0; z < MAXDEPOT; z++) {
                        if (Character(cn)->depot[z] == (unsigned int)n) {
                            break;
                        }
                    }
                    if (z < MAXDEPOT) {
                        continue;
                    }
                }
            }
        } else {
            in2 = Tile::at(Item(n)->x, Item(n)->y)->it;
            if (in2 == n) {
                continue;
            }
        }
        xlog("Garbage: Item %d (%s) (%d, %d,%d)", n, Item(n)->reference, Item(n)->carried, Item(n)->x, Item(n)->y);
        Item(n)->used = USE_EMPTY;
        globals()->gc_cnt++;
    }
    off += 256;
    if (off >= MAXITEM) {
        off = 0;
        globals()->item_cnt = cnt;
        globals()->gc_run++;
        cnt = 0;
    }
}

void ItemTicker::tick(void)
{
    expire_row();
    expire_row();
    expire_row();
    expire_row();
    sweep();
}
