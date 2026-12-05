/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effect_kind.h"
#include "game/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

static int can_drop(int m)
{
    Tile t(m);
    if (t->ch || t->to_ch || t->it || t.has(MF_MOVEBLOCK) || t.has(MF_DEATHTRAP) || t->fsprite) {
        return 0;
    }
    return 1;
}

static int is_beam(int in)
{
    Item it(in);
    if (!it) {
        return 0;
    }
    if (it->temp != IT_SUPPORTBEAM) {
        return 0;
    }
    if (!it->active) {
        return 0;
    }

    return 1;
}

/* the tile a map effect is on (FXD_X, FXD_Y) */
static Tile fx_tile(Effect fx)
{
    return Tile::at(fx.data(FXD_X), fx.data(FXD_Y));
}

/* ---- what each effect type does every tick ---- */

namespace {

class InjuredKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

class RespawnTimerKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

class DeathMistKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

class TombRiseKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

/* a magic sparkle on a tile: 8 frames, each shown through the tile's flag bits */
class MagicKind : public EffectKind {
  public:
    void tick(Effect fx) const final;

  protected:
    ~MagicKind() = default;
    /* the tile flag that shows it */
    virtual unsigned long long gfx() const = 0;
    /* where the frame number sits in the tile's flags */
    virtual int shift() const = 0;
};

/* FX_EVILMAGIC: evil magic */
class EvilMagicKind final : public MagicKind {
    unsigned long long gfx() const override
    {
        return MF_GFX_EMAGIC;
    }
    int shift() const override
    {
        return 45;
    }
};

/* FX_GOODMAGIC: good magic */
class GoodMagicKind final : public MagicKind {
    unsigned long long gfx() const override
    {
        return MF_GFX_GMAGIC;
    }
    int shift() const override
    {
        return 48;
    }
};

/* FX_CASTERMAGIC: caster magic */
class CasterMagicKind final : public MagicKind {
    unsigned long long gfx() const override
    {
        return MF_GFX_CMAGIC;
    }
    int shift() const override
    {
        return 51;
    }
};

class RespawnMistKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

class ItemAnimKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

class RespawnItemKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

class UnqueueSpellKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

class TeleportMistKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

} // namespace

/* FX_INJURED: remove injury flag from map */
void InjuredKind::tick(Effect fx) const
{
    fx->duration--;
    if (fx->duration == 0) {
        fx->used = USE_EMPTY;
        fx_tile(fx)->flags &= ~(MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2);
    }
}

/* FX_RESPAWNTIMER: timer for character respawn */
void RespawnTimerKind::tick(Effect fx) const
{
    if (fx->duration) {
        fx->duration--;
    }
    if (fx->duration == 0 && fx_tile(fx).can_enter()) {
        fx_tile(fx)->flags |= MF_MOVEBLOCK;
        fx->type = FX_RESPAWNMIST;
    }
}

/* FX_DEATHMIST: death mist */
void DeathMistKind::tick(Effect fx) const
{
    int m, flag, z;

    fx->duration++;
    if (fx->duration == 19) {
        fx->used = 0;

        fx_tile(fx)->flags &= ~MF_GFX_DEATH;
    } else {
        m = fx_tile(fx).nr();
        Tile(m)->flags &= ~MF_GFX_DEATH;
        Tile(m)->flags |= ((unsigned long long)fx->duration) << 40;

        if (fx->duration == 9) {
            game().map.remove(Character(fx.data(FXD_CHAR)));

            if (can_drop(m)) {
                ;
            } else if (can_drop(m + 1)) {
                m += 1;
            } else if (can_drop(m - 1)) {
                m += -1;
            } else if (can_drop(m + MAPX)) {
                m += MAPX;
            } else if (can_drop(m - MAPX)) {
                m += -MAPX;
            } else if (can_drop(m + 1 + MAPX)) {
                m += 1 + MAPX;
            } else if (can_drop(m + 1 - MAPX)) {
                m += 1 - MAPX;
            } else if (can_drop(m - 1 + MAPX)) {
                m += -1 + MAPX;
            } else if (can_drop(m - 1 - MAPX)) {
                m += -1 - MAPX;
            } else if (can_drop(m + 2)) {
                m += 2;
            } else if (can_drop(m - 2)) {
                m += -2;
            } else if (can_drop(m + 2 * MAPX)) {
                m += 2 * MAPX;
            } else if (can_drop(m - 2 * MAPX)) {
                m += -2 * MAPX;
            } else if (can_drop(m + 2 + MAPX)) {
                m += 2 + MAPX;
            } else if (can_drop(m + 2 - MAPX)) {
                m += 2 - MAPX;
            } else if (can_drop(m - 2 + MAPX)) {
                m += -2 + MAPX;
            } else if (can_drop(m - 2 - MAPX)) {
                m += -2 - MAPX;
            } else if (can_drop(m + 1 + 2 * MAPX)) {
                m += 1 + 2 * MAPX;
            } else if (can_drop(m + 1 - 2 * MAPX)) {
                m += 1 - 2 * MAPX;
            } else if (can_drop(m - 1 + 2 * MAPX)) {
                m += -1 + 2 * MAPX;
            } else if (can_drop(m - 1 - 2 * MAPX)) {
                m += -1 - 2 * MAPX;
            } else if (can_drop(m + 2 + 2 * MAPX)) {
                m += 2 + 2 * MAPX;
            } else if (can_drop(m + 2 - 2 * MAPX)) {
                m += 2 - 2 * MAPX;
            } else if (can_drop(m - 2 + 2 * MAPX)) {
                m += -2 + 2 * MAPX;
            } else if (can_drop(m - 2 - 2 * MAPX)) {
                m += -2 - 2 * MAPX;
            } else {
                Character dead(fx.data(FXD_CHAR));
                CharTemplate temp = dead.tmpl();

                chlog(dead.nr(), "could not drop grave");

                dead.destroy_items();
                dead->used = USE_EMPTY;

                if (dead.has(CF_RESPAWN)) {
                    fx_add_effect(FX_RESPAWNTIMER, minutes(5) + RANDOM(minutes(10)), temp->x, temp->y, temp.nr());
                }
                m = 0;
            }

            if (m) {
                Character dead(fx.data(FXD_CHAR));

                flag = 0;
                for (z = 0; z < 40 && !flag; z++) {
                    if (dead->item[z]) {
                        flag = 1;
                        break;
                    }
                }
                for (z = 0; z < 20 && !flag; z++) {
                    if (dead->worn[z]) {
                        flag = 1;
                        break;
                    }
                }
                if (dead->citem) {
                    flag = 1;
                }
                if (dead->gold) {
                    flag = 1;
                }

                if (flag) {
                    Tile(m)->flags |= MF_MOVEBLOCK;
                    Effect tomb(fx_add_effect(FX_TOMB, 0, m % MAPX, m / MAPX, fx.data(FXD_CHAR)));
                    tomb.set_data(FXD_KILLER, fx.data(FXD_KILLER));
                } else {
                    CharTemplate temp = dead.tmpl();

                    dead.destroy_items();
                    dead->used = USE_EMPTY;

                    if (temp.nr() && dead.has(CF_RESPAWN)) {
                        if (temp.nr() == CT_RATLINGKING || temp.nr() == CT_GREENLINGKING) {
                            fx_add_effect(FX_RESPAWNTIMER, minutes(20) + RANDOM(minutes(5)), temp->x, temp->y,
                                          temp.nr());
                        } else {
                            fx_add_effect(FX_RESPAWNTIMER, minutes(4) + RANDOM(minutes(1)), temp->x, temp->y,
                                          temp.nr());
                        }
                        xlog("respawn %d (%s): YES", dead.nr(), dead->name);
                    } else {
                        xlog("respawn %d (%s): NO", dead.nr(), dead->name);
                    }
                }
            }
        }
    }
}

/* FX_TOMB: tomb stone */
void TombRiseKind::tick(Effect fx) const
{
    fx->duration++;
    if (fx->duration == 29) {
        fx->used = USE_EMPTY;

        Character dead(fx.data(FXD_CHAR));

        Tile t = fx_tile(fx);
        t->flags &= ~MF_GFX_TOMB;
        t->flags &= ~MF_MOVEBLOCK;

        Item tomb = Item::create(IT_TOMBSTONE);
        TombData(tomb).set_body(dead.nr());
        if (dead.data(CHD_BODY_PLAYER)) {
            tomb->max_age[0] *= 4;
        }

        Character killer(fx.data(FXD_KILLER));
        format_text(tomb->description, "Here rests %s, killed by %s on the %d%s%s%s%s day of the Year %d.",
                    dead->reference, killer ? killer->reference : "unknown causes", globals()->mdday,
                    globals()->mdday == 1 ? "st" : "", globals()->mdday == 2 ? "nd" : "",
                    globals()->mdday == 3 ? "rd" : "", globals()->mdday > 3 ? "th" : "", globals()->mdyear);
        tomb.drop_at(fx.data(FXD_X), fx.data(FXD_Y));
        dead->x = tomb->x;
        dead->y = tomb->y;

        chlog(dead.nr(), "grave done");
    } else {
        Tile t = fx_tile(fx);
        t->flags &= ~MF_GFX_TOMB;
        t->flags |= ((unsigned long long)fx->duration) << 35;
    }
}

/* the magic sparkles (evil, good, the caster's): 8 ticks, the stage in
   the tile's bits from shift on */
void MagicKind::tick(Effect fx) const
{
    fx->duration++;
    Tile t = fx_tile(fx);
    if (fx->duration == 8) {
        fx->used = USE_EMPTY;
        t->flags &= ~gfx();
    } else {
        t->flags &= ~gfx();
        t->flags |= ((unsigned long long)fx->duration) << shift();
    }
}

/* FX_RESPAWNMIST: repawn mist */
void RespawnMistKind::tick(Effect fx) const
{
    fx->duration++;
    Tile t = fx_tile(fx);
    if (fx->duration == 19) {
        fx->used = 0;
        t->flags &= ~MF_GFX_DEATH;
    } else {
        t->flags &= ~MF_GFX_DEATH;
        t->flags |= ((unsigned long long)fx->duration) << 40;
        if (fx->duration == 9) {
            t->flags &= ~MF_MOVEBLOCK;
            if (!Npc::spawn(fx.data(FXD_TEMPLATE), 1).nr() &&
                CharTemplate((int)fx.data(FXD_TEMPLATE)).has(CF_RESPAWN)) {
                fx->type = FX_RESPAWNTIMER;
                fx->duration = minutes(5); // try again every 5 minutes
                t->flags &= ~MF_GFX_DEATH;
            }
        }
    }
}

/* FX_ITEMANIM: controlled item animation with optional monster creation */
void ItemAnimKind::tick(Effect fx) const
{
    fx->duration--;
    Item it(fx.data(FXD_ANIM_ITEM));
    if (!(fx->duration & 1)) {
        it->status[1]++;
    }

    if (fx->duration == 0) {
        Tile::at(it->x, it->y)->it = 0;
        if (fx.data(FXD_ANIM_MONSTER)) {
            Character monster = Npc::spawn(fx.data(FXD_ANIM_MONSTER), 0);
            monster.place_at(it->x, it->y);
            monster->dir = DX_RIGHTUP;
            monster.reset_status();
        }
        fx->used = USE_EMPTY;
        it->used = USE_EMPTY;
    }
}

/* FX_RESPAWNITEM: respawn object */
void RespawnItemKind::tick(Effect fx) const
{
    if (fx->duration) {
        fx->duration--;
    } else {
        int m = fx_tile(fx).nr();
        auto beam_at = [m](int off) {
            return is_beam(Tile(m + off)->it);
        };

        // check if object isnt allowed to respawn (supporting beams for mine)
        if (beam_at(0) || beam_at(-1) || beam_at(1) || beam_at(-MAPX) || beam_at(MAPX) ||

            beam_at(-2) || beam_at(2) || beam_at(-2 * MAPX) || beam_at(2 * MAPX) ||

            beam_at(-1 + 1 * MAPX) || beam_at(1 + 1 * MAPX) || beam_at(-1 - 1 * MAPX) || beam_at(1 - 1 * MAPX) ||

            beam_at(-2 + 1 * MAPX) || beam_at(2 + 1 * MAPX) || beam_at(-2 - 1 * MAPX) || beam_at(2 - 1 * MAPX) ||

            beam_at(-1 + 2 * MAPX) || beam_at(1 + 2 * MAPX) || beam_at(-1 - 2 * MAPX) || beam_at(1 - 2 * MAPX) ||

            beam_at(-2 + 2 * MAPX) || beam_at(2 + 2 * MAPX) || beam_at(-2 - 2 * MAPX) || beam_at(2 - 2 * MAPX)) {
            fx->duration = minutes(15);
            return;
        }
        Tile t(m);
        Item old = t.item();
        t->it = 0;

        Item it = Item::create(fx.data(FXD_TEMPLATE));

        if (!it.drop_at(fx.data(FXD_X), fx.data(FXD_Y))) {
            fx->duration = minutes(1);
            it->used = USE_EMPTY;
            t->it = old.nr();
        } else {
            fx->used = USE_EMPTY;
            if (old) {
                old->used = USE_EMPTY;
            }
            game().visibility.reset_go(fx.data(FXD_X), fx.data(FXD_Y));
        }
    }
}

/* FX_UNQUEUESPELL: remove queued spell flags */
void UnqueueSpellKind::tick(Effect fx) const
{
    fx->duration--;
    if (fx->duration < 1) {
        fx->used = USE_EMPTY;
        Character(fx.data(FXD_SPELL_CHAR))->data[CHD_QUEUEDSPELLS] &= ~fx.data(FXD_SPELL_BITS);
    }
}

/* FX_TELEPORTMIST: death mist */
void TeleportMistKind::tick(Effect fx) const
{
    fx->duration++;
    Tile t = fx_tile(fx);
    if (fx->duration == 19) {
        fx->used = 0;
        t->flags &= ~MF_GFX_DEATH;
    } else {
        t->flags &= ~MF_GFX_DEATH;
        t->flags |= ((unsigned long long)fx->duration) << 40;
    }
}

/* The effects, in the order EffectTicker::tick() checks them. The order matters:
   a kind may change the effect's type (the respawn timer becomes a
   respawn mist), and a type later in the list then also runs in the same
   tick, as in the original chain of ifs. */
namespace {

const InjuredKind injured{};
const RespawnTimerKind respawn_timer{};
const DeathMistKind death_mist{};
const TombRiseKind tomb_rise{};
const EvilMagicKind evil_magic{};
const GoodMagicKind good_magic{};
const CasterMagicKind caster_magic{};
const RespawnMistKind respawn_mist{};
const ItemAnimKind item_anim{};
const RespawnItemKind respawn_item{};
const UnqueueSpellKind unqueue_spell{};
const TeleportMistKind teleport_mist{};

} // namespace

const EffectChainEntry effect_chain[] = {
        {FX_INJURED, &injured},          {FX_RESPAWNTIMER, &respawn_timer}, {FX_DEATHMIST, &death_mist},
        {FX_TOMB, &tomb_rise},           {FX_EVILMAGIC, &evil_magic},       {FX_GOODMAGIC, &good_magic},
        {FX_CASTERMAGIC, &caster_magic}, {FX_RESPAWNMIST, &respawn_mist},   {FX_ITEMANIM, &item_anim},
        {FX_RESPAWNITEM, &respawn_item}, {FX_UNQUEUESPELL, &unqueue_spell}, {FX_TELEPORTMIST, &teleport_mist},
};
const int effect_chain_len = sizeof(effect_chain) / sizeof(effect_chain[0]);

void EffectTicker::tick(void)
{
    int n, cnt = 0, i;

    for (n = 1; n < MAXEFFECT; n++) {
        Effect fx(n);
        if (fx->used == USE_EMPTY) {
            continue;
        }
        cnt++;
        if (fx->used != USE_ACTIVE) {
            continue;
        }
        for (i = 0; i < effect_chain_len; i++) {
            if (fx->type == effect_chain[i].type) {
                effect_chain[i].kind->tick(fx);
            }
        }
    }
    globals()->effect_cnt = cnt;
}

int fx_add_effect(int type, int duration, int d1, int d2, int d3)
{
    int n;

    for (n = 1; n < MAXEFFECT; n++) {
        if (!Effect(n).used()) {
            break;
        }
    }
    if (n == MAXEFFECT) {
        return 0;
    }

    Effect fx(n);
    fx->used = USE_ACTIVE;

    fx->type = type;
    fx->duration = duration;

    fx->flags = 0;

    fx.set_data(0, d1);
    fx.set_data(1, d2);
    fx.set_data(2, d3);

    return n;
}
