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
 * The shared procedures (Character::regenerate, say), the NPC and companion rules
 * (what Character::die asks of a character that is not a player), and
 * Character::rules(), which picks the rules (character_rules.h).
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <crypt.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/characters/character_rules.h"
#include "Common/spell_visuals.h"
#include "game/items/item_data.h"
#include "game/actions/action.h"
#include "Common/raise_cost.h"
#include "core/helper.h"
#include "app/app.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/skills/skill_driver.h"
#include "game/characters/stat.h"
#include "game/characters/do.h"
#include "net/connection.h"

/* a dead NPC's body belongs to the player who killed it (or whose follower did) */
#define KILLERONLY

/* the one place that picks: a player's rules; a companion's unless a god plays it
   (a usurped companion is played, not a companion: user's choice); else the NPC's */
const CharacterRules &Character::rules() const
{
    if (is_player()) {
        return player_rules;
    }
    if (is_companion() && !is_usurp()) {
        return companion_rules;
    }
    return npc_rules;
}

namespace {

/* what one tick of regenerating is working out */
struct Regen {
    int moonmult = 20;
    bool nohp = false, noend = false, nomana = false; /* what may not regenerate (flags) */
    int hp = 0, mana = 0;                             /* whether hitpoints and mana regenerated at all */
    int gothp = 0;                                    /* the hitpoints the resting gave (what drowning costs on top) */
    int uwater = 0;                                   /* standing under water */
};

/* by what it is doing: resting regenerates; walking, fighting and the like spend endurance */
void regenerate_by_activity(Character c, Regen &r)
{
    int moonmult = r.moonmult, nohp = r.nohp, noend = r.noend, nomana = r.nomana;
    int &hp = r.hp, &mana = r.mana, &gothp = r.gothp;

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
}

/* the spells' effects each tick; false if one of them killed it (the tick ends there) */
bool spells_take_effect(Character c, Regen &r)
{
    int old, &uwater = r.uwater;

    // spell effects
    for (auto [slot, it] : c.spells()) {
        //                      c->any.awake=TICKS*60;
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
                return false;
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
                if (c.is_played()) {
                    c.log(0, "%s is about to run out.\n", it->name);
                } else {
                    c.rules().heal.spell_running_out(c, it);
                }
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
                        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE);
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

    return true;
}

} // namespace

// note: this calculates ALL normal endurance/hp changes.
//       further, it is called ONLY from tick()
void Character::regenerate() const
{
    Character c = *this;
    Regen r;
    int in;
    unsigned long long prof;

    // !!!!!        if ((c->flags&CF_STONED) && !(c->flags&CF_PLAYER)) c->flags&=~CF_STONED;

    if (c.has(CF_STONED)) {
        return;
    }

    prof = game().profiler.start();

    r.moonmult = c.rules().heal.moon_rate();

    if (c.has(CF_NOHPREG)) {
        r.nohp = true;
    }
    if (c.has(CF_NOENDREG)) {
        r.noend = true;
    }
    if (c.has(CF_NOMANAREG)) {
        r.nomana = true;
    }

    if (Tile::at(c->x, c->y).has(MF_UWATER)) {
        r.uwater = 1;
    }

    regenerate_by_activity(c, r);

    if (c.has(CF_UNDEAD)) {
        c->a_hp += 650;
        r.hp = 1;
        r.gothp += 650;
    }

    if ((in = c->worn[WN_NECK]) && Item(in)->temp == IT_ANKHAMULET) // amulet of ankh
    {
        if (c->skill[SK_REGEN][ST_BARE]) {
            c->a_hp += c->skill[SK_REGEN][ST_TOTAL] * r.moonmult / 60;
        }
        if (c->skill[SK_REST][ST_BARE]) {
            c->a_end += c->skill[SK_REST][ST_TOTAL] * r.moonmult / 60;
        }
        if (c->skill[SK_MEDIT][ST_BARE]) {
            c->a_mana += c->skill[SK_MEDIT][ST_TOTAL] * r.moonmult / 60;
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

    if (r.hp && c->a_hp < c->hp[ST_TOTAL] * 900) {
        c->any.awake = minutes(1);
    }
    if (r.mana && c->a_mana < c->mana[ST_TOTAL] * 900) {
        c->any.awake = minutes(1);
    }

    if (c->a_end < 1500 && c->mode != 0) {
        c->mode = 0;
        c.update();
        c.log(0, "You're exhausted.\n");
    }

    if (c->escape_timer > 0) {
        c->escape_timer--;
    }

    if (!spells_take_effect(c, r)) {
        return;
    }

    if (r.uwater && c.rules().heal.drowns) {
        c->a_hp -= 250 + r.gothp;
        if (c->a_hp < 500) {
            c.die(Character());
        }
    }

    // item tear and wear
    if (c->used == USE_ACTIVE && c.rules().heal.wears_out_items) {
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

void Character::say(char *text) const
{
    Character cn = *this;
    const char *ptr;
    int n, m, in;

    cn.rules().speech.check_words(cn, text);

    if (*text != '|' && cn.rules().speech.talks_too_fast(cn)) {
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

    if (cn.is_played()) {
        /* CS, 991113: Enable selective seeing of an invisible players' name */
        game().map.area_say(cn, cn->x, cn->y, ptr);
    } else {
        game().map.area_log(Character(), Character(), cn->x, cn->y, 1, "%.30s: \"%.300s\"\n", cn->name, ptr);
    }

    if (m == 4) {
        if (cn.active() && !cn.is_god()) { /* what #slap's checks let through */
            cn.slap(Character());
        }
        chlog(cn.nr(), "Punished for trying to fake another character");
    }
    if (cn.is_played()) {
        chlog(cn.nr(), "Says \"%s\" %s", text, ptr != text ? ptr : "");
    }

    /* support for riddles (lab 9) */
    (void)game().riddles.hear(cn, text);
}

/* Character::die: a follower (garg, ghost comp or whatever) of a player killed someone or something */
void credit_follower_kill(Character cn, Character co, unsigned long long)
{
    int cc, tmp;

    if ((cc = cn->npc_state.master) == 0 || !Character(cc).is_player()) {
        return;
    }
    if (co.rules().death.angers_gods(co)) {
        Character(cc).log(0,
                          "A goddess is about to turn your follower into a frog, but notices that you are responsible. "
                          "You feel her do something to you. Nothing good, that's for sure.\n");

        Character(cc)->player.shop_kills++;
        if (Character(cc)->player.shop_kills < 50) {
            tmp = -Character(cc)->player.shop_kills * 100;
        } else {
            tmp = -5000;
        }
        Character(cc)->luck += tmp;
        chlog(cc, "Reduced luck by %d to %d for killing %s (%d, t=%d)", tmp, cn->luck, co->name, co.nr(), co->temp);
    }
    game().map.notice_see_hit(Character(cc), co);
}

struct npc_class {
    const char *name;
};

static const struct npc_class npc_class[] = {{""},                         // 0
                                             {"Weak Thief"},               // 1
                                             {"Thief"},                    // 2
                                             {"Ghost"},                    // 3
                                             {"Weak Skeleton"},            // 4
                                             {"Strong Skeleton"},          // 5
                                             {"Skeleton"},                 // 6
                                             {"Outlaw"},                   // 7
                                             {"Grolm Fighter"},            // 8
                                             {"Grolm Warrior"},            // 9
                                             {"Grolm Knight"},             // 10
                                             {"Lizard Youngster"},         // 11
                                             {"Lizard Youth"},             // 12
                                             {"Lizard Worker"},            // 13
                                             {"Lizard Fighter"},           // 14
                                             {"Lizard Warrior"},           // 15
                                             {"Lizard Mage"},              // 16
                                             {"Ratling"},                  // 17
                                             {"Ratling Fighter"},          // 18
                                             {"Ratling Warrior"},          // 19
                                             {"Ratling Knight"},           // 20
                                             {"Ratling Baron"},            // 21
                                             {"Ratling Count"},            // 22
                                             {"Ratling Duke"},             // 23
                                             {"Ratling Prince"},           // 24
                                             {"Ratling King"},             // 25
                                             {"Spellcaster"},              // 26
                                             {"Knight"},                   // 27
                                             {"Weak Golem"},               // 28
                                             {"Captain Gargoyle"},         // 29
                                             {"Undead"},                   // 30
                                             {"Very Strong Ice Gargoyle"}, // 31
                                             {"Strong Outlaw"},            // 32
                                             {"Private Grolm"},            // 33
                                             {"PFC Grolm"},                // 34
                                             {"Lance Corp Grolm"},         // 35
                                             {"Corporal Grolm"},           // 36
                                             {"Sergeant Grolm"},           // 37
                                             {"Staff Sergeant Grolm"},     // 38
                                             {"Master Sergeant Grolm"},    // 39
                                             {"First Sergeant Grolm"},     // 40
                                             {"Sergeant Major Grolm"},     // 41
                                             {"2nd Lieutenant Grolm"},     // 42
                                             {"1st Lieutenant Grolm"},     // 43
                                             {"Major Gargoyle"},           // 44
                                             {"Lt. Colonel Gargoyle"},     // 45
                                             {"Colonel Gargoyle"},         // 46
                                             {"Brig. General Gargoyle"},   // 47
                                             {"Major General Gargoyle"},   // 48
                                             {"Lieutenant Gargoyle"},      // 49
                                             {"Weak Spider"},              // 50
                                             {"Spider"},                   // 51
                                             {"Strong Spider"},            // 52
                                             {"Very Strong Outlaw"},       // 53
                                             {"Lizard Knight"},            // 54
                                             {"Lizard Archmage"},          // 55
                                             {"Undead Lord"},              // 56
                                             {"Undead King"},              // 57
                                             {"Very Weak Ice Gargoyle"},   // 58
                                             {"Strong Golem"},             // 59
                                             {"Strong Ghost"},             // 60
                                             {"Shiva"},                    // 61
                                             {"Flame"},                    // 62
                                             {"Weak Ice Gargoyle"},        // 63
                                             {"Ice Gargoyle"},             // 64
                                             {"Strong Ice Gargoyle"},      // 65
                                             {"Greenling"},                // 66
                                             {"Greenling Fighter"},        // 67
                                             {"Greenling Warrior"},        // 68
                                             {"Greenling Knight"},         // 69
                                             {"Greenling Baron"},          // 70
                                             {"Greenling Count"},          // 71
                                             {"Greenling Duke"},           // 72
                                             {"Greenling Prince"},         // 73
                                             {"Greenling King"},           // 74
                                             {"Strong Thief"},             // 75
                                             {"Major Grolm"}};             // 76

static const char *get_class_name(int nr)
{
    /* CS, 991128: Check for out-of-bounds on class number */
    if (nr < 0) {
        xlog("error: get_class_name(%d)", nr);
        return "err... nothing";
    } else if (nr >= (int)ARRAYSIZE(npc_class)) {
        xlog("error: get_class_name(%d)", nr);
        return "umm... whatzit";
    }
    return npc_class[nr].name;
}

/* the first of its monster class a player killed earns him experience */
void first_of_class_killed(Character co, Character cn)
{
    if (co->monster_class && !cn.killed_class(co->monster_class)) {
        cn.log(0, "You just killed your first %s. Good job.\n", get_class_name(co->monster_class));
        cn.give_exp(co.score() * 25, 0, -1);
    }
}

/* the god who usurped it goes back to his own body (or, without one, logs out) */
static void give_back_connection(Character co)
{
    int c2 = co->any.usurped_by;

    if (Character(c2).sane()) {
        int nr = co->connection;

        Character(c2)->connection = nr;
        game().net.connection(nr).usnr = c2;
        Character(c2)->flags &= ~(CF_CCP);

    } else {
        game().login.leave(co->connection);
    }
}

/* a Labyrinth gatekeeper is gone; an NPC's record becomes its corpse */
Character npc_leaves_body(Character co, Character cn, int, unsigned long long)
{
    int n, in, m, cc;

    if (co.has(CF_LABKEEPER)) {
        int z;

        game().map.remove(co);

        co.destroy_items();
        co.hand().clear();
        co->gold = 0;
        for (z = 0; z < MAXINV; z++) {
            co->item[z] = 0;
        }
        for (z = 0; z < MAXWORN; z++) {
            co->worn[z] = 0;
        }

        co->used = USE_EMPTY;
        cn.use_labtransfer2(co);
        return Character();
    }

    // NPC death
    co.reset_status();
    if (co.is_usurp()) {
        give_back_connection(co);
    }
    chlog(co.nr(), "new npc body");
    if (co.has(CF_RESPAWN)) {
        co->flags = CF_BODY | CF_RESPAWN;
    } else {
        co->flags = CF_BODY;
    }
    co->a_hp = 0;
#ifdef KILLERONLY
    if ((cc = cn->npc_state.master) != 0 && Character(cc).is_player()) {
        co->corpse.owner = cc;
    } else if (cn.is_player()) {
        co->corpse.owner = cn.nr();
    } else {
        co->corpse.owner = 0;
    }
#else
    co->corpse.owner = 0;
#endif
    co->corpse.was_player = 0;
    co->corpse.age = 0;

    co->attack_cn = 0;
    co->skill_nr = 0;
    co->goto_x = 0;
    co->use_nr = 0;
    co->misc_action = 0;
    co->stunned = 0;
    co->retry = 0;
    co->current_enemy = 0;
    for (m = 0; m < 4; m++) {
        co->enemy[m] = 0;
    }

    for (n = 0; n < MAXSPELL; n++) {
        if (!(in = co->spell[n])) {
            continue;
        }
        co->spell[n] = 0;
        Item(in)->used = USE_EMPTY; // destroy spells all the time
    }
    // if killer is a player, check for special items in grave
    if (Character(cn.nr()).sane() && Character(cn.nr()).is_player()) {
        cn.sense_corpse(co, "You notice %s tumble into the grave of your victim.\n");
    }
    co.update();
    return co;
}

Character itself(Character c)
{
    return c;
}

/* an NPC whose master it is */
bool serves_its_master(Character c, Character master)
{
    return c->npc_state.master == master.nr();
}

/* a shopkeeper or quest giver: an alignment of 10000 */
bool is_shopkeeper_or_quest_giver(Character c)
{
    return c->alignment == 10000;
}

void count_npc_death(Character, Character)
{}

namespace {

/* a ghost companion's fights are its master's */
Character ghost_fights_for_master(Character c)
{
    return c->npc.die_at == 0 ? Character(c->npc_state.master) : c;
}

Character master_answers(Character c)
{
    return Character(c->npc_state.master);
}

void tell_master_spell_is_running_out(Character c, Item spell)
{
    int co;

    if ((co = c->npc_state.master) && (Character(co).sane() && Character(co).is_player()) &&
        (spell->temp == SK_BLESS || spell->temp == SK_PROTECT || spell->temp == SK_ENHANCE)) {
        Character(c.nr()).speak("My spell %s is running out, %s.", spell->name, Character(co)->name);
    }
}

} // namespace

const CharacterRules npc_rules{};

const CharacterRules companion_rules{
        .heal = {.spell_running_out = tell_master_spell_is_running_out},
        .fight = {.fights_for = ghost_fights_for_master, .answers_for = master_answers},
};
