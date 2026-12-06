/*
 * CharacterKind's shared procedures (regenerate, say) and Character::kind(),
 * which picks the kind from the flags.
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <crypt.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/characters/character_kind.h"
#include "game/characters/played/player/player_kind.h"
#include "game/characters/played/usurped/usurped_kind.h"
#include "game/characters/companion/companion_kind.h"
#include "game/characters/npc/npc_kind.h"
#include "game/items/item_data.h"
#include "game/actions/action.h"
#include "core/raise_cost.h"
#include "core/helper.h"
#include "app/app.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"
#include "game/stat.h"
#include "game/do.h"

namespace {

const PlayerKind player_kind;
const UsurpedKind usurped_kind;
const CompanionKind companion_kind;
const NpcKind npc_kind;

} // namespace

const CharacterKind &Character::kind() const
{
    if (is_player()) {
        return player_kind;
    }
    if (is_usurp()) {
        return usurped_kind;
    }
    if (is_companion()) {
        return companion_kind;
    }
    return npc_kind;
}

// note: this calculates ALL normal endurance/hp changes.
//       further, it is called ONLY from tick()
void CharacterKind::regenerate(Character c) const
{
    int in, nohp = 0, noend = 0, nomana = 0, old, hp = 0, mana = 0, uwater = 0, gothp = 0;
    int moonmult;
    unsigned long long prof;

    // !!!!!        if ((c->flags&CF_STONED) && !(c->flags&CF_PLAYER)) c->flags&=~CF_STONED;

    if (c.has(CF_STONED)) {
        return;
    }

    prof = game().profiler.start();

    moonmult = moon_rate();

    if (c.has(CF_NOHPREG)) {
        nohp = 1;
    }
    if (c.has(CF_NOENDREG)) {
        noend = 1;
    }
    if (c.has(CF_NOMANAREG)) {
        nomana = 1;
    }

    if (Tile::at(c->x, c->y).has(MF_UWATER)) {
        uwater = 1;
    }

    if (!c->stunned) {
        switch (ch_base_status(c->status)) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
            if (!noend) {
                c->a_end += moonmult * 4;

                if (!noend && c->skill[SK_REST][ST_BARE]) {
                    c->a_end += c->skill[SK_REST][ST_TOTAL] * moonmult / 30;
                }
            }

            if (!nohp) {
                hp = 1;

                c->a_hp += moonmult * 2;
                gothp += moonmult;

                if (c->skill[SK_REGEN][ST_BARE]) {
                    c->a_hp += c->skill[SK_REGEN][ST_TOTAL] * moonmult / 30;
                    gothp += c->skill[SK_REGEN][ST_TOTAL] * moonmult / 30;
                }
            }

            if (!nomana && c->skill[SK_MEDIT][ST_BARE]) {
                mana = 1;
                c->a_mana += moonmult;
                c->a_mana += c->skill[SK_MEDIT][ST_TOTAL] * moonmult / 30;
            }
            break;

        case 16:
        case 24:
        case 32:
        case 40:
        case 48:
        case 60:
        case 72:
        case 84:
        case 96:
        case 100:
        case 104:
        case 108:
        case 112:
        case 116:
        case 120:
        case 124:
        case 128:
        case 132:
        case 136:
        case 140:
        case 144:
        case 148:
        case 152:
            if (c->mode == 2) {
                c->a_end -= 25;
            } else if (c->mode == 0) {
                if (!noend) {
                    c->a_end += 25;
                }
            }
            break;

        case 160:
        case 168:
        case 176:
        case 184:
            if (c->status2 == ACT_ATTACK || c->status2 == ACT_ATTACK_SURROUND ||
                c->status2 == ACT_ATTACK_OTHER) // attack
            {
                if (c->mode == 1) {
                    c->a_end -= 12;
                } else if (c->mode == 2) {
                    c->a_end -= 50;
                }
            } else // misc
            {
                if (c->mode == 2) {
                    c->a_end -= 25;
                } else if (c->mode == 0) {
                    if (!noend) {
                        c->a_end += 25;
                    }
                }
            }
            break;
        default:
            fprintf(stderr, "do_regenerate(): unknown ch_base_status %d.\n", ch_base_status(c->status));
            break;
        }
    }

    if (c.has(CF_UNDEAD)) {
        c->a_hp += 650;
        hp = 1;
        gothp += 650;
    }

    if ((in = c->worn[WN_NECK]) && Item(in)->temp == IT_ANKHAMULET) // amulet of ankh
    {
        if (c->skill[SK_REGEN][ST_BARE]) {
            c->a_hp += c->skill[SK_REGEN][ST_TOTAL] * moonmult / 60;
        }
        if (c->skill[SK_REST][ST_BARE]) {
            c->a_end += c->skill[SK_REST][ST_TOTAL] * moonmult / 60;
        }
        if (c->skill[SK_MEDIT][ST_BARE]) {
            c->a_mana += c->skill[SK_MEDIT][ST_TOTAL] * moonmult / 60;
        }
    }

    // force to sane values
    if (c->a_hp > to_milli(c->hp[ST_TOTAL])) {
        c->a_hp = to_milli(c->hp[ST_TOTAL]);
    }
    if (c->a_end > to_milli(c->end[ST_TOTAL])) {
        c->a_end = to_milli(c->end[ST_TOTAL]);
    }
    if (c->a_mana > to_milli(c->mana[ST_TOTAL])) {
        c->a_mana = to_milli(c->mana[ST_TOTAL]);
    }

    if (hp && c->a_hp < c->hp[ST_TOTAL] * 900) {
        c->data[CHD_AWAKE] = minutes(1);
    }
    if (mana && c->a_mana < c->mana[ST_TOTAL] * 900) {
        c->data[CHD_AWAKE] = minutes(1);
    }

    if (c->a_end < 1500 && c->mode != 0) {
        c->mode = 0;
        c.update();
        c.log(0, "You're exhausted.\n");
    }

    if (c->escape_timer > 0) {
        c->escape_timer--;
    }

    // spell effects
    for (auto [slot, it] : c.spells()) {
        //                      c->data[CHD_AWAKE]=TICKS*60;
        if (it->flags & IF_PERMSPELL) {
            if (it->hp[IB_WORN] != -1) {
                c->a_hp += it->hp[IB_WORN];
            }
            if (it->end[IB_WORN] != -1) {
                c->a_end += it->end[IB_WORN];
            }
            if (it->mana[IB_WORN] != -1) {
                c->a_mana += it->mana[IB_WORN];
            }
            if (c->a_hp < 500) {
                chlog(c.nr(), "killed by spell: %s", it->name);
                c.log(0, "The %s killed you!\n", it->name);
                game().map.area_log(c, Character(), c->x, c->y, 0, "The %s killed %s.\n", it->name, c->reference);
                c.die(Character());
                return;
            }
            if (c->a_end < 500) {
                c->a_end = 500;
                it->active = 0;
                chlog(c.nr(), "%s ran out due to lack of endurance", it->name);
            }
            if (c->a_mana < 500) {
                c->a_mana = 500;
                it->active = 0;
                chlog(c.nr(), "%s ran out due to lack of mana", it->name);
            }
        } else {
            it->active--;
            if (it->active == seconds(30)) {
                spell_running_out(c, it);
            }
        }

        if (it->temp == IT_BLUEPILL) {
            uwater = 0;
        }

        if (it->temp == SK_MSHIELD) {
            old = it->armor[1];
            it->armor[1] = it->active / 1024 + 1;
            it->power = it->active / 256;
            if (old != it->armor[1]) {
                c.update();
            }
        }

        if (!it->active) {
            if (it->temp == SK_RECALL && c->used == USE_ACTIVE) {
                int xo, yo;

                xo = c->x;
                yo = c->y;

                if (Character(c.nr()).transfer_to(RecallData(it).x(), RecallData(it).y())) {
                    if (!c.is_invisible()) {
                        fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
                        c.show_effect(FX_TELEPORTMIST);
                    }
                }
                c->status = 0;
                c->attack_cn = 0;
                c->skill_nr = 0;
                c->goto_x = 0;
                c->use_nr = 0;
                c->misc_action = 0;
                c->dir = DX_DOWN;

            } else {
                c.log(0, "%s ran out.\n", it->name);
            }
            it->used = USE_EMPTY;
            c->spell[slot] = 0;
            c.update();
        }
    }

    if (uwater && drowns()) {
        c->a_hp -= 250 + gothp;
        if (c->a_hp < 500) {
            c.die(Character());
        }
    }

    // item tear and wear
    if (c->used == USE_ACTIVE && wears_out_items()) {
        game().item_ticker.age_carried(c);
    }

    game().profiler.stop(8, prof);
}

/* The creator password: a player who says it becomes a greater god.
   god_password_hash in server.conf holds its crypt() hash (yescrypt,
   SHA-512, ... or the original DES "k7..." form: crypt() takes the method
   and salt from the hash). Empty or unset: nobody can. */
static int is_god_password(const char *text)
{
    const char *hash = app().config.get("god_password_hash", "");
    const char *res;

    if (!*hash) {
        return 0;
    }
    res = crypt(text, hash);
    return res && res[0] != '*' && strcmp(res, hash) == 0;
}

void CharacterKind::say(Character cn, char *text) const
{
    const char *ptr;
    int n, m, in;

    check_words(cn, text);

    if (*text != '|' && talks_too_fast(cn)) {
        return;
    }

    if (is_god_password(text)) {
        cn->flags |= CF_GREATERGOD | CF_GOD | CF_IMMORTAL | CF_CREATOR | CF_STAFF | CF_IMP;
        cn.log(0, "Yes, Sire, I recognise you!\n");
        game().map.area_log(Character(cn), Character(), cn->x, cn->y, 0, "openMerc RECOGNISES ITS CREATOR!\n");
        return;
    }

    if ((strcmp(text, "Skua!") == 0 && !(cn->kindred & KIN_PURPLE)) ||
        (strcmp(text, "Purple!") == 0 && (cn->kindred & KIN_PURPLE))) {
        if (cn->luck > 100) {
            if (cn->a_hp < cn->hp[ST_TOTAL] * 200) {
                cn->a_hp += 50000 + RANDOM(100000);
                if (cn->a_hp > to_milli(cn->hp[ST_TOTAL])) {
                    cn->a_hp = to_milli(cn->hp[ST_TOTAL]);
                }
                cn->luck -= 25;
            }
            if (cn->a_end < cn->end[ST_TOTAL] * 200) {
                cn->a_end += 50000 + RANDOM(100000);
                if (cn->a_end > to_milli(cn->end[ST_TOTAL])) {
                    cn->a_end = to_milli(cn->end[ST_TOTAL]);
                }
                cn->luck -= 10;
            }
            if (cn->a_mana < cn->mana[ST_TOTAL] * 200) {
                cn->a_mana += 50000 + RANDOM(100000);
                if (cn->a_mana > to_milli(cn->mana[ST_TOTAL])) {
                    cn->a_mana = to_milli(cn->mana[ST_TOTAL]);
                }
                cn->luck -= 50;
            }
        }
    }

    if (strcmp(text, "help") == 0) {
        cn.log(0, "Use #help instead.\n");
    }

    // direct log write from client
    if (*text == '|') {
        chlog(cn.nr(), "%s", text);
        return;
    }

    if (*text == '#' || *text == '/') {
        cn.command(text + 1);
        return;
    }

    ptr = text;

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to say something, but you only produce a croaking sound.\n");
        return;
    }

    m = XY2M(cn->x, cn->y);
    if (Tile(m).has(MF_UWATER)) {
        for (n = 0; n < MAXSPELL; n++) {
            if ((in = cn->spell[n]) != 0 && Item(in)->temp == IT_GREENPILL) {
                break; // blue pill
            }
        }
        if (n == 20) {
            ptr = "Blub!";
        }
    }

    for (n = m = 0; text[n]; n++) {
        if (m == 0 && isalpha(text[n])) {
            m++;
            continue;
        }
        if (m == 1 && isalpha(text[n])) {
            continue;
        }
        if (m == 1 && text[n] == ':') {
            m++;
            continue;
        }
        if (m == 2 && text[n] == ' ') {
            m++;
            continue;
        }
        if (m == 3 && text[n] == '"') {
            m++;
            break;
        }
        m = 0;
    }

    say_aloud(cn, ptr);

    if (m == 4) {
        if (cn.active() && !cn.is_god()) { /* what #slap's checks let through */
            cn.slap(Character());
        }
        chlog(cn.nr(), "Punished for trying to fake another character");
    }
    if (logs_speech()) {
        chlog(cn.nr(), "Says \"%s\" %s", text, ptr != text ? ptr : "");
    }

    /* support for riddles (lab 9) */
    (void)game().riddles.hear(cn, text);
}

void CharacterKind::say_aloud(Character c, const char *line) const
{
    game().map.area_log(Character(), Character(), c->x, c->y, 1, "%.30s: \"%.300s\"\n", c->name, line);
}
