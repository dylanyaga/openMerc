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
#include "core/funcs.h"

int ShrineKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in2, val, rank, m;

    if (!cn) {
        return 0;
    }

    if ((in2 = world.chars[cn].citem) == 0) {
        Character(cn).log(1, "You get the feeling that it would be apropriate to give the gods a present.\n");
        return 0;
    }

    if (IS_SANEITEM(in2) && (strcmp(world.items[in2].description, "ONE FIRE POINT") == 0 ||
                             strcmp(world.items[in2].description, "ONE FAKE POINT") == 0)) {
        int better = 0, worse = 0, equal = 0, bestval = 0, bestcn = 0, bestcount = 0;

        if (strcmp(world.items[in2].description, "ONE FIRE POINT") == 0) {
            world.chars[cn].data[CHD_FIREPOINTS]++;
            Character(cn).log(1, "One fire point accounted for. You now have %d fire points.\n",
                              world.chars[cn].data[CHD_FIREPOINTS]);
        } else {
            Character(cn).log(1, "Err, that's a fake point. You have %d fire points.\n",
                              world.chars[cn].data[CHD_FIREPOINTS]);
        }

        world.items[in2].used = USE_EMPTY;
        world.chars[cn].citem = 0;

        for (m = 1; m < MAXCHARS; m++) {
            if (!IS_USEDCHAR(m)) {
                continue;
            }
            if (!IS_SANEPLAYER(m)) {
                continue;
            }
            if (!world.chars[m].data[CHD_FIREPOINTS]) {
                continue;
            }

            if (world.chars[m].data[CHD_FIREPOINTS] > world.chars[cn].data[CHD_FIREPOINTS]) {
                better++;
            } else if (world.chars[m].data[CHD_FIREPOINTS] < world.chars[cn].data[CHD_FIREPOINTS]) {
                worse++;
            } else {
                equal++;
            }
            if (world.chars[m].data[CHD_FIREPOINTS] > bestval) {
                bestval = world.chars[m].data[CHD_FIREPOINTS];
                bestcn = m;
                bestcount = 0;
            }
            if (world.chars[m].data[CHD_FIREPOINTS] == bestval) {
                bestcount++;
            }
        }
        if (equal > 1) {
            Character(cn).log(1,
                              "Your rank is %d, there are %d participating players of the same rank, %d are worse.\n",
                              better + 1, equal - 1, worse);
        } else {
            Character(cn).log(1, "Your rank is %d and %d participating players are worse.\n", better + 1, worse);
        }

        Character(cn).log(1, " \n");

        if (bestcount == 1) {
            Character(cn).log(1, "First place holder is %s with %d fire points.\n", world.chars[bestcn].name, bestval);
        } else {
            Character(cn).log(1, "First place is shared by %d players, all with %d fire points:\n", bestcount, bestval);
            Character(cn).log(1, " \n");
            for (m = 1; m < MAXCHARS; m++) {
                if (!IS_USEDCHAR(m)) {
                    continue;
                }
                if (!IS_SANEPLAYER(m)) {
                    continue;
                }
                if (!world.chars[m].data[CHD_FIREPOINTS]) {
                    continue;
                }

                if (world.chars[m].data[CHD_FIREPOINTS] == bestval) {
                    Character(cn).log(1, "%s\n", world.chars[m].name);
                }
            }
        }
        Character(cn).log(1, " \n");

        return 0;
    }

    if (in2 & 0x80000000) {
        val = in2 & 0x7fffffff;
        world.chars[cn].citem = 0;
    } else {
        val = world.items[in2].value;
        if (world.items[in2].flags & IF_UNIQUE) {
            val *= 4;
        }
        world.items[in2].used = USE_EMPTY;
        world.chars[cn].citem = 0;
    }

    rank = Character(cn).rank() + 1;
    rank = rank * rank * rank * 4;
    val += RANDOM(val + 1);

    //      do_char_log(cn,2,"rank=%d, val=%d\n",rank,val);

    if (val >= rank) {
        if (world.chars[cn].a_mana < world.chars[cn].mana[5] * 1000) {
            world.chars[cn].a_mana = world.chars[cn].mana[5] * 1000;
            Character(cn).log(0, "You feel the hand of the Goddess of Magic touch your mind.\n");
            fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
        }

        if (val >= rank * 64) {
            //                      world.chars[cn].luck+=64;
            Character(cn).log(1, "The gods are madly in love with your offer.\n");
        } else if (val >= rank * 32) {
            //                      world.chars[cn].luck+=32;
            Character(cn).log(1, "The gods love your offer very much.\n");
        } else if (val >= rank * 16) {
            //                      world.chars[cn].luck+=16;
            Character(cn).log(1, "The gods love your offer.\n");
        } else if (val >= rank * 8) {
            //                      world.chars[cn].luck+=8;
            Character(cn).log(1, "The gods are very pleased with your offer.\n");
        } else if (val >= rank * 4) {
            //                      world.chars[cn].luck+=4;
            Character(cn).log(1, "The gods are pleased with your offer.\n");
        } else if (val >= rank * 2) {
            //                      world.chars[cn].luck+=2;
            Character(cn).log(1, "The gods deemed your offer apropriate.\n");
        } else {
            Character(cn).log(1, "The gods accepted your offer.\n");
        }
        if (val && rank) {
            m = val / rank;
            world.chars[cn].luck += m;
            if (in2 & 0x80000000) {
                chlog(cn, "Increased luck by %d to %d for %dG %dS", m, world.chars[cn].luck, val / 100, val % 100);
            } else {
                chlog(cn, "Increased luck by %d to %d for %dG %dS (%s)", m, world.chars[cn].luck, val / 100, val % 100,
                      world.items[in2].name);
            }
        }
    } else {
        if (val < rank / 8) {
            Character(cn).log(1, "You have angered the gods with your unworthy gift.\n");
            world.chars[cn].luck -= 2;
        } else if (val < rank / 4) {
            Character(cn).log(1, "The gods sneer at your gift.\n");
            world.chars[cn].luck--;
        } else if (val < rank / 2) {
            Character(cn).log(1, "The gods think you're cheap.\n");
        } else {
            Character(cn).log(1, "You feel that it takes more than this to please the gods.\n");
        }
    }

    Character(cn).log(1, " \n");

    if (world.chars[cn].luck < -10000) {
        Character(cn).log(1, "You feel that the gods are mad at you.\n");
    } else if (world.chars[cn].luck < 0) {
        Character(cn).log(1, "You feel that the gods are angry at you.\n");
    } else if (world.chars[cn].luck < 100) {
        Character(cn).log(1, "You feel that the gods stance towards you is neutral.\n");
    } else if (world.chars[cn].luck < 1000) {
        Character(cn).log(1, "You feel that the gods are pleased with you.\n");
    } else {
        Character(cn).log(1, "You feel that the gods are very fond of you.\n");
    }

    return 1;
}

int KillUndeadKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    int x, y, co;

    if (!cn) {
        return 0;
    }

    if (world.chars[cn].worn[WN_RHAND] != (unsigned int)in) {
        return 0;
    }

    fx_add_effect(FX_CASTERMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);

    for (y = world.chars[cn].y - 8; y < world.chars[cn].y + 8; y++) {
        if (y < 1 || y >= MAPY) {
            continue;
        }
        for (x = world.chars[cn].x - 8; x < world.chars[cn].x + 8; x++) {
            if (x < 1 || x >= MAPX) {
                continue;
            }
            if ((co = world.map[x + y * MAPX].ch) != 0) {
                if (world.chars[co].flags & CF_UNDEAD) {
                    Character(co).hurt(Character(cn), 500, 2);
                    fx_add_effect(FX_EVILMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
                }
            }
        }
    }

    item_damage_worn(cn, WN_RHAND, 500);

    return 1;
}

int SeyanShrineKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();
    struct item tmp;
    int in2, n, bits;
    unsigned int bit;

    if (!cn) {
        return 0;
    }

    if (!(world.chars[cn].kindred & KIN_SEYAN_DU)) {
        Character(cn).log(0, "You have the feeling you're in the wrong place here.\n");
        return 0;
    }

    // remove old sword if necessary
    if (!(in2 = world.chars[cn].worn[WN_RHAND]) || world.items[in2].driver != IDR_SEYANSWORD ||
        world.items[in2].data[IDD_SEYANSWORD_OWNER] != (unsigned int)cn) {
        for (n = 1; n < MAXITEM; n++) {
            if (world.items[n].used != USE_ACTIVE) {
                continue;
            }
            if (world.items[n].driver != IDR_SEYANSWORD) {
                continue;
            }
            if (world.items[n].data[IDD_SEYANSWORD_OWNER] != (unsigned int)cn) {
                continue;
            }

            tmp = world.item_templates[IT_SEYANSWORD_VOID];
            tmp.x = world.items[n].x;
            tmp.y = world.items[n].y;
            tmp.carried = world.items[n].carried;
            tmp.temp = IT_SEYANSWORD_VOID;
            world.items[n] = tmp;
            world.items[n].flags |= IF_UPDATE;
        }

        if (world.chars[cn].luck < 50) {
            Character(cn).log(0, "Kwai, the great goddess of war, deemed you unworthy to receive a new blade.\n");
            return 0;
        }

        in2 = Item::create(IT_SEYANSWORD).nr();
        Character(cn).take(Item(in2));
        world.items[in2].data[IDD_SEYANSWORD_OWNER] = cn;
        Character(cn).log(0, "Kwai, the great goddess of war, deemed you worthy to receive a new blade.\n");
        world.chars[cn].luck -= 50;
    }

    if (!(world.chars[cn].data[CHD_SEYANSHRINES] & world.items[in].data[IDD_SEYANSHRINE_BIT])) {
        world.chars[cn].data[CHD_SEYANSHRINES] |= world.items[in].data[IDD_SEYANSHRINE_BIT];

        Character(cn).log(0, "You found a new shrine of Kwai!\n");
        world.chars[cn].luck += 10;
    }

    for (bits = 0, bit = 1; bit; bit <<= 1) {
        if (world.chars[cn].data[CHD_SEYANSHRINES] & bit) {
            bits++;
        }
    }

    Character(cn).log(1, "You have visited %d of the 20 shrines of Kwai.\n", bits);

    world.items[in2].weapon[0] = 15 + bits * 4;
    world.items[in2].flags |= IF_UPDATE;
    world.items[in2].temp = 0;

    sprintf(world.items[in2].description,
            "A huge, two-handed sword, engraved with runes and magic symbols. It bears the name %s.",
            world.chars[cn].name);

    Character(cn).update();

    return 0;
}

/* CS, 991127: Shrines in Lab 8 */
int Lab8ShrineKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();

    // data[0] = item accepted as offering
    // data[1] = item returned as gift

    int offer, gift;

    if (cn == 0) {
        return 0;
    }

    if ((offer = world.chars[cn].citem) == 0) {
        Character(cn).log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }

    /* CS, 991130: Forgot to check for money here. <Slap Elrac> */
    if ((offer & 0x80000000) || (world.items[offer].temp != world.items[in].data[IDD_L8SHRINE_OFFER])) {
        Character(cn).log(1, "The Goddess only wants her property back, and rejects your offer.\n");
        return 0;
    }

    world.chars[cn].citem = 0;
    world.items[offer].used = USE_EMPTY;

    chlog(cn, "Offered %s at %s", world.items[offer].reference, world.items[in].reference);

    gift = Item::create(world.items[in].data[IDD_L8SHRINE_GIFT]).nr();
    if (!Character(cn).take(Item(gift))) {
        world.chars[cn].citem = gift;
        world.items[gift].carried = cn;
    }
    Character(cn).log(1, "The Goddess has given you a %s in return!\n", world.items[gift].reference);

    return 1;
}

/* CS, 991127: Shrines in Lab 8 */
int Lab8MoneyShrineKind::use(Character c, Item it) const
{
    int cn = c.nr();
    int in = it.nr();

    // data[0] = minimum offering accepted
    // data[1] = teleport coordinate x
    // data[2] = teleport coordinate y

    int offer;

    if (cn == 0) {
        return 0;
    }

    if ((offer = world.chars[cn].citem) == 0) {
        Character(cn).log(1, "You get the feeling that it would be apropriate to give the Goddess a present.\n");
        return 0;
    }

    if ((offer & 0x80000000) == 0) {
        Character(cn).log(1, "Only money is accepted at this shrine.\n");
        return 0;
    }

    offer &= 0x7fffffff;
    if ((unsigned int)offer < world.items[in].data[IDD_MONEYSHRINE_PRICE]) {
        Character(cn).log(1, "Your offering is not sufficient, and was rejected.\n");
        return 0;
    }

    chlog(cn, "offered %dG at %s", offer / 100, world.items[in].reference);

    world.chars[cn].citem = 0;
    Character(cn).transfer_to(world.items[in].data[IDD_MONEYSHRINE_X], world.items[in].data[IDD_MONEYSHRINE_Y]);
    if (world.chars[cn].a_mana < world.chars[cn].mana[5] * 1000) {
        world.chars[cn].a_mana = world.chars[cn].mana[5] * 1000;
        Character(cn).log(0, "You feel the hand of the Goddess of Magic touch your mind.\n");
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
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
    int cn = c.nr();
    int in2;

    if (!cn) {
        return 0;
    }

    if (!(in2 = world.chars[cn].citem) || in2 & 0x80000000) {
        Character(cn).log(1, "Read the notes, my friend.\n");
        return 0;
    }

    if (world.items[in2].temp == IT_LIFEPOTION) // potion of life
    {
        if (world.chars[cn].kindred & KIN_TEMPLAR) {
            change_to_archtemplar(cn);
        } else if (world.chars[cn].kindred & KIN_HARAKIM) {
            change_to_archharakim(cn);
        } else {
            Character(cn).log(1, "You are neither Templar nor Harakim.\n");
        }
        return 0;
    }

    if (world.items[in2].temp == IT_GREATERHEAL || world.items[in2].temp == IT_GREATERHEAL2) // greater healing potion
    {
        if (world.chars[cn].kindred & KIN_MERCENARY) {
            change_to_warrior(cn);
        } else {
            Character(cn).log(1, "You are not a Mercenary.\n");
        }
        return 0;
    }

    if (world.items[in2].temp == IT_GREATERMANA || world.items[in2].temp == IT_GREATERMANA2) // greater mana potion
    {
        if (world.chars[cn].kindred & KIN_MERCENARY) {
            change_to_sorcerer(cn);
        } else {
            Character(cn).log(1, "You are not a Mercenary.\n");
        }
        return 0;
    }
    Character(cn).log(1, "Read the notes, my friend.\n");
    return 0;
}
