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
 * The effects' tick functions and the kind values (game/effects/effect_kind.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"
#include "game/world/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

namespace {

/* the tile a map effect is on (FXD_X, FXD_Y) */
Tile fx_tile(Effect fx)
{
    return Tile::at(fx.data(FXD_X), fx.data(FXD_Y));
}

/* FX_INJURED: remove injury flag from map */
void tick_injured(Effect fx)
{
    fx->duration--;
    if (fx->duration == 0) {
        fx->used = USE_EMPTY;
        fx_tile(fx)->flags &= ~(MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2);
    }
}

/* FX_RESPAWNTIMER: timer for character respawn */
void respawn_timer_details(Effect fx, char *buf, int size)
{
    snprintf(buf, size, "(%d,%d t=%d)", fx->data[FXD_X], fx->data[FXD_Y], fx->data[FXD_TEMPLATE]);
}

void tick_respawn_timer(Effect fx)
{
    if (fx->duration) {
        fx->duration--;
    }
    if (fx->duration == 0 && fx_tile(fx).can_enter()) {
        fx_tile(fx)->flags |= MF_MOVEBLOCK;
        fx->type = FX_RESPAWNMIST;
    }
}

int can_drop(int m)
{
    Tile t(m);
    if (t->ch || t->to_ch || t->it || t.has(MF_MOVEBLOCK) || t.has(MF_DEATHTRAP) || t->fsprite) {
        return 0;
    }
    return 1;
}

/* FX_DEATHMIST: death mist */
void tick_death_mist(Effect fx)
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

                dead.discard();

                if (dead.has(CF_RESPAWN)) {
                    fx_add_effect(FX_RESPAWNTIMER, minutes(5) + RANDOM(minutes(10)), temp->x, temp->y, temp.nr());
                }
                m = 0;
            }

            if (m) {
                Character dead(fx.data(FXD_CHAR));

                flag = 0;
                for (z = 0; z < MAXINV && !flag; z++) {
                    if (dead->item[z]) {
                        flag = 1;
                        break;
                    }
                }
                for (z = 0; z < MAXWORN && !flag; z++) {
                    if (dead->worn[z]) {
                        flag = 1;
                        break;
                    }
                }
                if (!dead.hand().empty()) {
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

                    dead.discard();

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
void tick_tomb_rise(Effect fx)
{
    fx->duration++;
    if (fx->duration == 29) {
        Character dead(fx.data(FXD_CHAR));

        Item tomb = Item::create(IT_TOMBSTONE);
        if (!tomb) { /* the table is full: without a stone nobody would ever clear the body away, so again next tick */
            fx->duration--;
            return;
        }
        fx->used = USE_EMPTY;

        Tile t = fx_tile(fx);
        t->flags &= ~MF_GFX_TOMB;
        t->flags &= ~MF_MOVEBLOCK;

        TombData(tomb).set_body(dead.nr());
        if (dead->corpse.was_player) {
            tomb->max_age[0] *= 4;
        }

        Character killer(fx.data(FXD_KILLER));
        format_text(tomb->description, "Here rests %s, killed by %s on the %s day of the Year %d.", dead->reference,
                    killer ? killer->reference : "unknown causes", ordinal(globals()->mdday).c_str(),
                    globals()->mdyear);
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

/* FX_RESPAWNMIST: repawn mist */
void tick_respawn_mist(Effect fx)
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
void tick_item_anim(Effect fx)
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
            if (monster && !monster.place_at(it->x, it->y)) {
                monster.discard();
            } else if (monster) {
                monster->dir = DX_RIGHTUP;
                monster.reset_status();
            }
        }
        fx->used = USE_EMPTY;
        it->used = USE_EMPTY;
    }
}

int is_beam(int in)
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

/* FX_RESPAWNITEM: respawn object */
void tick_respawn_item(Effect fx)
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

        if (!it) {
            fx->duration = minutes(1);
            t->it = old.nr();
        } else if (!it.drop_at(fx.data(FXD_X), fx.data(FXD_Y))) {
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
void tick_unqueue_spell(Effect fx)
{
    fx->duration--;
    if (fx->duration < 1) {
        fx->used = USE_EMPTY;
        Character(fx.data(FXD_SPELL_CHAR))->any.queued_spells &= ~fx.data(FXD_SPELL_BITS);
    }
}

/* FX_TELEPORTMIST: death mist */
void tick_teleport_mist(Effect fx)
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

/* a spell's picture: its kind in the tile's bits for 8 ticks (the client
   starts the picture when the kind appears, and times it itself) */
void tick_spell_visual(Effect fx)
{
    fx->duration++;
    Tile t = fx_tile(fx);
    t->flags &= ~MF_GFX_SPELL;
    if (fx->duration == 8) {
        fx->used = USE_EMPTY;
    } else {
        t->flags |= ((unsigned long long)(fx.data(FXD_VISUAL) & 255)) * MF_GFX_SPELL1;
    }
}

/* the magic sparkles (evil, good, the caster's): 8 ticks, the stage in
   the tile's bits from shift on */
template <unsigned long long Gfx, int Shift> void tick_magic(Effect fx)
{
    fx->duration++;
    Tile t = fx_tile(fx);
    if (fx->duration == 8) {
        fx->used = USE_EMPTY;
        t->flags &= ~Gfx;
    } else {
        t->flags &= ~Gfx;
        t->flags |= ((unsigned long long)fx->duration) << Shift;
    }
}

} // namespace

const EffectKind injured_effect{.name = "REMINJ", .tick = tick_injured};
const EffectKind respawn_timer_effect{.name = "RSPAWN", .tick = tick_respawn_timer, .details = respawn_timer_details};
const EffectKind death_mist_effect{.name = "DTMIST", .tick = tick_death_mist};
const EffectKind tomb_rise_effect{.name = "TSTONE", .tick = tick_tomb_rise};
const EffectKind evil_magic_effect{.name = "IMAGIC", .tick = tick_magic<MF_GFX_EMAGIC, 45>};
const EffectKind good_magic_effect{.name = "GMAGIC", .tick = tick_magic<MF_GFX_GMAGIC, 48>};
const EffectKind caster_magic_effect{.name = "CMAGIC", .tick = tick_magic<MF_GFX_CMAGIC, 51>};
const EffectKind respawn_mist_effect{.name = "RSMIST", .tick = tick_respawn_mist};
const EffectKind item_anim_effect{.name = "MCREAT", .tick = tick_item_anim};
const EffectKind respawn_item_effect{.name = "RSOBJT", .tick = tick_respawn_item};
const EffectKind unqueue_spell_effect{.name = "RQUEUE", .tick = tick_unqueue_spell};
const EffectKind teleport_mist_effect{.name = "TRMIST", .tick = tick_teleport_mist};
const EffectKind spell_visual_effect{.name = "SPELLV", .tick = tick_spell_visual};
