/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Shrines: stat shrines, kill-undead, Seyan'Du, Lab 8, the shrine of change. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/items/items.h"
#include "app/game_log.h"
#include "game/effect_kind.h"
#include "game/god/god.h"
#include "game/items/item_ticker.h"

int ShrineKind::use(Character c, Item it) const
{
    int in2, val, rank, m;

    if (!c) {
        return 0;
    }

    if ((in2 = c->citem) == 0) {
        c.log(1, "You get the feeling that it would be apropriate to give the gods a present.\n");
        return 0;
    }

    if (Item(in2).sane() && (strcmp(Item(in2)->description, "ONE FIRE POINT") == 0 ||
                             strcmp(Item(in2)->description, "ONE FAKE POINT") == 0)) {
        int better = 0, worse = 0, equal = 0, bestval = 0, bestcn = 0, bestcount = 0;

        if (strcmp(Item(in2)->description, "ONE FIRE POINT") == 0) {
            c->data[CHD_FIREPOINTS]++;
            c.log(1, "One fire point accounted for. You now have %d fire points.\n", c.data(CHD_FIREPOINTS));
        } else {
            c.log(1, "Err, that's a fake point. You have %d fire points.\n", c.data(CHD_FIREPOINTS));
        }

        Item(in2)->used = USE_EMPTY;
        c->citem = 0;

        for (m = 1; m < MAXCHARS; m++) {
            if (!Character(m).used()) {
                continue;
            }
            if (!(Character(m).sane() && Character(m).is_player())) {
                continue;
            }
            if (!Character(m).data(CHD_FIREPOINTS)) {
                continue;
            }

            if (Character(m).data(CHD_FIREPOINTS) > c.data(CHD_FIREPOINTS)) {
                better++;
            } else if (Character(m).data(CHD_FIREPOINTS) < c.data(CHD_FIREPOINTS)) {
                worse++;
            } else {
                equal++;
            }
            if (Character(m).data(CHD_FIREPOINTS) > bestval) {
                bestval = Character(m).data(CHD_FIREPOINTS);
                bestcn = m;
                bestcount = 0;
            }
            if (Character(m).data(CHD_FIREPOINTS) == bestval) {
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
            for (m = 1; m < MAXCHARS; m++) {
                if (!Character(m).used()) {
                    continue;
                }
                if (!(Character(m).sane() && Character(m).is_player())) {
                    continue;
                }
                if (!Character(m).data(CHD_FIREPOINTS)) {
                    continue;
                }

                if (Character(m).data(CHD_FIREPOINTS) == bestval) {
                    c.log(1, "%s\n", Character(m)->name);
                }
            }
        }
        c.log(1, " \n");

        return 0;
    }

    if (in2 & 0x80000000) {
        val = in2 & 0x7fffffff;
        c->citem = 0;
    } else {
        val = Item(in2)->value;
        if (Item(in2)->flags & IF_UNIQUE) {
            val *= 4;
        }
        Item(in2)->used = USE_EMPTY;
        c->citem = 0;
    }

    rank = c.rank() + 1;
    rank = rank * rank * rank * 4;
    val += RANDOM(val + 1);

    //      do_char_log(cn,2,"rank=%d, val=%d\n",rank,val);

    if (val >= rank) {
        if (c->a_mana < c->mana[5] * 1000) {
            c->a_mana = c->mana[5] * 1000;
            c.log(0, "You feel the hand of the Goddess of Magic touch your mind.\n");
            fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
        }

        if (val >= rank * 64) {
            //                      world.chars[cn].luck+=64;
            c.log(1, "The gods are madly in love with your offer.\n");
        } else if (val >= rank * 32) {
            //                      world.chars[cn].luck+=32;
            c.log(1, "The gods love your offer very much.\n");
        } else if (val >= rank * 16) {
            //                      world.chars[cn].luck+=16;
            c.log(1, "The gods love your offer.\n");
        } else if (val >= rank * 8) {
            //                      world.chars[cn].luck+=8;
            c.log(1, "The gods are very pleased with your offer.\n");
        } else if (val >= rank * 4) {
            //                      world.chars[cn].luck+=4;
            c.log(1, "The gods are pleased with your offer.\n");
        } else if (val >= rank * 2) {
            //                      world.chars[cn].luck+=2;
            c.log(1, "The gods deemed your offer apropriate.\n");
        } else {
            c.log(1, "The gods accepted your offer.\n");
        }
        if (val && rank) {
            m = val / rank;
            c->luck += m;
            if (in2 & 0x80000000) {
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

int KillUndeadKind::use(Character c, Item it) const
{
    int x, y, co;

    if (!c) {
        return 0;
    }

    if (c->worn[WN_RHAND] != (unsigned int)it.nr()) {
        return 0;
    }

    fx_add_effect(FX_CASTERMAGIC, 0, c->x, c->y, 0);

    for (y = c->y - 8; y < c->y + 8; y++) {
        if (y < 1 || y >= MAPY) {
            continue;
        }
        for (x = c->x - 8; x < c->x + 8; x++) {
            if (x < 1 || x >= MAPX) {
                continue;
            }
            if ((co = Tile::at(x, y)->ch) != 0) {
                if (Character(co)->flags & CF_UNDEAD) {
                    Character(co).hurt(c, 500, 2);
                    fx_add_effect(FX_EVILMAGIC, 0, Character(co)->x, Character(co)->y, 0);
                }
            }
        }
    }

    item_damage_worn(c.nr(), WN_RHAND, 500);

    return 1;
}

int SeyanShrineKind::use(Character c, Item it) const
{
    struct item tmp;
    int in2, n, bits;
    unsigned int bit;

    if (!c) {
        return 0;
    }

    if (!(c->kindred & KIN_SEYAN_DU)) {
        c.log(0, "You have the feeling you're in the wrong place here.\n");
        return 0;
    }

    // remove old sword if necessary
    if (!(in2 = c->worn[WN_RHAND]) || Item(in2)->driver != IDR_SEYANSWORD ||
        Item(in2).data(IDD_SEYANSWORD_OWNER) != (unsigned int)c.nr()) {
        for (n = 1; n < MAXITEM; n++) {
            if (Item(n)->used != USE_ACTIVE) {
                continue;
            }
            if (Item(n)->driver != IDR_SEYANSWORD) {
                continue;
            }
            if (Item(n).data(IDD_SEYANSWORD_OWNER) != (unsigned int)c.nr()) {
                continue;
            }

            tmp = ItemTemplate(IT_SEYANSWORD_VOID).rec();
            tmp.x = Item(n)->x;
            tmp.y = Item(n)->y;
            tmp.carried = Item(n)->carried;
            tmp.temp = IT_SEYANSWORD_VOID;
            Item(n).rec() = tmp;
            Item(n)->flags |= IF_UPDATE;
        }

        if (c->luck < 50) {
            c.log(0, "Kwai, the great goddess of war, deemed you unworthy to receive a new blade.\n");
            return 0;
        }

        in2 = Item::create(IT_SEYANSWORD).nr();
        c.take(Item(in2));
        Item(in2).set_data(IDD_SEYANSWORD_OWNER, c.nr());
        c.log(0, "Kwai, the great goddess of war, deemed you worthy to receive a new blade.\n");
        c->luck -= 50;
    }

    if (!(c.data(CHD_SEYANSHRINES) & it->data[IDD_SEYANSHRINE_BIT])) {
        c->data[CHD_SEYANSHRINES] |= it.data(IDD_SEYANSHRINE_BIT);

        c.log(0, "You found a new shrine of Kwai!\n");
        c->luck += 10;
    }

    for (bits = 0, bit = 1; bit; bit <<= 1) {
        if (c.data(CHD_SEYANSHRINES) & bit) {
            bits++;
        }
    }

    c.log(1, "You have visited %d of the 20 shrines of Kwai.\n", bits);

    Item(in2)->weapon[0] = 15 + bits * 4;
    Item(in2)->flags |= IF_UPDATE;
    Item(in2)->temp = 0;

    sprintf(Item(in2)->description,
            "A huge, two-handed sword, engraved with runes and magic symbols. It bears the name %s.", c->name);

    c.update();

    return 0;
}

/* CS, 991127: Shrines in Lab 8 */
int Lab8ShrineKind::use(Character c, Item it) const
{
    // data[0] = item accepted as offering
    // data[1] = item returned as gift

    int offer, gift;

    if (!c) {
        return 0;
    }

    if ((offer = c->citem) == 0) {
        c.log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }

    /* CS, 991130: Forgot to check for money here. <Slap Elrac> */
    if ((offer & 0x80000000) || (Item(offer)->temp != it.data(IDD_L8SHRINE_OFFER))) {
        c.log(1, "The Goddess only wants her property back, and rejects your offer.\n");
        return 0;
    }

    c->citem = 0;
    Item(offer)->used = USE_EMPTY;

    chlog(c.nr(), "Offered %s at %s", Item(offer)->reference, it->reference);

    gift = Item::create(it.data(IDD_L8SHRINE_GIFT)).nr();
    if (!c.take(Item(gift))) {
        c->citem = gift;
        Item(gift)->carried = c.nr();
    }
    c.log(1, "The Goddess has given you a %s in return!\n", Item(gift)->reference);

    return 1;
}

/* CS, 991127: Shrines in Lab 8 */
int Lab8MoneyShrineKind::use(Character c, Item it) const
{
    // data[0] = minimum offering accepted
    // data[1] = teleport coordinate x
    // data[2] = teleport coordinate y

    int offer;

    if (!c) {
        return 0;
    }

    if ((offer = c->citem) == 0) {
        c.log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }

    if ((offer & 0x80000000) == 0) {
        c.log(1, "Only money is accepted at this shrine.\n");
        return 0;
    }

    offer &= 0x7fffffff;
    if ((unsigned int)offer < it.data(IDD_MONEYSHRINE_PRICE)) {
        c.log(1, "Your offering is not sufficient, and was rejected.\n");
        return 0;
    }

    chlog(c.nr(), "offered %dG at %s", offer / 100, it->reference);

    c->citem = 0;
    c.transfer_to(it.data(IDD_MONEYSHRINE_X), it.data(IDD_MONEYSHRINE_Y));
    if (c->a_mana < c->mana[5] * 1000) {
        c->a_mana = c->mana[5] * 1000;
        c.log(0, "You feel the hand of the Goddess of Magic touch your mind.\n");
        fx_add_effect(FX_GOODMAGIC, 0, c->x, c->y, 0);
    }
    return 1;
}

static void change_to_archtemplar(int cn)
{
    if (world.chars[cn].attrib[AT_AGIL][0] < 90) {
        Character(cn).log(1, "Your agility is too low. There is still room for improvement.\n");
        return;
    }
    if (world.chars[cn].attrib[AT_STREN][0] < 90) {
        Character(cn).log(1, "Your strength is too low. There is still room for improvement.\n");
        return;
    }

    if (world.chars[cn].kindred & KIN_MALE) {
        god_minor_racechange(cn, 544);
    } else {
        god_minor_racechange(cn, 549);
    }

    Character(cn).log(1, "You are truly worthy to become a Archtemplar. Congratulations, %s.\n", world.chars[cn].name);
}

static void change_to_archharakim(int cn)
{
    if (world.chars[cn].attrib[AT_WILL][0] < 90) {
        Character(cn).log(1, "Your willpower is too low. There is still room for improvement.\n");
        return;
    }
    if (world.chars[cn].attrib[AT_INT][0] < 90) {
        Character(cn).log(1, "Your intuition is too low. There is still room for improvement.\n");
        return;
    }

    if (world.chars[cn].kindred & KIN_MALE) {
        god_minor_racechange(cn, 545);
    } else {
        god_minor_racechange(cn, 550);
    }

    Character(cn).log(1, "You are truly worthy to become a Archharakim. Congratulations, %s.\n", world.chars[cn].name);
}

static void change_to_warrior(int cn)
{
    if (world.chars[cn].attrib[AT_AGIL][0] < 60) {
        Character(cn).log(1, "Your agility is too low. There is still room for improvement.\n");
        return;
    }
    if (world.chars[cn].attrib[AT_STREN][0] < 60) {
        Character(cn).log(1, "Your strength is too low. There is still room for improvement.\n");
        return;
    }

    if (world.chars[cn].kindred & KIN_MALE) {
        god_minor_racechange(cn, 547);
    } else {
        god_minor_racechange(cn, 552);
    }

    Character(cn).log(1, "You are truly worthy to become a Warrior. Congratulations, %s.\n", world.chars[cn].name);
}

static void change_to_sorcerer(int cn)
{
    if (world.chars[cn].attrib[AT_WILL][0] < 60) {
        Character(cn).log(1, "Your willpower is too low. There is still room for improvement.\n");
        return;
    }
    if (world.chars[cn].attrib[AT_INT][0] < 60) {
        Character(cn).log(1, "Your intuition is too low. There is still room for improvement.\n");
        return;
    }

    if (world.chars[cn].kindred & KIN_MALE) {
        god_minor_racechange(cn, 546);
    } else {
        god_minor_racechange(cn, 551);
    }

    Character(cn).log(1, "You are truly worthy to become a Sorcerer. Congratulations, %s.\n", world.chars[cn].name);
}

int ShrineOfChangeKind::use(Character c, Item it) const
{
    int in2;

    if (!c) {
        return 0;
    }

    if (!(in2 = c->citem) || in2 & 0x80000000) {
        c.log(1, "Read the notes, my friend.\n");
        return 0;
    }

    if (Item(in2)->temp == IT_LIFEPOTION) // potion of life
    {
        if (c->kindred & KIN_TEMPLAR) {
            change_to_archtemplar(c.nr());
        } else if (c->kindred & KIN_HARAKIM) {
            change_to_archharakim(c.nr());
        } else {
            c.log(1, "You are neither Templar nor Harakim.\n");
        }
        return 0;
    }

    if (Item(in2)->temp == IT_GREATERHEAL || Item(in2)->temp == IT_GREATERHEAL2) // greater healing potion
    {
        if (c->kindred & KIN_MERCENARY) {
            change_to_warrior(c.nr());
        } else {
            c.log(1, "You are not a Mercenary.\n");
        }
        return 0;
    }

    if (Item(in2)->temp == IT_GREATERMANA || Item(in2)->temp == IT_GREATERMANA2) // greater mana potion
    {
        if (c->kindred & KIN_MERCENARY) {
            change_to_sorcerer(c.nr());
        } else {
            c.log(1, "You are not a Mercenary.\n");
        }
        return 0;
    }
    c.log(1, "Read the notes, my friend.\n");
    return 0;
}
