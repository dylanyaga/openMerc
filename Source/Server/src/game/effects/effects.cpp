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
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include <bit>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"
#include "game/effects/graves.h"
#include "game/world/effect_ticker.h"
#include "app/game.h"
#include "app/game_log.h"

void respawn_later(CharTemplate temp, int usual, int more, int left)
{
    if (const int own = temp->npc.respawn_minutes; own > 0) {
        usual = minutes(own);
        more = usual / 4;
    }
    fx_add_effect(FX_RESPAWNTIMER, left + usual + RANDOM(more), temp->x, temp->y, temp.nr());
}

void make_way(Character dead, int usual, int more, int left)
{
    const CharTemplate kind = dead.tmpl();
    const bool comes_back = kind && dead.has(CF_RESPAWN);

    dead.discard();
    if (comes_back) {
        respawn_later(kind, usual, more, left);
    }
    xlog("respawn %d (%s): %s", dead.nr(), dead->name, comes_back ? "YES" : "NO");
}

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

/* the step of a picture that a tile's flags count under the mask (0: gone) */
void show_step(Tile t, unsigned long long mask, unsigned step)
{
    t->flags = (t->flags & ~mask) | (unsigned long long)step << std::countr_zero(mask);
}

constexpr int MIST_STEPS = 18; /* pictures of the mist */

/* the mist on the effect's tile one step on; false: it was the last, the mist is gone and the effect ends */
bool mist_goes_on(Effect fx)
{
    fx->duration++;
    if (fx->duration > MIST_STEPS) {
        fx->used = 0;
        show_step(fx_tile(fx), MF_GFX_DEATH, 0);
        return false;
    }
    show_step(fx_tile(fx), MF_GFX_DEATH, fx->duration);
    return true;
}

/* there is something to put into a grave */
bool leaves_something(Character dead)
{
    return !dead.inventory().empty() || !dead.worn().empty() || !dead.hand().empty() || dead->gold;
}

/* FX_DEATHMIST: death mist; in the middle of it the body is laid in a grave beside, or gone if it had nothing. When
   there is no room for a player's grave, which has all they had with them, the graves of monsters around are tidied up;
   if that does not help, the mist plays on until there is room */
void tick_death_mist(Effect fx)
{
    const Character dead(fx.data(FXD_CHAR)); /* nobody once the body is out of it */
    const bool waits = fx.data(FXD_WAITS) != 0;

    if (waits && fx->duration == MIST_STEPS) {
        fx->duration = 0;
    }
    if (!mist_goes_on(fx) || !dead || (fx->duration != 9 && !waits)) {
        return;
    }

    const bool to_keep = dead->corpse.was_player && leaves_something(dead);
    Tile grave = tile_for_grave(dead, fx_tile(fx));

    if (!grave.nr() && to_keep && make_room_for_grave(dead, fx_tile(fx))) {
        grave = tile_for_grave(dead, fx_tile(fx));
    }
    fx.set_data(FXD_WAITS, !grave.nr() && to_keep);
    if (fx.data(FXD_WAITS)) {
        return;
    }
    fx.set_data(FXD_CHAR, 0);
    game().map.remove(dead);

    if (!grave.nr()) {
        chlog(dead.nr(), "could not drop grave");
        make_way(dead, minutes(5), minutes(10));
    } else if (leaves_something(dead)) {
        grave->flags |= MF_MOVEBLOCK;
        Effect tomb = fx_add_effect(FX_TOMB, 0, grave.x(), grave.y(), dead.nr());
        tomb.set_data(FXD_KILLER, fx.data(FXD_KILLER));
    } else {
        make_way(dead, minutes(4), minutes(1));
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
        show_step(t, MF_GFX_TOMB, fx->duration);
    }
}

/* FX_RESPAWNMIST: repawn mist */
void tick_respawn_mist(Effect fx)
{
    if (mist_goes_on(fx)) {
        Tile t = fx_tile(fx);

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
    mist_goes_on(fx);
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

} // namespace

const EffectKind injured_effect{.name = "REMINJ", .tick = tick_injured};
const EffectKind respawn_timer_effect{.name = "RSPAWN", .tick = tick_respawn_timer, .details = respawn_timer_details};
const EffectKind death_mist_effect{.name = "DTMIST", .tick = tick_death_mist};
const EffectKind tomb_rise_effect{.name = "TSTONE", .tick = tick_tomb_rise};
const EffectKind respawn_mist_effect{.name = "RSMIST", .tick = tick_respawn_mist};
const EffectKind item_anim_effect{.name = "MCREAT", .tick = tick_item_anim};
const EffectKind respawn_item_effect{.name = "RSOBJT", .tick = tick_respawn_item};
const EffectKind unqueue_spell_effect{.name = "RQUEUE", .tick = tick_unqueue_spell};
const EffectKind teleport_mist_effect{.name = "TRMIST", .tick = tick_teleport_mist};
const EffectKind spell_visual_effect{.name = "SPELLV", .tick = tick_spell_visual};
