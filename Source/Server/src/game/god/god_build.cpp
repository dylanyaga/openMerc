/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Build mode (#build) and the palette it puts in the builder's pack. */

#include "core/server.h"
#include "app/game_log.h"
#include "game/god/god.h"

static int god_build_start(Character cn)
{
    int co, n, in;

    if ((co = cn->data[CHD_COMPANION])) {
        cn.log(0, "Get rid of %s first.\n", Character(co)->name);
        return 0;
    }
    /* Create char to hold inventory */
    co = Character::create(1, 0).nr();
    if (!co) {
        cn.log(0, "Could not create item holder for you.\n");
        return 0;
    }
    cn->data[CHD_COMPANION] = co;

    /* Transfer inventory */
    for (n = 0; n < MAXINV; n++) {
        in = cn->item[n];
        if (in) {
            Character(co)->item[n] = in;
            cn->item[n] = 0;
            Item(in)->carried = co;
        }
    }
    cn.hand().move_to(Character(co).hand());

    {
        // was sprintf, which ran past name[40] into reference for names over
        // 30 chars; the same for shorter names, cut to 30 chars otherwise
        char owner[sizeof(cn->name) + 1];

        snprintf(owner, sizeof(owner), "%.*s", (int)sizeof(cn->name), cn->name);
        snprintf(Character(co)->name, sizeof(Character(co)->name), "%.30s's holder", owner);
    }
    Character(co).place_at(10, 10);

    /* Set build mode flag */
    cn->flags |= CF_BUILDMODE;
    cn.update();

    return 1;
}

namespace {

/* what a builder carries in a build mode: a map flag marker, a sprite to paint, or an item template */
enum class BuildPick {
    Flag,
    Sprite,
    Template
};

/* a run of picks in build mode `mode`: count of them, from first up (a flag is one) */
struct BuildRun {
    int mode;
    BuildPick kind;
    int first;
    int count;
};

/* the picks of each build mode, in the order the builder sees them; a mode with none (or not listed)
   starts with the item templates upward from its number */
const BuildRun build_runs[] = {
        {0, BuildPick::Flag, MF_MOVEBLOCK, 1},
        {0, BuildPick::Flag, MF_SIGHTBLOCK, 1},
        {0, BuildPick::Flag, MF_INDOORS, 1},
        {0, BuildPick::Flag, MF_ARENA, 1},
        {0, BuildPick::Flag, MF_NOMONST, 1},
        {0, BuildPick::Flag, MF_BANK, 1},
        {0, BuildPick::Flag, MF_TAVERN, 1},
        {0, BuildPick::Flag, MF_NOMAGIC, 1},
        {0, BuildPick::Flag, MF_DEATHTRAP, 1},
        {0, BuildPick::Flag, MF_UWATER, 1},
        {0, BuildPick::Flag, MF_NOLAG, 1},
        {0, BuildPick::Flag, MF_NOFIGHT, 1},
        {0, BuildPick::Flag, MF_NOEXPIRE, 1},
        {0, BuildPick::Sprite, SPR_TUNDRA_GROUND, 1},
        {0, BuildPick::Sprite, SPR_DESERT_GROUND, 1},
        {0, BuildPick::Sprite, SPR_GROUND1, 1},
        {0, BuildPick::Sprite, SPR_WOOD_GROUND, 1},
        {0, BuildPick::Sprite, SPR_TAVERN_GROUND, 1},
        {0, BuildPick::Sprite, SPR_STONE_GROUND1, 1},
        {0, BuildPick::Sprite, SPR_STONE_GROUND2, 1},
        {0, BuildPick::Sprite, 1100, 1},
        {0, BuildPick::Sprite, 1099, 1},
        {0, BuildPick::Sprite, 1109, 1},
        {0, BuildPick::Sprite, 1118, 1},
        {0, BuildPick::Sprite, 1141, 1},
        {0, BuildPick::Sprite, 1158, 1},
        {0, BuildPick::Sprite, 1145, 1},
        {0, BuildPick::Sprite, 1014, 1},
        {0, BuildPick::Sprite, 1003, 1},
        {0, BuildPick::Sprite, 1005, 3},
        {0, BuildPick::Sprite, 402, 1},
        {0, BuildPick::Sprite, 500, 1},
        {0, BuildPick::Sprite, 558, 1},
        {0, BuildPick::Sprite, 596, 1},

        {1, BuildPick::Sprite, 520, 22},

        {2, BuildPick::Sprite, 542, 13},

        {3, BuildPick::Sprite, 130, 16},

        {4, BuildPick::Sprite, 170, 6},

        {331, BuildPick::Flag, MF_INDOORS, 1},
        {331, BuildPick::Sprite, 116, 3},
        {331, BuildPick::Sprite, 704, 1},

        {700, BuildPick::Flag, MF_INDOORS, 1},
        {700, BuildPick::Sprite, 950, 1},
        {700, BuildPick::Sprite, 959, 1},
        {700, BuildPick::Sprite, 16652, 4},

        {701, BuildPick::Sprite, 16430, MAXINV},

        {702, BuildPick::Sprite, 16470, 38},

        {703, BuildPick::Sprite, 16584, 15},

        {704, BuildPick::Sprite, 985, 4},

        {705, BuildPick::Sprite, 1118, 1},
        {705, BuildPick::Sprite, 989, 1},
        {705, BuildPick::Sprite, 16634, 8},

        {819, BuildPick::Flag, MF_INDOORS, 1},
        {819, BuildPick::Sprite, 16728, 1},

        {900, BuildPick::Sprite, 16933, 2},
        {900, BuildPick::Sprite, 16937, 1},

        {1000, BuildPick::Flag, MF_INDOORS, 1},
        {1000, BuildPick::Sprite, 1014, 1},
        {1000, BuildPick::Sprite, 704, 1},
        {1000, BuildPick::Template, 508, 12},
        {1000, BuildPick::Template, 522, 1},

        {1001, BuildPick::Flag, MF_INDOORS, 1},
        {1001, BuildPick::Sprite, 1118, 1},
        {1001, BuildPick::Template, 16, 2},
        {1001, BuildPick::Template, 45, 1},
        {1001, BuildPick::Template, 47, 1},
        {1001, BuildPick::Template, 19, 2},
        {1001, BuildPick::Template, 48, 2},
        {1001, BuildPick::Template, 606, 4},
        {1001, BuildPick::Template, 611, 1},

        {1002, BuildPick::Flag, MF_INDOORS, 1},
        {1002, BuildPick::Sprite, 16670, 1},
        {1002, BuildPick::Template, 800, 13},

        {1003, BuildPick::Sprite, 16980, 1},

        {1140, BuildPick::Sprite, 17064, 4},
};

} // namespace

static void god_build_equip(Character cn, int x)
{
    int n, m;

    m = 0;
    for (const BuildRun &run : build_runs) {
        if (run.mode != x) {
            continue;
        }
        for (int i = 0; i < run.count; i++) {
            switch (run.kind) {
            case BuildPick::Flag:
                cn->item[m++] = 0x40000000 | run.first;
                break;
            case BuildPick::Sprite:
                cn->item[m++] = 0x20000000 | (run.first + i);
                break;
            case BuildPick::Template:
                cn->item[m++] = run.first + i;
                break;
            }
        }
    }

    if (x < 1) {
        x = 1;
    }

    /* fill inventory with other stuff upward from last item */
    for (n = x; n < MAXTITEM && m < 40; n++) {
        if (ItemTemplate(n)->used == USE_EMPTY) {
            continue;
        }
        if (ItemTemplate(n)->flags & IF_TAKE) {
            continue;
        }
        if (ItemTemplate(n)->driver == IDR_MINEWALL && ItemTemplate(n)->data[IDD_MINE_REBUILD] == 0) {
            continue;
        }
        if (ItemTemplate(n)->driver == IDR_STONEPILE) {
            continue;
        }
        cn->item[m] = n;
        m++;
    }

    chlog(cn.nr(), "Now in build mode %d", x);
    cn.log(3, "Build mode %d\n", x);
}

void god_build(Character cn, int x)
{
    if (!cn.is_building()) {
        // build from non-build mode: start
        if (god_build_start(cn)) {
            god_build_equip(cn, x);
        }
    } else if (!x) {
        // build 0 from build mode: stop
        cn.leave_build_mode();
    } else {
        // switch to mode x
        god_build_equip(cn, x);
    }
}
