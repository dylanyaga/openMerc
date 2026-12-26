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
 * Item kinds (game/items/kinds/item_kind.h): shrines and the staff of kill undead.
 */
#include "Common/spell_visuals.h"
#include "core/server.h"
#include "game/items/kinds/kinds.h"
#include "game/items/items.h"
#include <algorithm>
#include <bit>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/items/item_ticker.h"

namespace {

/* those who take part in the hunt for fire points, him and the best among them */
void tell_fire_ranks(Character c)
{
    const int own = c->player.fire_points;
    int better = 0, worse = 0, equal = 0;
    std::vector<Character> best;

    for (Character co : Character::all()) {
        const int points = co.is_player() ? co->player.fire_points : 0;
        if (!points) {
            continue;
        }
        better += points > own;
        worse += points < own;
        equal += points == own;
        if (!best.empty() && points > best[0]->player.fire_points) {
            best.clear();
        }
        if (best.empty() || points == best[0]->player.fire_points) {
            best.push_back(co);
        }
    }

    if (equal > 1) {
        c.log(1, "Your rank is %d, there are %d participating players of the same rank, %d are worse.\n", better + 1,
              equal - 1, worse);
    } else {
        c.log(1, "Your rank is %d and %d participating players are worse.\n", better + 1, worse);
    }
    c.log(1, " \n");

    const int most = best.empty() ? 0 : best[0]->player.fire_points;
    if (best.size() == 1) {
        c.log(1, "First place holder is %s with %d fire points.\n", best[0]->name, most);
    } else {
        c.log(1, "First place is shared by %d players, all with %d fire points:\n", (int)best.size(), most);
        c.log(1, " \n");
        for (Character co : best) {
            c.log(1, "%s\n", co->name);
        }
    }
    c.log(1, " \n");
}

/* true: what he offers is a fire point (or a fake one). It is counted and gone, and he hears how he stands */
bool take_fire_point(Character c, Item gift)
{
    const bool real = gift.sane() && strcmp(gift->description, "ONE FIRE POINT") == 0;

    if (!real && !(gift.sane() && strcmp(gift->description, "ONE FAKE POINT") == 0)) {
        return false;
    }
    if (real) {
        c->player.fire_points++;
        c.log(1, "One fire point accounted for. You now have %d fire points.\n", c->player.fire_points);
    } else {
        c.log(1, "Err, that's a fake point. You have %d fire points.\n", c->player.fire_points);
    }
    gift->used = USE_EMPTY;
    c.hand().clear();
    tell_fire_ranks(c);
    return true;
}

/* what the gods say to a gift worth at least so many times what they expect of his rank */
constexpr struct {
    int times;
    const char *text;
} THANKS[] = {{64, "The gods are madly in love with your offer.\n"},
              {32, "The gods love your offer very much.\n"},
              {16, "The gods love your offer.\n"},
              {8, "The gods are very pleased with your offer.\n"},
              {4, "The gods are pleased with your offer.\n"},
              {2, "The gods deemed your offer apropriate.\n"},
              {1, "The gods accepted your offer.\n"}};

/* the gift in his hand, a thing or money, goes to the gods; by its worth and a roll they change his luck */
void take_offering(Character c)
{
    const Item gift = c.hand().item(); /* none: it is money */
    const std::string what = gift ? " (" + std::string(gift->name) + ")" : "";
    int worth = gift ? gift->value * (gift.has(IF_UNIQUE) ? 4 : 1) : c.hand().money();

    if (gift) {
        gift->used = USE_EMPTY;
    }
    c.hand().clear();

    const int rank = c.rank() + 1;
    const int expected = rank * rank * rank * 4;
    worth += RANDOM(worth + 1);

    if (worth >= expected) {
        if (c.refill(MANA)) {
            c.log(0, "You feel the hand of the Goddess of Magic touch your mind.\n");
            c.show_spell_visual(SPELL_VISUAL_MANA);
        }
        c.log(1, "%s", std::ranges::find_if(THANKS, [&](const auto &t) { return worth >= expected * t.times; })->text);
        c->luck += worth / expected;
        chlog(c.nr(), "Increased luck by %d to %d for %dG %dS%s", worth / expected, c->luck, worth / 100, worth % 100,
              what.c_str());
    } else if (worth < expected / 8) {
        c.log(1, "You have angered the gods with your unworthy gift.\n");
        c->luck -= 2;
    } else if (worth < expected / 4) {
        c.log(1, "The gods sneer at your gift.\n");
        c->luck--;
    } else if (worth < expected / 2) {
        c.log(1, "The gods think you're cheap.\n");
    } else {
        c.log(1, "You feel that it takes more than this to please the gods.\n");
    }
}

/* how the gods feel about somebody with so much luck */
const char *mood_of_gods(int luck)
{
    return luck < -10000 ? "You feel that the gods are mad at you.\n"
           : luck < 0    ? "You feel that the gods are angry at you.\n"
           : luck < 100  ? "You feel that the gods stance towards you is neutral.\n"
           : luck < 1000 ? "You feel that the gods are pleased with you.\n"
                         : "You feel that the gods are very fond of you.\n";
}

} // namespace

static int shrine_use(Character c, Item)
{
    if (c.hand().empty()) {
        c.log(1, "You get the feeling that it would be apropriate to give the gods a present.\n");
        return 0;
    }
    if (take_fire_point(c, c.hand().item())) {
        return 0;
    }
    take_offering(c);
    c.log(1, " \n");
    c.log(1, "%s", mood_of_gods(c->luck));
    return 1;
}

/* the classes the shrine of change makes: the two attributes that must
   reach `need` (bare value) and the new template by sex */
struct ClassChange {
    int attrib[2];
    const char *attrib_name[2];
    int need;
    int male, female;
    const char *title;
};

const ClassChange to_archtemplar = {{AT_AGIL, AT_STREN}, {"agility", "strength"}, 90,
                                    CT_ARCHTEMPLAR_M,    CT_ARCHTEMPLAR_F,        "an Archtemplar"};
const ClassChange to_archharakim = {{AT_WILL, AT_INT}, {"willpower", "intuition"}, 90,
                                    CT_ARCHHARAKIM_M,  CT_ARCHHARAKIM_F,           "an Archharakim"};
const ClassChange to_warrior = {{AT_AGIL, AT_STREN}, {"agility", "strength"}, 60, CT_WARRIOR_M, CT_WARRIOR_F,
                                "a Warrior"};
const ClassChange to_sorcerer = {{AT_WILL, AT_INT}, {"willpower", "intuition"}, 60, CT_SORCERER_M, CT_SORCERER_F,
                                 "a Sorcerer"};

/* cn becomes the class, if its attributes are high enough; that takes the potion in his hand */
static void change_class(Character cn, const ClassChange &to)
{
    for (int k = 0; k < 2; k++) {
        if (cn->attrib[to.attrib[k]][ST_BARE] < to.need) {
            cn.log(1, "Your %s is too low. There is still room for improvement.\n", to.attrib_name[k]);
            return;
        }
    }

    if (cn->kindred & KIN_MALE) {
        god_minor_racechange(cn, to.male);
    } else {
        god_minor_racechange(cn, to.female);
    }

    cn.hand().item()->used = USE_EMPTY;
    cn.hand().clear();
    cn.log(1, "You are truly worthy to become %s. Congratulations, %s.\n", to.title, cn->name);
}

/* by the potion in his hand and what he is */
static int shrine_of_change_use(Character c, Item)
{
    const Item potion = c.hand().item();
    const int temp = potion ? potion->temp : 0;

    if (temp == IT_LIFEPOTION) {
        if (c->kindred & KIN_TEMPLAR) {
            change_class(c, to_archtemplar);
        } else if (c->kindred & KIN_HARAKIM) {
            change_class(c, to_archharakim);
        } else {
            c.log(1, "You are neither Templar nor Harakim.\n");
        }
    } else if (temp == IT_GREATERHEAL || temp == IT_GREATERHEAL2 || temp == IT_GREATERMANA || temp == IT_GREATERMANA2) {
        if (c->kindred & KIN_MERCENARY) {
            change_class(c, temp == IT_GREATERHEAL || temp == IT_GREATERHEAL2 ? to_warrior : to_sorcerer);
        } else {
            c.log(1, "You are not a Mercenary.\n");
        }
    } else {
        c.log(1, "Read the notes, my friend.\n");
    }
    return 0;
}

/* a new blade from Kwai for fifty luck; the ones that were his before are void now. None: he is told why, or there was
   no room for it */
static Item new_seyan_sword(Character c)
{
    for (Item old : Item::all()) {
        if (old->used == USE_ACTIVE && old->driver == IDR_SEYANSWORD &&
            SeyanSwordData(old).owner() == (unsigned int)c.nr()) {
            make_void(old);
        }
    }

    if (c->luck < 50) {
        c.log(0, "Kwai, the great goddess of war, deemed you unworthy to receive a new blade.\n");
        return Item();
    }

    const Item sword = Item::create_or_log(IT_SEYANSWORD, "Kwai's shrine");
    if (!sword) {
        return Item();
    }
    SeyanSwordData(sword).set_owner(c.nr());
    if (!c.receive(sword)) {
        return Item();
    }
    c.log(0, "Kwai, the great goddess of war, deemed you worthy to receive a new blade.\n");
    c->luck -= 50;
    return sword;
}

/* the shrines there are: the bits of all that are placed in the world (Studio can add more) */
static unsigned int seyan_shrines_placed()
{
    unsigned int bits = 0;

    for (Item shrine : Item::all()) {
        if (shrine->used == USE_ACTIVE && shrine->driver == IDR_SEYANSHRINE) {
            bits |= SeyanShrineData(shrine).bit();
        }
    }
    return bits;
}

/* Kwai's shrines: his sword is the stronger the more of them he has visited */
static int seyan_shrine_use(Character c, Item it)
{
    if (!(c->kindred & KIN_SEYAN_DU)) {
        c.log(0, "You have the feeling you're in the wrong place here.\n");
        return 0;
    }

    Item sword((int)c->worn[WN_RHAND]);
    if (!sword || sword->driver != IDR_SEYANSWORD || SeyanSwordData(sword).owner() != (unsigned int)c.nr()) {
        sword = new_seyan_sword(c);
        if (!sword) {
            return 0;
        }
    }

    if (!(c->player.seyan_shrines & SeyanShrineData(it).bit())) {
        c->player.seyan_shrines |= SeyanShrineData(it).bit();
        c.log(0, "You found a new shrine of Kwai!\n");
        c->luck += 10;
    }

    const int visited = std::popcount((unsigned int)c->player.seyan_shrines);
    c.log(1, "You have visited %d of the %d shrines of Kwai.\n", visited, std::popcount(seyan_shrines_placed()));

    sword->weapon[0] = 15 + visited * 4;
    sword->flags |= IF_UPDATE;
    sword->temp = 0;
    format_text(sword->description,
                "A huge, two-handed sword, engraved with runes and magic symbols. It bears the name %s.", c->name);
    c.update();
    return 0;
}

/* in the eighth part of the labyrinth: the one thing it wants brings another in return */
static int lab8_shrine_use(Character c, Item it)
{
    if (c.hand().empty()) {
        c.log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }

    const Item offer = c.hand().item(); /* none: it is money */
    if (!offer || offer->temp != Lab8ShrineData(it).offer()) {
        c.log(1, "The Goddess only wants her property back, and rejects your offer.\n");
        return 0;
    }

    c.hand().clear();
    offer->used = USE_EMPTY;
    chlog(c.nr(), "Offered %s at %s", offer->reference, it->reference);

    const Item gift = Item::create_or_log(Lab8ShrineData(it).gift(), "a lab 8 shrine");
    if (c.receive(gift)) {
        c.log(1, "The Goddess has given you a %s in return!\n", gift->reference);
    }
    return 1;
}

/* there too: for enough money it takes him to another place, and fills up his mana */
static int lab8_money_shrine_use(Character c, Item it)
{
    if (c.hand().empty()) {
        c.log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }
    if (!c.hand().holds_money()) {
        c.log(1, "Only money is accepted at this shrine.\n");
        return 0;
    }

    const int offer = c.hand().money();
    if ((unsigned int)offer < MoneyShrineData(it).price()) {
        c.log(1, "Your offering is not sufficient, and was rejected.\n");
        return 0;
    }

    chlog(c.nr(), "offered %dG at %s", offer / 100, it->reference);

    c.hand().clear();
    c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
    c.transfer_to(MoneyShrineData(it).x(), MoneyShrineData(it).y());
    if (c.refill(MANA)) {
        c.log(0, "You feel the hand of the Goddess of Magic touch your mind.\n");
        c.show_spell_visual(SPELL_VISUAL_MANA);
    } else {
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE); /* one picture a character: the refill's takes its place */
    }
    return 1;
}

/* the staff of kill undead, only when it is wielded: hurts every undead within eight tiles, and itself */
static int kill_undead_use(Character c, Item it)
{
    if (c->worn[WN_RHAND] != (unsigned int)it.nr()) {
        return 0;
    }

    c.show_spell_visual(SPELL_VISUAL_UNDEAD_CAST);

    for (int y = max(1, c->y - 8); y < min(MAPY, c->y + 8); y++) {
        for (int x = max(1, c->x - 8); x < min(MAPX, c->x + 8); x++) {
            const Character undead = Tile::at(x, y).character();

            if (!undead || !undead.has(CF_UNDEAD)) {
                continue;
            }
            const int ux = undead->x, uy = undead->y;
            undead.hurt(c, 500, Blow::holy);
            /* one it killed is gone from the tile: the picture stays where it stood */
            if (undead.has(CF_BODY) || undead->used != USE_ACTIVE || undead->x != ux || undead->y != uy) {
                fx_add_effect(FX_SPELLVISUAL, 0, ux, uy, SPELL_VISUAL_UNDEAD_KILL);
            } else {
                undead.show_spell_visual(SPELL_VISUAL_UNDEAD_HIT);
            }
        }
    }

    c.damage_worn(WN_RHAND, 500);
    return 1;
}

namespace {

/* shrine (item_shrines.cpp) */
const UserKind shrine{{.use_by = shrine_use}};
/* shrine of change (item_shrines.cpp) */
const UserKind shrine_of_change{{.use_by = shrine_of_change_use}};
/* the Seyan'du shrines (item_shrines.cpp) */
const UserKind seyan_shrine{{.use_by = seyan_shrine_use}};
/* lab 8 shrines with gems (item_shrines.cpp) */
const UserKind lab8_shrine{{.use_by = lab8_shrine_use}};
/* lab 8 shrine for the portal (offer money) (item_shrines.cpp) */
const UserKind lab8_money_shrine{{.use_by = lab8_money_shrine_use}};
/* staff of kill undead (item_shrines.cpp) */
const UserKind kill_undead{{.use_by = kill_undead_use}};
} // namespace

const ItemKind &shrine_kind = shrine;
const ItemKind &shrine_of_change_kind = shrine_of_change;
const ItemKind &seyan_shrine_kind = seyan_shrine;
const ItemKind &lab8_shrine_kind = lab8_shrine;
const ItemKind &lab8_money_shrine_kind = lab8_money_shrine;
const ItemKind &kill_undead_kind = kill_undead;
