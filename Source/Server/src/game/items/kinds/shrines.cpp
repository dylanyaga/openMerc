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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/items/item_ticker.h"

static int shrine_use(Character c, Item it)
{
    int in2, val, rank, m;
    if (!c.hand().holds_money() && !c.hand().item()) { /* nothing, or a builder's marker */
        c.log(1, "You get the feeling that it would be apropriate to give the gods a present.\n");
        return 0;
    }
    in2 = c.hand().item().nr();

    if (Item(in2).sane() && (strcmp(Item(in2)->description, "ONE FIRE POINT") == 0 ||
                             strcmp(Item(in2)->description, "ONE FAKE POINT") == 0)) {
        int better = 0, worse = 0, equal = 0, bestval = 0, bestcn = 0, bestcount = 0;

        if (strcmp(Item(in2)->description, "ONE FIRE POINT") == 0) {
            c->player.fire_points++;
            c.log(1, "One fire point accounted for. You now have %d fire points.\n", c->player.fire_points);
        } else {
            c.log(1, "Err, that's a fake point. You have %d fire points.\n", c->player.fire_points);
        }

        Item(in2)->used = USE_EMPTY;
        c.hand().clear();

        for (Character co : Character::all()) {
            if (!(co.sane() && co.is_player())) {
                continue;
            }
            if (!co->player.fire_points) {
                continue;
            }

            if (co->player.fire_points > c->player.fire_points) {
                better++;
            } else if (co->player.fire_points < c->player.fire_points) {
                worse++;
            } else {
                equal++;
            }
            if (co->player.fire_points > bestval) {
                bestval = co->player.fire_points;
                bestcn = co.nr();
                bestcount = 0;
            }
            if (co->player.fire_points == bestval) {
                bestcount++;
            }
        }
        if (equal > 1) {
            c.log(1, "Your rank is %d, there are %d participating players of the same rank, %d are worse.\n",
                  better + 1, equal - 1, worse);
        } else {
            c.log(1, "Your rank is %d and %d participating players are worse.\n", better + 1, worse);
        }

        c.log(1, " \n");

        if (bestcount == 1) {
            c.log(1, "First place holder is %s with %d fire points.\n", Character(bestcn)->name, bestval);
        } else {
            c.log(1, "First place is shared by %d players, all with %d fire points:\n", bestcount, bestval);
            c.log(1, " \n");
            for (Character co : Character::all()) {
                if (!(co.sane() && co.is_player())) {
                    continue;
                }
                if (!co->player.fire_points) {
                    continue;
                }

                if (co->player.fire_points == bestval) {
                    c.log(1, "%s\n", co->name);
                }
            }
        }
        c.log(1, " \n");

        return 0;
    }

    bool coins = c.hand().holds_money();
    if (coins) {
        val = c.hand().money();
        c.hand().clear();
    } else {
        val = Item(in2)->value;
        if (Item(in2)->flags & IF_UNIQUE) {
            val *= 4;
        }
        Item(in2)->used = USE_EMPTY;
        c.hand().clear();
    }

    rank = c.rank() + 1;
    rank = rank * rank * rank * 4;
    val += RANDOM(val + 1);

    //      do_char_log(cn,2,"rank=%d, val=%d\n",rank,val);

    if (val >= rank) {
        if (c->a_mana < to_milli(c->mana[ST_TOTAL])) {
            c->a_mana = to_milli(c->mana[ST_TOTAL]);
            c.log(0, "You feel the hand of the Goddess of Magic touch your mind.\n");
            c.show_effect(FX_GOODMAGIC);
            c.show_spell_visual(SPELL_VISUAL_MANA);
        }

        if (val >= rank * 64) {
            //                      Character(cn)->luck+=64;
            c.log(1, "The gods are madly in love with your offer.\n");
        } else if (val >= rank * 32) {
            //                      Character(cn)->luck+=32;
            c.log(1, "The gods love your offer very much.\n");
        } else if (val >= rank * 16) {
            //                      Character(cn)->luck+=16;
            c.log(1, "The gods love your offer.\n");
        } else if (val >= rank * 8) {
            //                      Character(cn)->luck+=8;
            c.log(1, "The gods are very pleased with your offer.\n");
        } else if (val >= rank * 4) {
            //                      Character(cn)->luck+=4;
            c.log(1, "The gods are pleased with your offer.\n");
        } else if (val >= rank * 2) {
            //                      Character(cn)->luck+=2;
            c.log(1, "The gods deemed your offer apropriate.\n");
        } else {
            c.log(1, "The gods accepted your offer.\n");
        }
        if (val && rank) {
            m = val / rank;
            c->luck += m;
            if (coins) {
                chlog(c.nr(), "Increased luck by %d to %d for %dG %dS", m, c->luck, val / 100, val % 100);
            } else {
                chlog(c.nr(), "Increased luck by %d to %d for %dG %dS (%s)", m, c->luck, val / 100, val % 100,
                      Item(in2)->name);
            }
        }
    } else {
        if (val < rank / 8) {
            c.log(1, "You have angered the gods with your unworthy gift.\n");
            c->luck -= 2;
        } else if (val < rank / 4) {
            c.log(1, "The gods sneer at your gift.\n");
            c->luck--;
        } else if (val < rank / 2) {
            c.log(1, "The gods think you're cheap.\n");
        } else {
            c.log(1, "You feel that it takes more than this to please the gods.\n");
        }
    }

    c.log(1, " \n");

    if (c->luck < -10000) {
        c.log(1, "You feel that the gods are mad at you.\n");
    } else if (c->luck < 0) {
        c.log(1, "You feel that the gods are angry at you.\n");
    } else if (c->luck < 100) {
        c.log(1, "You feel that the gods stance towards you is neutral.\n");
    } else if (c->luck < 1000) {
        c.log(1, "You feel that the gods are pleased with you.\n");
    } else {
        c.log(1, "You feel that the gods are very fond of you.\n");
    }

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

static int shrine_of_change_use(Character c, Item it)
{
    int in2;
    if (!(in2 = c.hand().item().nr())) {
        c.log(1, "Read the notes, my friend.\n");
        return 0;
    }

    if (Item(in2)->temp == IT_LIFEPOTION) // potion of life
    {
        if (c->kindred & KIN_TEMPLAR) {
            change_class(c, to_archtemplar);
        } else if (c->kindred & KIN_HARAKIM) {
            change_class(c, to_archharakim);
        } else {
            c.log(1, "You are neither Templar nor Harakim.\n");
        }
        return 0;
    }

    if (Item(in2)->temp == IT_GREATERHEAL || Item(in2)->temp == IT_GREATERHEAL2) // greater healing potion
    {
        if (c->kindred & KIN_MERCENARY) {
            change_class(c, to_warrior);
        } else {
            c.log(1, "You are not a Mercenary.\n");
        }
        return 0;
    }

    if (Item(in2)->temp == IT_GREATERMANA || Item(in2)->temp == IT_GREATERMANA2) // greater mana potion
    {
        if (c->kindred & KIN_MERCENARY) {
            change_class(c, to_sorcerer);
        } else {
            c.log(1, "You are not a Mercenary.\n");
        }
        return 0;
    }
    c.log(1, "Read the notes, my friend.\n");
    return 0;
}

static int seyan_shrine_use(Character c, Item it)
{
    struct item tmp;
    int in2, bits;
    unsigned int bit;
    if (!(c->kindred & KIN_SEYAN_DU)) {
        c.log(0, "You have the feeling you're in the wrong place here.\n");
        return 0;
    }

    // remove old sword if necessary
    if (!(in2 = c->worn[WN_RHAND]) || Item(in2)->driver != IDR_SEYANSWORD ||
        SeyanSwordData(Item(in2)).owner() != (unsigned int)c.nr()) {
        for (Item sword : Item::all()) {
            if (sword->used != USE_ACTIVE) {
                continue;
            }
            if (sword->driver != IDR_SEYANSWORD) {
                continue;
            }
            if (SeyanSwordData(sword).owner() != (unsigned int)c.nr()) {
                continue;
            }

            tmp = ItemTemplate(IT_SEYANSWORD_VOID).rec();
            tmp.x = sword->x;
            tmp.y = sword->y;
            tmp.carried = sword->carried;
            tmp.temp = IT_SEYANSWORD_VOID;
            sword.rec() = tmp;
            sword->flags |= IF_UPDATE;
        }

        if (c->luck < 50) {
            c.log(0, "Kwai, the great goddess of war, deemed you unworthy to receive a new blade.\n");
            return 0;
        }

        in2 = Item::create(IT_SEYANSWORD).nr();
        c.take(Item(in2));
        SeyanSwordData(Item(in2)).set_owner(c.nr());
        c.log(0, "Kwai, the great goddess of war, deemed you worthy to receive a new blade.\n");
        c->luck -= 50;
    }

    if (!(c->player.seyan_shrines & SeyanShrineData(it).bit())) {
        c->player.seyan_shrines |= SeyanShrineData(it).bit();

        c.log(0, "You found a new shrine of Kwai!\n");
        c->luck += 10;
    }

    for (bits = 0, bit = 1; bit; bit <<= 1) {
        if (c->player.seyan_shrines & bit) {
            bits++;
        }
    }

    // the shrines there are: the bits of all the shrines placed in the world (the Studio can add more)
    unsigned int placed = 0;
    for (Item shrine : Item::all()) {
        if (shrine->used == USE_ACTIVE && shrine->driver == IDR_SEYANSHRINE) {
            placed |= SeyanShrineData(shrine).bit();
        }
    }
    int total = 0;
    for (bit = 1; bit; bit <<= 1) {
        if (placed & bit) {
            total++;
        }
    }

    c.log(1, "You have visited %d of the %d shrines of Kwai.\n", bits, total);

    Item(in2)->weapon[0] = 15 + bits * 4;
    Item(in2)->flags |= IF_UPDATE;
    Item(in2)->temp = 0;

    format_text(Item(in2)->description,
                "A huge, two-handed sword, engraved with runes and magic symbols. It bears the name %s.", c->name);

    c.update();

    return 0;
}

/* CS, 991127: Shrines in Lab 8 */
static int lab8_shrine_use(Character c, Item it)
{
    // data[0] = item accepted as offering
    // data[1] = item returned as gift

    int offer, gift;
    if (c.hand().empty()) {
        c.log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }

    /* CS, 991130: Forgot to check for money here. <Slap Elrac> */
    if (!(offer = c.hand().item().nr()) || (Item(offer)->temp != Lab8ShrineData(it).offer())) {
        c.log(1, "The Goddess only wants her property back, and rejects your offer.\n");
        return 0;
    }

    c.hand().clear();
    Item(offer)->used = USE_EMPTY;

    chlog(c.nr(), "Offered %s at %s", Item(offer)->reference, it->reference);

    gift = Item::create(Lab8ShrineData(it).gift()).nr();
    if (!c.take(Item(gift))) {
        c.hand().hold(Item(gift));
        Item(gift)->carried = c.nr();
    }
    c.log(1, "The Goddess has given you a %s in return!\n", Item(gift)->reference);

    return 1;
}

/* CS, 991127: Shrines in Lab 8 */
static int lab8_money_shrine_use(Character c, Item it)
{
    // data[0] = minimum offering accepted
    // data[1] = teleport coordinate x
    // data[2] = teleport coordinate y

    int offer;
    if (c.hand().empty()) {
        c.log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }

    if (!c.hand().holds_money()) {
        c.log(1, "Only money is accepted at this shrine.\n");
        return 0;
    }

    offer = c.hand().money();
    if ((unsigned int)offer < MoneyShrineData(it).price()) {
        c.log(1, "Your offering is not sufficient, and was rejected.\n");
        return 0;
    }

    chlog(c.nr(), "offered %dG at %s", offer / 100, it->reference);

    c.hand().clear();
    c.show_spell_visual(SPELL_VISUAL_TELEPORT_LEAVE);
    c.transfer_to(MoneyShrineData(it).x(), MoneyShrineData(it).y());
    if (c->a_mana < to_milli(c->mana[ST_TOTAL])) {
        c->a_mana = to_milli(c->mana[ST_TOTAL]);
        c.log(0, "You feel the hand of the Goddess of Magic touch your mind.\n");
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(SPELL_VISUAL_MANA);
    } else {
        c.show_spell_visual(SPELL_VISUAL_RECALL_ARRIVE); /* one picture a character: the refill's takes its place */
    }
    return 1;
}

static int kill_undead_use(Character c, Item it)
{
    int x, y, co;
    if (c->worn[WN_RHAND] != (unsigned int)it.nr()) {
        return 0;
    }

    c.show_effect(FX_CASTERMAGIC);
    c.show_spell_visual(SPELL_VISUAL_UNDEAD_CAST);

    for (y = c->y - 8; y < c->y + 8; y++) {
        if (y < 1 || y >= MAPY) {
            continue;
        }
        for (x = c->x - 8; x < c->x + 8; x++) {
            if (x < 1 || x >= MAPX) {
                continue;
            }
            if ((co = Tile::at(x, y)->ch) != 0) {
                if (Character(co).has(CF_UNDEAD)) {
                    const Character undead(co);
                    const int ux = undead->x, uy = undead->y;
                    undead.hurt(c, 500, 2);
                    undead.show_effect(FX_EVILMAGIC);
                    /* one it killed is gone from the tile: the picture stays where it stood */
                    if (undead.has(CF_BODY) || undead->used != USE_ACTIVE || undead->x != ux || undead->y != uy) {
                        fx_add_effect(FX_SPELLVISUAL, 0, ux, uy, SPELL_VISUAL_UNDEAD_KILL);
                    } else {
                        undead.show_spell_visual(SPELL_VISUAL_UNDEAD_HIT);
                    }
                }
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
