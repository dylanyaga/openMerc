/*
 * SeyanShrineKind (game/items/kinds/user/seyan_shrine/seyan_shrine_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/seyan_shrine/seyan_shrine_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game/items/item_data.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/effects/effect_kind.h"
#include "game/god/god.h"
#include "game/items/item_ticker.h"

int SeyanShrineKind::use_by(Character c, Item it) const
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

    if (!(c.data(CHD_SEYANSHRINES) & SeyanShrineData(it).bit())) {
        c->data[CHD_SEYANSHRINES] |= SeyanShrineData(it).bit();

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

    format_text(Item(in2)->description,
                "A huge, two-handed sword, engraved with runes and magic symbols. It bears the name %s.", c->name);

    c.update();

    return 0;
}
