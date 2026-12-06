/*
 * ShrineOfChangeKind (game/items/kinds/user/shrine_of_change/shrine_of_change_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/shrine_of_change/shrine_of_change_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/items/item_ticker.h"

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
                                    CT_ARCHTEMPLAR_M,    CT_ARCHTEMPLAR_F,        "Archtemplar"};
const ClassChange to_archharakim = {{AT_WILL, AT_INT}, {"willpower", "intuition"}, 90,
                                    CT_ARCHHARAKIM_M,  CT_ARCHHARAKIM_F,           "Archharakim"};
const ClassChange to_warrior = {
        {AT_AGIL, AT_STREN}, {"agility", "strength"}, 60, CT_WARRIOR_M, CT_WARRIOR_F, "Warrior"};
const ClassChange to_sorcerer = {{AT_WILL, AT_INT}, {"willpower", "intuition"}, 60, CT_SORCERER_M, CT_SORCERER_F,
                                 "Sorcerer"};

/* cn becomes the class, if its attributes are high enough (was
   change_to_archtemplar, change_to_archharakim, change_to_warrior,
   change_to_sorcerer) */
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

    cn.log(1, "You are truly worthy to become a %s. Congratulations, %s.\n", to.title, cn->name);
}

int ShrineOfChangeKind::use_by(Character c, Item it) const
{
    int in2;
    if (!(in2 = c->citem) || in2 & 0x80000000) {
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
