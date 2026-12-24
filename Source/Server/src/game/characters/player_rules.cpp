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
 * the player rules (game/characters/character_rules.h): the moon, drowning and wear, what a
 * player says, shows and leaves behind, and what its kills and death count.
 */
#include <stdio.h>

#include "Common/spell_visuals.h"
#include "core/server.h"
#include "core/entity.h"
#include "game/characters/character_rules.h"
#include "game/world/area.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"

namespace {

/* 10 at the new moon or in mayhem, 40 at the full moon (it wins), else 20 */
int moon_rate()
{
    int rate = 20;

    if ((globals()->flags & GF_MAYHEM) || globals()->newmoon) {
        rate = 10;
    }
    if (globals()->fullmoon) {
        rate = 40;
    }
    return rate;
}

void check_words(Character c, char *text)
{
    c.as_player().player_analyser(text);
}

bool talks_too_fast(Character c)
{
    c->player.say_count += CNTSAY;
    if (c->player.say_count > MAXSAY) {
        c.log(0, "Oops, you're a bit too fast for me!\n");
        return true;
    }
    return false;
}

/* a player's state: away from keyboard, a follower of the Purple One */
void tell_status(Character c, Character viewer)
{
    if (c->player.afk) {
        if (c->player.afk_text[0]) {
            viewer.log(0, "%s is away from keyboard; Message:\n", c->name);
            viewer.log(3, "  \"%s\"\n", c->player.afk_text);
        } else {
            viewer.log(0, "%s is away from keyboard.\n", c->name);
        }
    }

    if (c->kindred & KIN_PURPLE) {
        viewer.log(0, "%s is a follower of the Purple One.\n", c->reference);
    }
}

/* a player's past: deaths, saves, the Purples of Honor, a god's mark (text 3) */
void tell_history(Character c, Character viewer)
{
    const char *killer;

    if (c->player.deaths && !c.is_god()) {
        if (c->player.killed_by_character) {
            killer = Character(c->player.killed_by_character)->reference;
        } else if (c->player.killed_by_template) {
            killer = CharTemplate(c->player.killed_by_template)->reference;
        } else {
            killer = "unknown causes";
        }

        viewer.log(1, "%s died %d times, the last time on the day %d of the year %d, killed by %s %s.\n", c->reference,
                   c->player.deaths, c->player.death_date % 300, c->player.death_date / 300, killer,
                   game().areas.where(c->player.death_area % MAPX, c->player.death_area / MAPX).c_str());
    }

    if (c->player.times_saved && !c.is_god()) {
        viewer.log(1, "%s was saved from death %d times.\n", c->reference, c->player.times_saved);
    }

    if (c.has(CF_POH)) {
        if (c.has(CF_POH_LEADER)) {
            viewer.log(0, "%s is a Leader among the Purples of Honor.\n", c->reference);
        } else {
            viewer.log(0, "%s is a Purple of Honor.\n", c->reference);
        }
    }

    if (c->player.imp_mark[0]) {
        viewer.log(0, "%s\n", c->player.imp_mark);
    }
}

/* Character::die: a player killed someone or something (outside the arena) */
void credit_kill(Character cn, Character co, unsigned long long mf)
{
    int tmp, r1, r2;

    if (mf & MF_ARENA) {
        return;
    }
    cn->alignment -= co->alignment / 50;
    if (cn->alignment > 7500) {
        cn->alignment = 7500;
    }
    if (cn->alignment < -7500) {
        cn->alignment = -7500;
    }

    // becoming purple
    if (co->temp == CT_PRIEST) // add all other priests of the purple one here...
    {
        if (cn->kindred & KIN_PURPLE) {
            cn.log(1, "Ahh, that felt good!\n");
        } else {
            cn->player.purple_asked = globals()->ticker;
            cn.log(0, "So, you want to be a player killer, right?\n");
            cn.log(0, "To join the purple one and be a killer, type #purple now.\n");
            cn.show_effect(FX_GOODMAGIC);
        }
        cn.show_spell_visual(SPELL_VISUAL_PURPLE);
    }

    if (co.rules().death.angers_gods(co)) // shopkeepers & questgivers
    {
        cn.log(0, "You feel a god look into your soul. He seems to be angry.\n");

        cn->player.shop_kills++;
        if (cn->player.shop_kills < 50) {
            tmp = -cn->player.shop_kills * 100;
        } else {
            tmp = -5000;
        }
        cn->luck += tmp;
        chlog(cn.nr(), "Reduced luck by %d to %d for killing %s (%d, t=%d)", tmp, cn->luck, co->name, co.nr(),
              co->temp);
    }

    // update statistics
    r1 = cn.rank();
    r2 = co.rank();

    if (abs(r1 - r2) < 3) // aprox. own rank
    {
        cn->player.kills_at++; // overall counter
        if (co->any.group == 27) {
            cn->player.bskills_at++; // black stronghold counter
        }
    } else if (r2 > r1) // above own rank
    {
        cn->player.kills_above++;
        if (co->any.group == 27) {
            cn->player.bskills_above++;
        }
    } else // below own rank
    {
        cn->player.kills_below++;
        if (co->any.group == 27) {
            cn->player.bskills_below++;
        }
    }
    co.rules().death.killed_by_player(co, cn);
}

void killed_by_player(Character, Character cn)
{
    cn->player.player_kills++;
}

/* the dead player's statistics */
void note_death(Character co, Character cn)
{
    if (co->luck < 0) {
        co->luck = min(0, co->luck + 10);
    }

    // set killed by message (buggy!)
    co->player.deaths++;
    if (cn) {
        if (cn.is_player()) {
            co->player.killed_by_character = cn.nr();
            co->player.killed_by_template = 0;
        } else {
            co->player.killed_by_character = 0;
            co->player.killed_by_template = cn->temp;
        }
    } else {
        co->player.killed_by_character = 0;
        co->player.killed_by_template = 0;
    }
    co->player.death_date = globals()->mdday + globals()->mdyear * 300;
    co->player.death_area = XY2M(co->x, co->y);
}

/* to his temple, a little beside it when he died there; with no room at it (or no such place) to the Temple of Skua:
   put back where he died, on a death trap, he would die again, and again */
static void back_to_temple(Character co)
{
    const int aside = co->x == co->temple_x && co->y == co->temple_y ? 4 : 0;
    const int x = co->temple_x + aside, y = co->temple_y + aside;

    co->status = 0;
    game().map.remove(co);
    if ((SANEXY(x, y) && co.place_about(x, y)) || co.place_about(TEMPLE_OF_SKUA.x, TEMPLE_OF_SKUA.y)) {
        return;
    }
    game().map.place(co);
}

/* player death: clone the character into a body for the grave, which gets what was dropped; the player
   comes alive again at his temple */
Character leave_body(Character co, Character, int wimp, unsigned long long mf)
{
    int cc, in, m, tmp;

    // money in the hand joins the purse first (the item code below would take it for an item number)
    if (co.hand().holds_money()) {
        co->gold += co.hand().money();
        co.hand().clear();
    }

    // player death: clone char to resurrect him
    for (cc = 1; cc < MAXCHARS; cc++) {
        if (Character(cc)->used == USE_EMPTY) {
            break;
        }
    }
    if (cc == MAXCHARS) {
        chlog(co.nr(), "could not be cloned, all char slots full!");
        return Character(); // BAD kludge! But what can we do?
    }

    Character(cc).rec() = co.rec();

    if (co->gold && wimp < RANDOM(100)) {
        co->gold = 0;
    } else {
        Character(cc)->gold = 0;
    }

    for (auto [slot, it] : co.inventory()) {
        if (it.is_quest_item()) { /* it stays with him, whatever happens */
            Character(cc)->item[slot] = 0;
            continue;
        }
        if (!it.may_give()) {
            it->used = USE_EMPTY;
            co->item[slot] = 0;
            Character(cc)->item[slot] = 0;
            continue;
        }
        if (wimp <= RANDOM(100)) {
            co->item[slot] = 0;
            it->carried = cc;
            chlog(co.nr(), "Dropped %s (t=%d) in Grave", it->name, it->temp);
        } else {
            Character(cc)->item[slot] = 0;
        }
    }

    if ((in = co.hand().item().nr()) != 0) {
        if (Item(in).is_quest_item()) {
            Character(cc).hand().clear();
        } else if (!Item(in).may_give()) {
            Item(in)->used = USE_EMPTY;
            co.hand().clear();
            Character(cc).hand().clear();
        } else {
            if (wimp <= RANDOM(100)) {
                co.hand().clear();
                Item(in)->carried = cc;
                chlog(co.nr(), "Dropped %s (t=%d) in Grave", Item(in)->name, Item(in)->temp);
            } else {
                Character(cc).hand().clear();
            }
        }
    }

    for (auto [slot, it] : co.worn()) {
        if (!it.may_give()) {
            it->used = USE_EMPTY;
            co->worn[slot] = 0;
            Character(cc)->worn[slot] = 0;
            continue;
        }
        if (wimp <= RANDOM(100)) {
            co->worn[slot] = 0;
            it->carried = cc;
            chlog(co.nr(), "Dropped %s (t=%d) in Grave", it->name, it->temp);
        } else {
            Character(cc)->worn[slot] = 0;
        }
    }

    for (auto [slot, it] : co.spells()) {
        co->spell[slot] = Character(cc)->spell[slot] = 0;
        it->used = USE_EMPTY; // destroy spells all the time
    }

    back_to_temple(co);

    co->a_hp = 10000; // come alive! (10hp)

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
    co.reset_status();

    if (!co.is_god() && !wimp) {
        tmp = co->hp[ST_BARE] / 10;
        if (co->hp[ST_BARE] - tmp < 50) {
            tmp = co->hp[ST_BARE] - 50;
        }
        if (tmp > 0) {
            co.log(0, "You lost %d hitpoints permanently.\n", tmp);
            chlog(co.nr(), "Lost %d permanent hitpoints.", tmp);
            while (tmp) {
                co.as_player().lower_hp(); /* in the player branch: always one */
                tmp--;
            }
        } else {
            co.log(0, "You would have lost permanent hitpoints, but you're already at the minimum.\n");
        }

        tmp = co->mana[ST_BARE] / 10;
        if (co->mana[ST_BARE] - tmp < 50) {
            tmp = co->mana[ST_BARE] - 50;
        }
        if (tmp > 0) {
            co.log(0, "You lost %d mana permanently.\n", tmp);
            chlog(co.nr(), "Lost %d permanent mana.", tmp);
            while (tmp) {
                co.as_player().lower_mana(); /* in the player branch: always one */
                tmp--;
            }
        } else {
            co.log(0, "You would have lost permanent mana, but you're already at the minimum.\n");
        }

    } else if (wimp && !(mf & MF_ARENA)) {
        co.log(1, "Sometimes a Guardian Angel is really helpful...\n");
    }

    co.update();

    Character(cc).reset_status();
    chlog(cc, "new player body");
    Character(cc)->connection = 0;
    Character(cc)->flags = CF_BODY;
    Character(cc)->a_hp = 0;
    Character(cc)->corpse.owner = co.nr();
    Character(cc)->corpse.was_player = 1;
    Character(cc)->corpse.age = 0;

    Character(cc)->attack_cn = 0;
    Character(cc)->skill_nr = 0;
    Character(cc)->goto_x = 0;
    Character(cc)->use_nr = 0;
    Character(cc)->misc_action = 0;
    Character(cc)->stunned = 0;
    Character(cc)->retry = 0;
    Character(cc)->current_enemy = 0;
    for (m = 0; m < 4; m++) {
        Character(cc)->enemy[m] = 0;
    }
    Character(cc).update();
    game().map.place(Character(cc));
    return Character(cc);
}

/* bad luck (below 0): luck / 250 + 1 off */
int luck_penalty(Character c)
{
    return c->luck < 0 ? c->luck / 250 - 1 : 0;
}

bool serves_nobody(Character, Character)
{
    return false;
}

bool angers_no_gods(Character)
{
    return false;
}

} // namespace

const CharacterRules player_rules{
        .heal = {.moon_rate = moon_rate, .drowns = true, .wears_out_items = true},
        .speech = {.check_words = check_words, .talks_too_fast = talks_too_fast},
        .fight = {.pvp = true,
                  .mayhem_bonus = 0,
                  .luck_penalty = luck_penalty,
                  .weapon_wears = true,
                  .armor_wears = true,
                  .gives_exp_when_hit = false,
                  .serves = serves_nobody},
        .look = {.tell_status = tell_status, .announces_looks = true, .tell_history = tell_history},
        .death = {.credit_kill = credit_kill,
                  .angers_gods = angers_no_gods,
                  .killed_by_player = killed_by_player,
                  .note_death = note_death,
                  .leave_body = leave_body},
};
