/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include "core/server.h"
#include "game/effect_kind.h"
#include "app/game.h"

int can_drop(int m)
{
    if (world.map[m].ch || world.map[m].to_ch || world.map[m].it || (world.map[m].flags & MF_MOVEBLOCK) ||
        (world.map[m].flags & MF_DEATHTRAP) || world.map[m].fsprite) {
        return 0;
    }
    return 1;
}

int is_beam(int in)
{
    if (!in) {
        return 0;
    }
    if (world.items[in].temp != IT_SUPPORTBEAM) {
        return 0;
    }
    if (!world.items[in].active) {
        return 0;
    }

    return 1;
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

class EvilMagicKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

class GoodMagicKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
};

class CasterMagicKind final : public EffectKind {
  public:
    void tick(Effect fx) const override;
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
    int n = fx.nr();
    world.effects[n].duration--;
    if (world.effects[n].duration == 0) {
        world.effects[n].used = USE_EMPTY;
        world.map[world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX].flags &=
                ~(MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2);
    }
}

/* FX_RESPAWNTIMER: timer for character respawn */
void RespawnTimerKind::tick(Effect fx) const
{
    int n = fx.nr();
    int m;

    if (world.effects[n].duration) {
        world.effects[n].duration--;
    }
    if (world.effects[n].duration == 0 &&
        Tile(world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX).can_enter()) {
        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
        world.map[m].flags |= MF_MOVEBLOCK;
        world.effects[n].type = FX_RESPAWNMIST;
    }
}

/* FX_DEATHMIST: death mist */
void DeathMistKind::tick(Effect fx) const
{
    int n = fx.nr();
    int m, co, fn, flag, z;

    world.effects[n].duration++;
    if (world.effects[n].duration == 19) {
        world.effects[n].used = 0;

        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
        world.map[m].flags &= ~MF_GFX_DEATH;
    } else {
        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
        world.map[m].flags &= ~MF_GFX_DEATH;
        world.map[m].flags |= ((unsigned long long)world.effects[n].duration) << 40;

        if (world.effects[n].duration == 9) {
            game().map.remove(Character(world.effects[n].data[FXD_CHAR]));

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
                int temp;

                co = world.effects[n].data[FXD_CHAR];
                temp = world.chars[co].temp;

                chlog(co, "could not drop grave");

                Character(co).destroy_items();
                world.chars[co].used = USE_EMPTY;

                if (world.chars[co].flags & CF_RESPAWN) {
                    fx_add_effect(FX_RESPAWNTIMER, TICKS * 60 * 5 + RANDOM(TICKS * 60 * 10),
                                  world.char_templates[temp].x, world.char_templates[temp].y, temp);
                }
                m = 0;
            }

            if (m) {
                co = world.effects[n].data[FXD_CHAR];

                flag = 0;
                for (z = 0; z < 40 && !flag; z++) {
                    if (world.chars[co].item[z]) {
                        flag = 1;
                        break;
                    }
                }
                for (z = 0; z < 20 && !flag; z++) {
                    if (world.chars[co].worn[z]) {
                        flag = 1;
                        break;
                    }
                }
                if (world.chars[co].citem) {
                    flag = 1;
                }
                if (world.chars[co].gold) {
                    flag = 1;
                }

                if (flag) {
                    world.map[m].flags |= MF_MOVEBLOCK;
                    fn = fx_add_effect(FX_TOMB, 0, m % MAPX, m / MAPX, world.effects[n].data[FXD_CHAR]);
                    world.effects[fn].data[FXD_KILLER] = world.effects[n].data[FXD_KILLER];
                } else {
                    int temp;

                    temp = world.chars[co].temp;

                    Character(co).destroy_items();
                    world.chars[co].used = USE_EMPTY;

                    if (temp && (world.chars[co].flags & CF_RESPAWN)) {
                        if (temp == CT_RATLINGKING || temp == CT_GREENLINGKING) {
                            fx_add_effect(FX_RESPAWNTIMER, TICKS * 60 * 20 + RANDOM(TICKS * 60 * 5),
                                          world.char_templates[temp].x, world.char_templates[temp].y, temp);
                        } else {
                            fx_add_effect(FX_RESPAWNTIMER, TICKS * 60 * 4 + RANDOM(TICKS * 60 * 1),
                                          world.char_templates[temp].x, world.char_templates[temp].y, temp);
                        }
                        xlog("respawn %d (%s): YES", co, world.chars[co].name);
                    } else {
                        xlog("respawn %d (%s): NO", co, world.chars[co].name);
                    }
                }
            }
        }
    }
}

/* FX_TOMB: tomb stone */
void TombRiseKind::tick(Effect fx) const
{
    int n = fx.nr();
    int in, m, co;

    world.effects[n].duration++;
    if (world.effects[n].duration == 29) {
        world.effects[n].used = USE_EMPTY;

        co = world.effects[n].data[FXD_CHAR];

        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
        world.map[m].flags &= ~MF_GFX_TOMB;
        world.map[m].flags &= ~MF_MOVEBLOCK;

        in = Item::create(IT_TOMBSTONE).nr();
        world.items[in].data[IDD_TOMB_BODY] = co;
        if (world.chars[co].data[CHD_BODY_PLAYER]) {
            world.items[in].max_age[0] *= 4;
        }

        sprintf(world.items[in].description, "Here rests %s, killed by %s on the %d%s%s%s%s day of the Year %d.",
                world.chars[co].reference,
                world.effects[n].data[FXD_KILLER] ? world.chars[world.effects[n].data[FXD_KILLER]].reference
                                                  : "unknown causes",
                world.globals->mdday, world.globals->mdday == 1 ? "st" : "", world.globals->mdday == 2 ? "nd" : "",
                world.globals->mdday == 3 ? "rd" : "", world.globals->mdday > 3 ? "th" : "", world.globals->mdyear);
        Item(in).drop_at(world.effects[n].data[FXD_X], world.effects[n].data[FXD_Y]);
        world.chars[co].x = world.items[in].x;
        world.chars[co].y = world.items[in].y;

        chlog(co, "grave done");
    } else {
        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
        world.map[m].flags &= ~MF_GFX_TOMB;
        world.map[m].flags |= ((unsigned long long)world.effects[n].duration) << 35;
    }
}

/* FX_EVILMAGIC: evil magic */
void EvilMagicKind::tick(Effect fx) const
{
    int n = fx.nr();
    int m;

    world.effects[n].duration++;
    m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
    if (world.effects[n].duration == 8) {
        world.effects[n].used = USE_EMPTY;
        world.map[m].flags &= ~MF_GFX_EMAGIC;
    } else {
        world.map[m].flags &= ~MF_GFX_EMAGIC;
        world.map[m].flags |= ((unsigned long long)world.effects[n].duration) << 45;
    }
}

/* FX_GOODMAGIC: good magic */
void GoodMagicKind::tick(Effect fx) const
{
    int n = fx.nr();
    int m;

    world.effects[n].duration++;
    m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
    if (world.effects[n].duration == 8) {
        world.effects[n].used = USE_EMPTY;
        world.map[m].flags &= ~MF_GFX_GMAGIC;
    } else {
        world.map[m].flags &= ~MF_GFX_GMAGIC;
        world.map[m].flags |= ((unsigned long long)world.effects[n].duration) << 48;
    }
}

/* FX_CASTERMAGIC: caster magic */
void CasterMagicKind::tick(Effect fx) const
{
    int n = fx.nr();
    int m;

    world.effects[n].duration++;
    m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
    if (world.effects[n].duration == 8) {
        world.effects[n].used = USE_EMPTY;
        world.map[m].flags &= ~MF_GFX_CMAGIC;
    } else {
        world.map[m].flags &= ~MF_GFX_CMAGIC;
        world.map[m].flags |= ((unsigned long long)world.effects[n].duration) << 51;
    }
}

/* FX_RESPAWNMIST: repawn mist */
void RespawnMistKind::tick(Effect fx) const
{
    int n = fx.nr();
    int m;

    world.effects[n].duration++;
    if (world.effects[n].duration == 19) {
        world.effects[n].used = 0;
        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
        world.map[m].flags &= ~MF_GFX_DEATH;
    } else {
        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
        world.map[m].flags &= ~MF_GFX_DEATH;
        world.map[m].flags |= ((unsigned long long)world.effects[n].duration) << 40;
        if (world.effects[n].duration == 9) {
            m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
            world.map[m].flags &= ~MF_MOVEBLOCK;
            if (!Npc::spawn(world.effects[n].data[FXD_TEMPLATE], 1).nr() &&
                (world.char_templates[world.effects[n].data[FXD_TEMPLATE]].flags & CF_RESPAWN)) {
                world.effects[n].type = FX_RESPAWNTIMER;
                world.effects[n].duration = TICKS * 60 * 5; // try again every 5 minutes
                world.map[m].flags &= ~MF_GFX_DEATH;
            }
        }
    }
}

/* FX_ITEMANIM: controlled item animation with optional monster creation */
void ItemAnimKind::tick(Effect fx) const
{
    int n = fx.nr();
    int in, cn;

    world.effects[n].duration--;
    in = world.effects[n].data[FXD_ANIM_ITEM];
    if (!(world.effects[n].duration & 1)) {
        world.items[in].status[1]++;
    }

    if (world.effects[n].duration == 0) {
        world.map[world.items[in].x + world.items[in].y * MAPX].it = 0;
        if (world.effects[n].data[FXD_ANIM_MONSTER]) {
            cn = Npc::spawn(world.effects[n].data[FXD_ANIM_MONSTER], 0).nr();
            Character(cn).place_at(world.items[in].x, world.items[in].y);
            world.chars[cn].dir = DX_RIGHTUP;
            Character(cn).reset_status();
        }
        world.effects[n].used = USE_EMPTY;
        world.items[in].used = USE_EMPTY;
    }
}

/* FX_RESPAWNITEM: respawn object */
void RespawnItemKind::tick(Effect fx) const
{
    int n = fx.nr();
    int in, m, in2;

    if (world.effects[n].duration) {
        world.effects[n].duration--;
    } else {
        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;

        // check if object isnt allowed to respawn (supporting beams for mine)
        if (is_beam(world.map[m].it) || is_beam(world.map[m - 1].it) || is_beam(world.map[m + 1].it) ||
            is_beam(world.map[m - MAPX].it) || is_beam(world.map[m + MAPX].it) ||

            is_beam(world.map[m - 2].it) || is_beam(world.map[m + 2].it) || is_beam(world.map[m - 2 * MAPX].it) ||
            is_beam(world.map[m + 2 * MAPX].it) ||

            is_beam(world.map[m - 1 + 1 * MAPX].it) || is_beam(world.map[m + 1 + 1 * MAPX].it) ||
            is_beam(world.map[m - 1 - 1 * MAPX].it) || is_beam(world.map[m + 1 - 1 * MAPX].it) ||

            is_beam(world.map[m - 2 + 1 * MAPX].it) || is_beam(world.map[m + 2 + 1 * MAPX].it) ||
            is_beam(world.map[m - 2 - 1 * MAPX].it) || is_beam(world.map[m + 2 - 1 * MAPX].it) ||

            is_beam(world.map[m - 1 + 2 * MAPX].it) || is_beam(world.map[m + 1 + 2 * MAPX].it) ||
            is_beam(world.map[m - 1 - 2 * MAPX].it) || is_beam(world.map[m + 1 - 2 * MAPX].it) ||

            is_beam(world.map[m - 2 + 2 * MAPX].it) || is_beam(world.map[m + 2 + 2 * MAPX].it) ||
            is_beam(world.map[m - 2 - 2 * MAPX].it) || is_beam(world.map[m + 2 - 2 * MAPX].it)) {
            world.effects[n].duration = TICKS * 60 * 15;
            return;
        }
        in2 = world.map[m].it;
        world.map[m].it = 0;

        in = Item::create(world.effects[n].data[FXD_TEMPLATE]).nr();

        if (!Item(in).drop_at(world.effects[n].data[FXD_X], world.effects[n].data[FXD_Y])) {
            world.effects[n].duration = TICKS * 60;
            world.items[in].used = USE_EMPTY;
            world.map[m].it = in2;
        } else {
            world.effects[n].used = USE_EMPTY;
            if (in2) {
                world.items[in2].used = USE_EMPTY;
            }
            game().visibility.reset_go(world.effects[n].data[FXD_X], world.effects[n].data[FXD_Y]);
        }
    }
}

/* FX_UNQUEUESPELL: remove queued spell flags */
void UnqueueSpellKind::tick(Effect fx) const
{
    int n = fx.nr();
    world.effects[n].duration--;
    if (world.effects[n].duration < 1) {
        world.effects[n].used = USE_EMPTY;
        world.chars[world.effects[n].data[FXD_SPELL_CHAR]].data[CHD_QUEUEDSPELLS] &=
                ~world.effects[n].data[FXD_SPELL_BITS];
    }
}

/* FX_TELEPORTMIST: death mist */
void TeleportMistKind::tick(Effect fx) const
{
    int n = fx.nr();
    int m;

    world.effects[n].duration++;
    if (world.effects[n].duration == 19) {
        world.effects[n].used = 0;

        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
        world.map[m].flags &= ~MF_GFX_DEATH;
    } else {
        m = world.effects[n].data[FXD_X] + world.effects[n].data[FXD_Y] * MAPX;
        world.map[m].flags &= ~MF_GFX_DEATH;
        world.map[m].flags |= ((unsigned long long)world.effects[n].duration) << 40;
    }
}

/* The effects, in the order effect_tick() checks them. The order matters:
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

void effect_tick(void)
{
    int n, cnt = 0, i;

    for (n = 1; n < MAXEFFECT; n++) {
        if (world.effects[n].used == USE_EMPTY) {
            continue;
        }
        cnt++;
        if (world.effects[n].used != USE_ACTIVE) {
            continue;
        }
        for (i = 0; i < effect_chain_len; i++) {
            if (world.effects[n].type == effect_chain[i].type) {
                effect_chain[i].kind->tick(Effect(n));
            }
        }
    }
    world.globals->effect_cnt = cnt;
}

int fx_add_effect(int type, int duration, int d1, int d2, int d3)
{
    int n;

    for (n = 1; n < MAXEFFECT; n++) {
        if (world.effects[n].used == USE_EMPTY) {
            break;
        }
    }
    if (n == MAXEFFECT) {
        return 0;
    }

    world.effects[n].used = USE_ACTIVE;

    world.effects[n].type = type;
    world.effects[n].duration = duration;

    world.effects[n].flags = 0;

    world.effects[n].data[0] = d1;
    world.effects[n].data[1] = d2;
    world.effects[n].data[2] = d3;

    return n;
}
