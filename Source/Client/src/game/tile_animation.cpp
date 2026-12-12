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
 * What each tile of the client's map shows (was engine.cpp): the sprite of its
 * item and its character from their state (status, speed, the tick), and the
 * offsets of the animation step. No drawing here: eng_display reads the
 * results (back, obj1, obj2, obj_xoff...) from the tiles.
 */
#include "core/compat.h"
#include "core/common.h"
#include "core/client.h"
#include "game/client_map.h"
#include "app/client_root.h"

static const unsigned char speedtab[20][20] = {
        //  1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, //20
        {1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, //19
        {1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1}, //18
        {1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1}, //17
        {1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1}, //16
        {1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 0, 1}, //15
        {1, 0, 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1}, //14
        {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0}, //13
        {0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1}, //12
        {0, 1, 0, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 0, 1}, //11
        {1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0}, //10
        {1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0}, //9
        {1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0}, //8
        {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, //7
        {0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0}, //6
        {0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0}, //5
        {0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0}, //4
        {0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}, //3
        {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}, //2
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}  //1
};

static int speedo(const cmap &t)
{
    return speedtab[t.ch_speed][client().world.ctick];
}

static int speedstep(const cmap &t, int d, int s, int update)
{
    int hard_step;
    int soft_step;
    int total_step;
    int speed;
    int dist;
    int z, m;

    speed = t.ch_speed;
    hard_step = t.ch_status - d;

    if (!update) {
        return 32 * hard_step / s;
    }

    z = client().world.ctick;
    soft_step = 0;
    m = hard_step;

    while (m) {
        z--;
        if (z < 0) {
            z = 19;
        }
        soft_step++;
        if (speedtab[speed][z]) {
            m--;
        }
    }
    while (1) {
        z--;
        if (z < 0) {
            z = 19;
        }
        if (speedtab[speed][z]) {
            break;
        }
        soft_step++;
    }

    z = client().world.ctick;
    total_step = soft_step;
    m = s - hard_step;

    while (1) {
        if (speedtab[speed][z]) {
            m--;
        }
        if (m < 1) {
            break;
        }
        z++;
        if (z > 19) {
            z = 0;
        }
        total_step++;
    }
    dist = 32 * (soft_step) / (total_step + 1);

    return dist;
}
//  0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10
static const int stattab[] = {0, 1, 1, 6, 6, 2, 3, 4, 5, 7, 4};

#define do_idle(ani, sprite) (sprite == 22480 ? ani : 0)

int animate_char(cmap &t)
{
    int tmp, update = 1;

    if (t.flags & STUNNED) {
        update = 0;
    }

    switch (t.ch_status) {
    // idle up
    case 0:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        t.idle_ani++;
        if (t.idle_ani > 7) {
            t.idle_ani = 0;
        }
        return t.ch_sprite + 0 + do_idle(t.idle_ani, t.ch_sprite);
    // idle down
    case 1:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        if (speedo(t) && update) {
            t.idle_ani++;
            if (t.idle_ani > 7) {
                t.idle_ani = 0;
            }
        }
        return t.ch_sprite + 8 + do_idle(t.idle_ani, t.ch_sprite);
    // idle left
    case 2:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        if (speedo(t) && update) {
            t.idle_ani++;
            if (t.idle_ani > 7) {
                t.idle_ani = 0;
            }
        }
        return t.ch_sprite + 16 + do_idle(t.idle_ani, t.ch_sprite);
    // idle right
    case 3:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        if (speedo(t) && update) {
            t.idle_ani++;
            if (t.idle_ani > 7) {
                t.idle_ani = 0;
            }
        }
        return t.ch_sprite + 24 + do_idle(t.idle_ani, t.ch_sprite);

    // idle left-up
    case 4:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        if (speedo(t) && update) {
            t.idle_ani++;
            if (t.idle_ani > 7) {
                t.idle_ani = 0;
            }
        }
        return t.ch_sprite + 32 + do_idle(t.idle_ani, t.ch_sprite);
    // idle left-down
    case 5:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        if (speedo(t) && update) {
            t.idle_ani++;
            if (t.idle_ani > 7) {
                t.idle_ani = 0;
            }
        }
        return t.ch_sprite + 40 + do_idle(t.idle_ani, t.ch_sprite);
    // idle right-up
    case 6:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        if (speedo(t) && update) {
            t.idle_ani++;
            if (t.idle_ani > 7) {
                t.idle_ani = 0;
            }
        }
        return t.ch_sprite + 48 + do_idle(t.idle_ani, t.ch_sprite);
    // idle right-down
    case 7:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        if (speedo(t) && update) {
            t.idle_ani++;
            if (t.idle_ani > 7) {
                t.idle_ani = 0;
            }
        }
        return t.ch_sprite + 56 + do_idle(t.idle_ani, t.ch_sprite);

    // walk up
    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
        t.obj_xoff = -speedstep(t, 16, 8, update) / 2;
        t.obj_yoff = speedstep(t, 16, 8, update) / 4;
        tmp = t.ch_sprite + (t.ch_status - 16) + 64;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 23:
        t.obj_xoff = -speedstep(t, 16, 8, update) / 2;
        t.obj_yoff = speedstep(t, 16, 8, update) / 4;
        tmp = t.ch_sprite + (t.ch_status - 16) + 64;
        if (speedo(t) && update) {
            t.ch_status = 16;
        }
        return tmp;

    // walk down
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
    case 29:
    case 30:
        t.obj_xoff = speedstep(t, 24, 8, update) / 2;
        t.obj_yoff = -speedstep(t, 24, 8, update) / 4;
        tmp = t.ch_sprite + (t.ch_status - 24) + 72;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 31:
        t.obj_xoff = speedstep(t, 24, 8, update) / 2;
        t.obj_yoff = -speedstep(t, 24, 8, update) / 4;
        tmp = t.ch_sprite + (t.ch_status - 24) + 72;
        if (speedo(t) && update) {
            t.ch_status = 24;
        }
        return tmp;

    // walk left
    case 32:
    case 33:
    case 34:
    case 35:
    case 36:
    case 37:
    case 38:
        t.obj_xoff = -speedstep(t, 32, 8, update) / 2;
        t.obj_yoff = -speedstep(t, 32, 8, update) / 4;
        tmp = t.ch_sprite + (t.ch_status - 32) + 80;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 39:
        t.obj_xoff = -speedstep(t, 32, 8, update) / 2;
        t.obj_yoff = -speedstep(t, 32, 8, update) / 4;
        tmp = t.ch_sprite + (t.ch_status - 32) + 80;
        if (speedo(t) && update) {
            t.ch_status = 32;
        }
        return tmp;

    // walk right
    case 40:
    case 41:
    case 42:
    case 43:
    case 44:
    case 45:
    case 46:
        t.obj_xoff = speedstep(t, 40, 8, update) / 2;
        t.obj_yoff = speedstep(t, 40, 8, update) / 4;
        tmp = t.ch_sprite + (t.ch_status - 40) + 88;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 47:
        t.obj_xoff = speedstep(t, 40, 8, update) / 2;
        t.obj_yoff = speedstep(t, 40, 8, update) / 4;
        tmp = t.ch_sprite + (t.ch_status - 40) + 88;
        if (speedo(t) && update) {
            t.ch_status = 40;
        }
        return tmp;

    // left+up
    case 48:
    case 49:
    case 50:
    case 51:
    case 52:
    case 53:
    case 54:
    case 55:
    case 56:
    case 57:
    case 58:
        t.obj_xoff = -speedstep(t, 48, 12, update);
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 48) * 8 / 12 + 96;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 59:
        t.obj_xoff = -speedstep(t, 48, 12, update);
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 48) * 8 / 12 + 96;
        if (speedo(t) && update) {
            t.ch_status = 48;
        }
        return tmp;

    // left+down
    case 60:
    case 61:
    case 62:
    case 63:
    case 64:
    case 65:
    case 66:
    case 67:
    case 68:
    case 69:
    case 70:
        t.obj_xoff = 0;
        t.obj_yoff = -speedstep(t, 60, 12, update) / 2;
        tmp = t.ch_sprite + (t.ch_status - 60) * 8 / 12 + 104;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 71:
        t.obj_xoff = 0;
        t.obj_yoff = -speedstep(t, 60, 12, update) / 2;
        tmp = t.ch_sprite + (t.ch_status - 60) * 8 / 12 + 104;
        if (speedo(t) && update) {
            t.ch_status = 60;
        }
        return tmp;

    // right+up
    case 72:
    case 73:
    case 74:
    case 75:
    case 76:
    case 77:
    case 78:
    case 79:
    case 80:
    case 81:
    case 82:
        t.obj_xoff = 0;
        t.obj_yoff = speedstep(t, 72, 12, update) / 2;
        tmp = t.ch_sprite + (t.ch_status - 72) * 8 / 12 + 112;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 83:
        t.obj_xoff = 0;
        t.obj_yoff = speedstep(t, 72, 12, update) / 2;
        tmp = t.ch_sprite + (t.ch_status - 72) * 8 / 12 + 112;
        if (speedo(t) && update) {
            t.ch_status = 72;
        }
        return tmp;

    // right+down
    case 84:
    case 85:
    case 86:
    case 87:
    case 88:
    case 89:
    case 90:
    case 91:
    case 92:
    case 93:
    case 94:
        t.obj_xoff = speedstep(t, 84, 12, update);
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 84) * 8 / 12 + 120;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 95:
        t.obj_xoff = speedstep(t, 84, 12, update);
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 84) * 8 / 12 + 120;
        if (speedo(t) && update) {
            t.ch_status = 84;
        }
        return tmp;

    // turn up to left-up
    case 96:
    case 97:
    case 98:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 96) + 128;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 99:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 96) + 128;
        if (speedo(t) && update) {
            t.ch_status = 96;
        }
        return tmp;

    // turn left-up to up
    case 100:
    case 101:
    case 102:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 100) + 132;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 103:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 100) + 132;
        if (speedo(t) && update) {
            t.ch_status = 100;
        }
        return tmp;

    // turn up to right-up
    case 104:
    case 105:
    case 106:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 104) + 136;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 107:
        tmp = t.ch_sprite + (t.ch_status - 104) + 136;
        if (speedo(t) && update) {
            t.ch_status = 104;
        }
        return tmp;

    // turn right-up to right
    case 108:
    case 109:
    case 110:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 108) + 140;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 111:
        tmp = t.ch_sprite + (t.ch_status - 108) + 140;
        if (speedo(t) && update) {
            t.ch_status = 108;
        }
        return tmp;

    // turn down to left-down
    case 112:
    case 113:
    case 114:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 112) + 144;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 115:
        tmp = t.ch_sprite + (t.ch_status - 112) + 144;
        if (speedo(t) && update) {
            t.ch_status = 112;
        }
        return tmp;

    // turn left-down to left
    case 116:
    case 117:
    case 118:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 116) + 148;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 119:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 116) + 148;
        if (speedo(t) && update) {
            t.ch_status = 116;
        }
        return tmp;

    // turn down to right-down
    case 120:
    case 121:
    case 122:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 120) + 152;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 123:
        tmp = t.ch_sprite + (t.ch_status - 120) + 152;
        if (speedo(t) && update) {
            t.ch_status = 120;
        }
        return tmp;

    // turn right-down to down
    case 124:
    case 125:
    case 126:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 124) + 156;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 127:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 124) + 156;
        if (speedo(t) && update) {
            t.ch_status = 124;
        }
        return tmp;

    // turn left to left-up
    case 128:
    case 129:
    case 130:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 128) + 160;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 131:
        tmp = t.ch_sprite + (t.ch_status - 128) + 160;
        if (speedo(t) && update) {
            t.ch_status = 128;
        }
        return tmp;

    // turn left-up to up
    case 132:
    case 133:
    case 134:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 132) + 164;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 135:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 132) + 164;
        if (speedo(t) && update) {
            t.ch_status = 132;
        }
        return tmp;

    // turn left to left-down
    case 136:
    case 137:
    case 138:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 136) + 168;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 139:
        tmp = t.ch_sprite + (t.ch_status - 136) + 168;
        if (speedo(t) && update) {
            t.ch_status = 136;
        }
        return tmp;

    // turn left-down to down
    case 140:
    case 141:
    case 142:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 140) + 172;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 143:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 140) + 172;
        if (speedo(t) && update) {
            t.ch_status = 140;
        }
        return tmp;

    // turn right to right-up
    case 144:
    case 145:
    case 146:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 144) + 176;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 147:
        tmp = t.ch_sprite + (t.ch_status - 144) + 176;
        if (speedo(t) && update) {
            t.ch_status = 144;
        }
        return tmp;

    // turn right-up to up
    case 148:
    case 149:
    case 150:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 148) + 180;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 151:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 148) + 180;
        if (speedo(t) && update) {
            t.ch_status = 148;
        }
        return tmp;

    // turn right to right-down
    case 152:
    case 153:
    case 154:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 152) + 184;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 155:
        tmp = t.ch_sprite + (t.ch_status - 152) + 184;
        if (speedo(t) && update) {
            t.ch_status = 152;
        }
        return tmp;

    // turn right-down to down
    case 156:
    case 157:
    case 158:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 156) + 188;
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 159:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 156) + 188;
        if (speedo(t) && update) {
            t.ch_status = 156;
        }
        return tmp;

    // misc up
    case 160:
    case 161:
    case 162:
    case 163:
    case 164:
    case 165:
    case 166:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 160) + 192 + ((int)(stattab[t.ch_stat_off]) << 5);
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 167:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 160) + 192 + ((int)(stattab[t.ch_stat_off]) << 5);
        if (speedo(t) && update) {
            t.ch_status = 160;
        }
        return tmp;

    // misc down
    case 168:
    case 169:
    case 170:
    case 171:
    case 172:
    case 173:
    case 174:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 168) + 200 + ((int)(stattab[t.ch_stat_off]) << 5);
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 175:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 168) + 200 + ((int)(stattab[t.ch_stat_off]) << 5);
        if (speedo(t) && update) {
            t.ch_status = 168;
        }
        return tmp;

    // misc left
    case 176:
    case 177:
    case 178:
    case 179:
    case 180:
    case 181:
    case 182:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 176) + 208 + ((int)(stattab[t.ch_stat_off]) << 5);
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 183:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 176) + 208 + ((int)(stattab[t.ch_stat_off]) << 5);
        if (speedo(t) && update) {
            t.ch_status = 176;
        }
        return tmp;

    // misc right
    case 184:
    case 185:
    case 186:
    case 187:
    case 188:
    case 189:
    case 190:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 184) + 216 + ((int)(stattab[t.ch_stat_off]) << 5);
        if (speedo(t) && update) {
            t.ch_status++;
        }
        return tmp;
    case 191:
        t.obj_xoff = 0;
        t.obj_yoff = 0;
        tmp = t.ch_sprite + (t.ch_status - 184) + 216 + ((int)(stattab[t.ch_stat_off]) << 5);
        if (speedo(t) && update) {
            t.ch_status = 184;
        }
        return tmp;

    default:
        xlog(0, "Unknown ch_status %d", t.ch_status);
        return t.ch_sprite;
    }
}

int animate_item(cmap &t)
{
    switch (t.it_status) {
    case 0:
        return t.it_sprite;
    case 1:
        return t.it_sprite;

    // four sprite animation, 2-step
    case 2:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite;

    case 3:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 2;

    case 4:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 4;

    case 5:
        if (speedtab[10][client().world.ctick]) {
            t.it_status = 2;
        }
        return t.it_sprite + 6;

    // two sprite animation, 1-step
    case 6:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite;

    case 7:
        if (speedtab[10][client().world.ctick]) {
            t.it_status = 6;
        }
        return t.it_sprite + 1;

    // eight sprite animation, 1-step
    case 8:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite;

    case 9:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 1;

    case 10:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 2;

    case 11:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 3;

    case 12:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 4;

    case 13:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 5;

    case 14:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 6;

    case 15:
        if (speedtab[10][client().world.ctick]) {
            t.it_status = 8;
        }
        return t.it_sprite + 7;

    // five sprite animation, 1-step, random
    case 16:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite;

    case 17:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 1;

    case 18:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 2;

    case 19:
        if (speedtab[10][client().world.ctick]) {
            t.it_status++;
        }
        return t.it_sprite + 3;

    case 20:
        if (speedtab[10][client().world.ctick]) {
            t.it_status = 16;
        }
        return t.it_sprite + 4;

    case 21:
        return t.it_sprite + (client().world.ticker & 63);

    default:
        xlog(0, "Unknown it_status");
        return t.it_sprite;
    }
}

void ClientMap::tick(void)
{
    int n, tmp;

    for (n = 0; n < TILEX * TILEY; n++) {
        tiles[n].back = 0;
        tiles[n].obj1 = 0;
        tiles[n].obj2 = 0;
        tiles[n].ovl_xoff = 0;
        tiles[n].ovl_yoff = 0;
    }

    for (n = 0; n < TILEX * TILEY; n++) {
        tiles[n].back = tiles[n].ba_sprite;

        // item
        if (tiles[n].it_sprite) {
            tmp = animate_item(tiles[n]);
            tiles[n].obj1 = tmp;
        }

        // character
        if (tiles[n].ch_sprite) {
            tmp = animate_char(tiles[n]);
            tiles[n].obj2 = tmp;
        }
    }
}
