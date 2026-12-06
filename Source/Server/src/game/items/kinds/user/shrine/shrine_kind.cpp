/*
 * ShrineKind (game/items/kinds/user/shrine/shrine_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/shrine/shrine_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/items/item_ticker.h"

int ShrineKind::use_by(Character c, Item it) const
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
            c->data[CHD_FIREPOINTS]++;
            c.log(1, "One fire point accounted for. You now have %d fire points.\n", c.data(CHD_FIREPOINTS));
        } else {
            c.log(1, "Err, that's a fake point. You have %d fire points.\n", c.data(CHD_FIREPOINTS));
        }

        Item(in2)->used = USE_EMPTY;
        c.hand().clear();

        for (Character co : Character::all()) {
            if (!(co.sane() && co.is_player())) {
                continue;
            }
            if (!co.data(CHD_FIREPOINTS)) {
                continue;
            }

            if (co.data(CHD_FIREPOINTS) > c.data(CHD_FIREPOINTS)) {
                better++;
            } else if (co.data(CHD_FIREPOINTS) < c.data(CHD_FIREPOINTS)) {
                worse++;
            } else {
                equal++;
            }
            if (co.data(CHD_FIREPOINTS) > bestval) {
                bestval = co.data(CHD_FIREPOINTS);
                bestcn = co.nr();
                bestcount = 0;
            }
            if (co.data(CHD_FIREPOINTS) == bestval) {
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
                if (!co.data(CHD_FIREPOINTS)) {
                    continue;
                }

                if (co.data(CHD_FIREPOINTS) == bestval) {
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
