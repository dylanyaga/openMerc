/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"

#include <cmath>
#include "platform/platform.h"
#include "platform/keys.h"
#include "core/common.h"
#include "Common/packet.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/mouse.h"
#include "app/client_root.h"
#include "app/app.h"
#include "platform/sound.h"

void mouse_mapbox(int x, int y, int state)
{
    int tx, ty, m, keys;

    if (client().layout.world_zoom != 1.0f) { /* the world was drawn zoomed: ask where that point was unzoomed */
        int cx, cy;

        ui_zoom_centre(&cx, &cy);
        x = cx + (int)std::lround((float)(x - cx) / client().layout.world_zoom);
        y = cy + (int)std::lround((float)(y - cy) / client().layout.world_zoom);
    }
    x += 176 - 16;
    y += 8;

    tx = 2 * y + x - (client().layout.view_y * 2) - client().layout.view_x + ((TILEX - 34) / 2 * 32);
    ty = x - 2 * y + (client().layout.view_y * 2) - client().layout.view_x + ((TILEX - 34) / 2 * 32);
    ;

    if (tx < client().layout.map_x0 * 32 + 12 || tx > client().layout.map_x1 * 32 + 20 ||
        ty < client().layout.map_y0 * 32 + 12 || ty > client().layout.map_y1 * 32 + 20) {
        if (state == MS_LB_UP) {
            tx /= 32;
            ty /= 32;

            if (ty == 17 && (tx == 2 || tx == 3)) {
                client().input.xmove = 1;
            }
            if (tx == 17 && (ty == 6 || ty == 7)) {
                client().input.xmove = 2;
            }
            if (ty == 17 && (tx == 27 || tx == 28)) {
                client().input.xmove = 3;
            }
            if (tx == 17 && (ty == 31 || ty == 32)) {
                client().input.xmove = 4;
            }
        }
        return;
    }

    tx = tx / 32;
    ty = ty / 32;

    client().screen.tile_x = -1;
    client().screen.tile_y = -1;
    client().screen.tile_type = -1;
    if (tx < client().layout.map_x0 || tx > client().layout.map_x1) {
        return;
    }
    if (ty < client().layout.map_y0 || ty > client().layout.map_y1) {
        return;
    }

    m = tx + ty * TILEX;

    //  xlog("light=%d",map[m].light);
    //  xlog("ch_sprite=%d, nr=%d, id=%d",map[m].ch_sprite,map[m].ch_nr,map[m].ch_id);

    if (client().world.pl.citem == 46) // build
    {
        if (state == MS_RB_UP) {
            client().input.xmove = 0;
            client().commands.drop(client().world.map[m].x, client().world.map[m].y);
        }
        if (state == MS_LB_UP) {
            client().input.xmove = 0;
            client().commands.pickup(client().world.map[m].x, client().world.map[m].y);
        }
        client().screen.tile_type = 0;
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;
        client().input.hightlight = HL_MAP;
        return;
    }

    keys = 0;
    if (app().platform->key_down(VK_SHIFT)) {
        keys |= 1;
    }
    if (app().platform->key_down(VK_CONTROL)) {
        keys |= 2;
    }
    if (app().platform->key_down(VK_MENU)) {
        keys |= 4;
    }

    if (keys == 0) {
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;
        client().screen.tile_type = 0;

        if (state == MS_RB_UP) {
            client().input.xmove = 0;
            client().commands.turn(client().world.map[m].x, client().world.map[m].y);
        }
        if (state == MS_LB_UP) {
            client().input.xmove = 0;
            client().commands.move(client().world.map[m].x, client().world.map[m].y);
        }
        client().input.hightlight = HL_MAP;
        client().input.cursor_type = CT_WALK;
        return;
    }

    if (keys == 1) {
        if (client().world.pl.citem) {
            client().input.hightlight = HL_MAP;
            client().input.cursor_type = CT_DROP;
        } else if (client().world.map[m].flags & ISITEM) {
            ;
        } else if (client().world.map[m + 1 - TILEX].flags & ISITEM) {
            tx++;
            ty--;
        } else if (client().world.map[m + 2 - 2 * TILEX].flags & ISITEM) {
            tx += 2;
            ty -= 2;
        } else if (client().world.map[m + 1].flags & ISITEM) {
            tx++;
        } else if (client().world.map[m + TILEX].flags & ISITEM) {
            ty++;
        } else if (client().world.map[m - 1].flags & ISITEM) {
            tx--;
        } else if (client().world.map[m - TILEX].flags & ISITEM) {
            ty--;
        } else if (client().world.map[m + 1 + TILEX].flags & ISITEM) {
            tx++;
            ty++;
        } else if (client().world.map[m - 1 + TILEX].flags & ISITEM) {
            tx--;
            ty++;
        } else if (client().world.map[m - 1 - TILEX].flags & ISITEM) {
            tx--;
            ty--;
        } else if (client().world.map[m + 2].flags & ISITEM) {
            tx += 2;
        } else if (client().world.map[m + 2 * TILEX].flags & ISITEM) {
            ty += 2;
        } else if (client().world.map[m - 2].flags & ISITEM) {
            tx -= 2;
        } else if (client().world.map[m - 2 * TILEX].flags & ISITEM) {
            ty -= 2;
        } else if (client().world.map[m + 1 + 2 * TILEX].flags & ISITEM) {
            tx++;
            ty += 2;
        } else if (client().world.map[m - 1 + 2 * TILEX].flags & ISITEM) {
            tx--;
            ty += 2;
        } else if (client().world.map[m + 1 - 2 * TILEX].flags & ISITEM) {
            tx++;
            ty -= 2;
        } else if (client().world.map[m - 1 - 2 * TILEX].flags & ISITEM) {
            tx--;
            ty -= 2;
        } else if (client().world.map[m + 2 + 1 * TILEX].flags & ISITEM) {
            tx += 2;
            ty++;
        } else if (client().world.map[m - 2 + 1 * TILEX].flags & ISITEM) {
            tx -= 2;
            ty++;
        } else if (client().world.map[m + 2 - 1 * TILEX].flags & ISITEM) {
            tx += 2;
            ty--;
        } else if (client().world.map[m - 2 - 1 * TILEX].flags & ISITEM) {
            tx -= 2;
            ty--;
        } else if (client().world.map[m + 2 + 2 * TILEX].flags & ISITEM) {
            tx += 2;
            ty += 2;
        } else if (client().world.map[m - 2 + 2 * TILEX].flags & ISITEM) {
            tx -= 2;
            ty += 2;
        } else if (client().world.map[m - 2 - 2 * TILEX].flags & ISITEM) {
            tx -= 2;
            ty -= 2;
        }

        m = tx + ty * TILEX;
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;

        if (client().world.pl.citem && client().world.map[m].flags & ISITEM) {
            if (client().world.map[m].flags & ISUSABLE) {
                client().input.cursor_type = CT_USE;
            } else {
                client().input.cursor_type = CT_NONE;
            }
        } else if (client().world.map[m].flags & ISITEM) {
            client().input.hightlight = HL_MAP;
            if (client().world.map[m].flags & ISUSABLE) {
                client().input.cursor_type = CT_USE;
            } else {
                client().input.cursor_type = CT_TAKE;
            }
        }

        if (client().world.pl.citem && !(client().world.map[m].flags & ISITEM)) {
            if (state == MS_LB_UP) {
                client().input.xmove = 0;
                client().commands.drop(client().world.map[m].x, client().world.map[m].y);
            }
            client().screen.tile_type = 0;
        }
        if (client().world.map[m].flags & ISITEM) {
            if (state == MS_LB_UP) {
                if (client().world.map[m].flags & ISUSABLE) {
                    client().input.xmove = 0;
                    client().commands.use(client().world.map[m].x, client().world.map[m].y);
                    client().screen.noshop = 0;
                } else {
                    client().input.xmove = 0;
                    client().commands.pickup(client().world.map[m].x, client().world.map[m].y);
                }
            }
            if (state == MS_RB_UP) {
                client().input.xmove = 0;
                client().commands.look_item(client().world.map[m].x, client().world.map[m].y);
            }
            client().screen.tile_type = 1;
        }
        return;
    }

    if (keys == 2) {
        if (client().world.map[m].flags & ISCHAR) {
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 - TILEX].flags & ISCHAR) {
            tx++;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 - 2 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1].flags & ISCHAR) {
            tx++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + TILEX].flags & ISCHAR) {
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1].flags & ISCHAR) {
            tx--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - TILEX].flags & ISCHAR) {
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 + TILEX].flags & ISCHAR) {
            tx++;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 + TILEX].flags & ISCHAR) {
            tx--;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 - TILEX].flags & ISCHAR) {
            tx--;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2].flags & ISCHAR) {
            tx += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 * TILEX].flags & ISCHAR) {
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2].flags & ISCHAR) {
            tx -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 * TILEX].flags & ISCHAR) {
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 + 2 * TILEX].flags & ISCHAR) {
            tx++;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 + 2 * TILEX].flags & ISCHAR) {
            tx--;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 - 2 * TILEX].flags & ISCHAR) {
            tx++;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 - 2 * TILEX].flags & ISCHAR) {
            tx--;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 + 1 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 + 1 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 - 1 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 - 1 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 + 2 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 + 2 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 - 2 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        }

        m = tx + ty * TILEX;
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;

        if (client().world.map[m].flags & ISCHAR) {
            if (client().world.pl.citem) {
                client().input.cursor_type = CT_GIVE;
            } else {
                client().input.cursor_type = CT_HIT;
            }
        }

        if (client().world.map[m].flags & ISCHAR) {
            if (client().world.pl.citem && state == MS_LB_UP) {
                client().input.xmove = 0;
                client().commands.give(client().world.map[m].ch_nr);
            } else if (state == MS_LB_UP) {
                client().input.xmove = 0;
                client().commands.attack(client().world.map[m].ch_nr);
            } else if (state == MS_RB_UP) {
                client().input.xmove = 0;
                client().commands.look(client().world.map[m].ch_nr);
                client().screen.noshop = 0;
            }
            client().screen.tile_type = 2;
        }
    }

    if (keys == 4) {
        if (client().world.map[m].flags & ISCHAR) {
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 - TILEX].flags & ISCHAR) {
            tx++;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 - 2 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1].flags & ISCHAR) {
            tx++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + TILEX].flags & ISCHAR) {
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1].flags & ISCHAR) {
            tx--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - TILEX].flags & ISCHAR) {
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 + TILEX].flags & ISCHAR) {
            tx++;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 + TILEX].flags & ISCHAR) {
            tx--;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 - TILEX].flags & ISCHAR) {
            tx--;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2].flags & ISCHAR) {
            tx += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 * TILEX].flags & ISCHAR) {
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2].flags & ISCHAR) {
            tx -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 * TILEX].flags & ISCHAR) {
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 + 2 * TILEX].flags & ISCHAR) {
            tx++;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 + 2 * TILEX].flags & ISCHAR) {
            tx--;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 1 - 2 * TILEX].flags & ISCHAR) {
            tx++;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 1 - 2 * TILEX].flags & ISCHAR) {
            tx--;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 + 1 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 + 1 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty++;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 - 1 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 - 1 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty--;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m + 2 + 2 * TILEX].flags & ISCHAR) {
            tx += 2;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 + 2 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty += 2;
            client().input.hightlight = HL_MAP;
        } else if (client().world.map[m - 2 - 2 * TILEX].flags & ISCHAR) {
            tx -= 2;
            ty -= 2;
            client().input.hightlight = HL_MAP;
        }

        m = tx + ty * TILEX;
        client().screen.tile_x = tx;
        client().screen.tile_y = ty;

        if (client().world.map[m].flags & ISCHAR) {
            client().input.cursor_type = CT_SEL;
            if (state == MS_LB_UP) {
                client().input.xmove = 0;
                if (client().input.selected_char == client().world.map[m].ch_nr) {
                    client().input.selected_char = 0;
                } else {
                    client().input.selected_char = client().world.map[m].ch_nr;
                }
            } else if (state == MS_RB_UP) {
                client().input.xmove = 0;
                client().commands.look(client().world.map[m].ch_nr);
                client().screen.noshop = 0;
            }
            client().screen.tile_type = 2;
        } else if (state == MS_LB_UP) {
            client().input.selected_char = 0;
        }
    }
}
