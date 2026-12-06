/*
 * PotionKind (game/items/kinds/user/crafting/recipe/potion/potion_kind.h).
 */
#include "core/server.h"
#include "game/items/items.h"
#include "game/items/kinds/user/crafting/recipe/potion/potion_kind.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int PotionKind::result(Character c, Item it, Item herb) const
{
    int in3 = 0;

    if (it->temp == IT_FLASK) // empty OK
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_HEALPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_MANAPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLUEPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_YELLOWPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_GREENPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_REDGREENPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLUEGREENPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_YELLOWGREENPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_YELLOWTULIPPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_GREENPOTION) // green
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_ORANGEPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_YELLOWPOTION) // yellow
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_ORANGEPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLUEPOTION) // blue
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLACKPOTION) // black
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_ORANGEPOTION) // orange
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_LIFEPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_YELLOWGREENPOTION) // yellow green OK
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_REDYELLOWGREENPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLUEYELLOWGREENPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_REDGREENPOTION) // red green OK
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLUEREDGREENPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_REDYELLOWGREENPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLUEGREENPOTION) // blue green OK
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLUEREDGREENPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLUEYELLOWGREENPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLUEYELLOWGREENPOTION) // blue yellow green
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_AGILITYPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_BLUEREDGREENPOTION) // blue red green
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_AGILITYPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_REDYELLOWGREENPOTION) // jungle I
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_AGILITYPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else if (it->temp == IT_YELLOWTULIPPOTION) // yellow tulip
    {
        switch (herb->temp) {
        case IT_REDFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_PURPLEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_BLUEFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_GREENFLOWER:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER1:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER2:
            in3 = IT_BLACKPOTION;
            break;
        case IT_JUNGLEFLOWER3:
            in3 = IT_BLACKPOTION;
            break;
        case IT_YELLOWTULIP:
            in3 = IT_BLACKPOTION;
            break;
        default:
            c.log(0, "Sorry?\n");
            return 0;
        }
    } else {
        c.log(0, "Sorry?\n");
        return 0;
    }

    return in3;
}
