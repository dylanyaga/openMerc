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
 * Creating: items and characters from their templates (unique items, the
 * item pool, made-up names), NPCs with their rare weapons and bonus items,
 * and a character's items going again. Static Item, Character and Npc
 * functions, declared in core/entity/item.h, character.h and player.h.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "core/helper.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"

/* a made-up name of two or three syllables */
static std::string make_name()
{
    static const char *syl1[] = {"thi",  "ar",  "an",  "un",  "iss", "ish", "urs", "ur",  "ent", "esh", "ash", "jey",
                                 "jay",  "dur", "lon", "lan", "len", "lun", "so",  "lur", "gar", "cry", "au",  "dau",
                                 "dei",  "zir", "zil", "sol", "luc", "ni",  "bus", "mid", "err", "doo", "do",  "al",
                                 "ea",   "jac", "ta",  "bi",  "vae", "rif", "tol", "nim", "ru",  "li",  "fro", "sam",
                                 "beut", "bil", "ga",  "nee", "ara", "rho", "dan", "va",  "lan", "cec", "cic", "cac",
                                 "cuc",  "ix",  "vea", "cya", "hie", "bo",  "ni",  "do",  "sar", "phe", "ho",  "cos",
                                 "sin",  "tan", "mul", "har", "gur", "tar", "a",   "e",   "i",   "o",   "u",   "je",
                                 "ho",   "if",  "jai", "coy", "ya",  "pa",  "pul", "pil", "rez", "rel", "rar", "dom",
                                 "rom",  "tom", "ar",  "ur",  "ir",  "er",  "yr",  "li",  "la",  "lu",  "lo"};
    static const char *syl2[] = {"tar", "tur", "kar", "kur", "kan", "tan", "gar", "gur", "run"};
    static const char *syl3[] = {"a", "e", "i", "o", "u"};

    const auto one_of = [](const auto &list) -> const char * {
        return list[(size_t)random() % std::size(list)];
    };
    std::string name = one_of(syl1);

    name[0] = (char)toupper((unsigned char)name[0]);
    name += one_of(syl2);
    if (random() % 2 == 0) {
        name += one_of(syl3);
    }
    return name;
}

Item Item::create(int temp)
{
    int n, m;
    unsigned long long prof;

    if (!ItemTemplate(temp).sane()) {
        return Item();
    }

    prof = game().profiler.start();

    if (ItemTemplate(temp)->used == USE_EMPTY) {
        xlog("god_create_item(): unused template.");
        game().profiler.stop(23, prof);
        return Item();
    }

    n = game().item_pool.take().nr();
    if (!n) {
        xlog("god_create_item (god.cpp): MAXITEM reached");
        game().profiler.stop(23, prof);
        return Item();
    }

    if (ItemTemplate(temp)->flags & IF_UNIQUE) {
        for (m = 1; m < MAXITEM; m++) {
            if (Item(m)->used != USE_EMPTY && Item(m)->temp == temp) {
                break;
            }
        }

        if (m < MAXITEM) {
            game().profiler.stop(23, prof);
            return Item();
        }
    }

    Item(n).rec() = ItemTemplate(temp).rec();
    Item(n)->temp = temp;

    game().profiler.stop(23, prof);

    return Item(n);
}

Item Item::create_or_log(int temp, const char *where)
{
    Item in = create(temp);
    if (!in) {
        xlog("god_create_item failed in %s", where);
    }
    return in;
}

Character Character::first_free()
{
    for (int n = 1; n < MAXCHARS; n++) {
        if (!Character(n).used()) {
            return Character(n);
        }
    }
    return Character();
}

namespace {

/* What someone new has by its template, whose slots hold the numbers of item templates: an item is made for each. An
   NPC's worn ones may be rare (create_for). False if one could not be made; those that were are in their slots. */
bool make_items(Character c, bool may_be_rare)
{
    bool all = true;
    const auto made = [&](Item it) {
        if (it) {
            it->carried = c.nr();
        } else {
            all = false;
        }
        return it.nr();
    };

    for (auto [slot, temp] : c.inventory()) {
        c->item[slot] = made(Item::create(temp.nr()));
    }
    for (auto [slot, temp] : c.worn()) {
        c->worn[slot] = made(may_be_rare ? Item::create_for(temp.nr(), c) : Item::create(temp.nr()));
    }
    if (c->citem) {
        c->citem = made(Item::create((int)c->citem));
    }
    return all;
}

/* the template's item numbers forgotten: it has nothing */
void without_items(Character c)
{
    for (auto [slot, temp] : c.inventory()) {
        c->item[slot] = 0;
    }
    for (auto [slot, temp] : c.worn()) {
        c->worn[slot] = 0;
    }
    c->citem = 0;
}

void without_spells(Character c)
{
    for (auto [slot, temp] : c.spells()) {
        c->spell[slot] = 0;
    }
}

} // namespace

Character Character::create(int temp, int withitems)
{
    int m;
    const Character c = first_free();

    if (!c) {
        xlog("god_create_char (god.cpp): MAXCHARS reached!");
        return Character();
    }

    c.rec() = CharTemplate(temp).rec();
    c->pass1 = RANDOM(0x3fffffff);
    c->pass2 = RANDOM(0x3fffffff);
    c->temp = temp;

    while (1) {
        copy_text(c->name, make_name().c_str());
        for (m = 1; m < MAXCHARS; m++) {
            if (m == c.nr()) {
                continue;
            }
            if (!strcmp(c->name, Character(m)->name)) {
                break;
            }
        }
        if (m == MAXCHARS) {
            break;
        }
    }
    copy_text(c->reference, c->name);

    format_text(c->description, "%s is a %s%s%s%s%s. %s%s%s looks somewhat nondescript.", c->name,
                (c->kindred & KIN_TEMPLAR) ? "Templar" : "", (c->kindred & KIN_HARAKIM) ? "Harakim" : "",
                (c->kindred & KIN_MERCENARY) ? "Mercenary" : "", (c->kindred & KIN_SEYAN_DU) ? "Seyan'Du" : "",
                !(c->kindred & (KIN_TEMPLAR | KIN_HARAKIM | KIN_MERCENARY | KIN_SEYAN_DU)) ? "Monster" : "",
                (c->kindred & KIN_MALE) ? "He" : "", (c->kindred & KIN_FEMALE) ? "She" : "",
                (c->kindred & KIN_MONSTER) ? "It" : "");

    /* the numbers start at 0; the texts (what an NPC says) stay as the template has them */
    {
        const char_layout::Player player = c->player;
        const char_layout::Npc npc = c->npc;
        int graves[40];

        memcpy(graves, c->npc_state.graves_seen, sizeof(graves));
        c->any = {};
        c->player = {};
        c->corpse = {};
        c->npc = {};
        c->npc_state = {};
        char_layout::copy_texts(c->player, player);
        char_layout::copy_texts(c->npc, npc);
        memcpy(c->npc_state.graves_seen, graves, sizeof(graves));
    }
    c.drop_orders();
    c->stunned = 0;
    c->retry = 0;
    c->dir = DX_DOWN;

    without_spells(c);
    if (!withitems) {
        without_items(c);
    } else if (!make_items(c, false)) {
        c.discard();
        return Character();
    }

    c->a_end = 1000000;
    c->a_hp = 1000000;
    c->a_mana = 1000000;

    c.update();

    return c;
}

void Character::discard() const
{
    destroy_items();
    rec().used = USE_EMPTY;
}

bool Character::place_or_discard(int x, int y) const
{
    if (nr() && place_near(x, y)) {
        return true;
    }
    if (nr()) {
        discard();
    }
    return false;
}

void Character::destroy_items() const
{
    const Character c = *this;
    const auto destroy = [](Item it) {
        if (it.sane()) { /* else the slot held a number that is no item's */
            it->used = USE_EMPTY;
        }
    };

    for (auto [slot, it] : c.inventory()) {
        c->item[slot] = 0;
        destroy(it);
    }
    for (auto [slot, it] : c.worn()) {
        c->worn[slot] = 0;
        destroy(it);
    }
    for (auto [slot, it] : c.spells()) {
        c->spell[slot] = 0;
        destroy(it);
    }
    destroy(c.hand().item());
    c.hand().clear();
    if (c.is_player()) {
        for (auto [slot, it] : c.depot()) {
            c->depot[slot] = 0;
            destroy(it);
        }
    }
    c.update();
}

Item Item::create_for(int temp, Character cn)
{
    int in = 0;

    /* an evil owner's weapon gets one roll per set, until one succeeds */
    for (int set = 0; set < RARE_SETS; set++) {
        if (!in && cn->alignment < 0 && !RANDOM(150)) {
            for (const RareWeapon &w : game().tables.rare_weapons) {
                if (w.plain == temp) {
                    in = Item::create(w.rare[set]).nr();
                    break;
                }
            }
        }
    }
    if (!in) {
        in = Item::create(temp).nr();
        if (in && Item(in)->max_damage > 0) {
            if (RANDOM(2)) {
                Item(in)->current_damage = Item(in)->max_damage + 1;
                Item(in).step_down();
            }
            Item(in)->current_damage = RANDOM(Item(in)->max_damage);
        }
    } else {
        xlog("%s got unique item %s.", cn->name, Item(in)->name);
    }

    return Item(in);
}

namespace {

/* the first free backpack slot gets, one time in `chance`, what `make` makes */
void maybe_give(Character c, int chance, Item (Populator::*make)(Character))
{
    for (int slot = 0; slot < MAXINV; slot++) {
        if (c->item[slot]) {
            continue;
        }
        if (RANDOM(chance) == 0) { /* asked here and not where it is made: making it costs time */
            if (const Item it = (game().populator.*make)(c)) {
                it->carried = c.nr();
                c->item[slot] = it.nr();
            }
        }
        return;
    }
}

/* an NPC finds a bonus item one time in this many; the more mana it has without meditating, the likelier */
int bonus_chance(Character c)
{
    int chance = 25;

    if (!c->skill[SK_MEDIT][ST_BARE]) {
        for (int mana : {15, 30, 65}) {
            chance -= c->a_mana > mana * 100 ? 6 : 0;
        }
    }
    return chance;
}

} // namespace

Npc Npc::spawn(int n, int drop)
{
    const Character c = first_free();

    if (!c) {
        xlog("MAXCHARS reached!\n");
        return Npc();
    }

    c.rec() = CharTemplate(n).rec();
    c->pass1 = RANDOM(0x3fffffff);
    c->pass2 = RANDOM(0x3fffffff);
    c->temp = n;

    without_spells(c);
    if (!make_items(c, true)) {
        c.discard();
        return Npc();
    }

    c->a_end = 1000000;
    c->a_hp = 1000000;
    if (c->skill[SK_MEDIT][ST_BARE]) {
        c->a_mana = 1000000;
    } else {
        c->a_mana = RANDOM(8) * RANDOM(8) * RANDOM(8) * RANDOM(8) * 100;
    }
    c->dir = DX_DOWN;
    c->any.awake = minutes(1);

    if (c->alignment < 0 && (!c.inventory().empty() || !c.worn().empty())) {
        maybe_give(c, bonus_chance(c), &Populator::bonus_item);
        maybe_give(c, 10000, &Populator::bonus_belt); /* a rainbow belt */
    }

    if (drop) {
        if (!c.place_at(c->x, c->y)) {
            printf("Could not drop char %d\n", n);
            c.discard();
            return Npc();
        }
    }

    c.update();
    return Npc(c);
}
