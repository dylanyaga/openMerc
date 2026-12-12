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
#include "core/common.h"
#include "Common/packet.h"
#include "Common/protocol_codes.h"
#include "core/client.h"
#include "app/app.h"
#include "app/client_root.h"
#include "platform/sound.h"
#include "net/commands.h"

void Commands::click_sound(void)
{
    app().sound->play("sfx/click.wav", -1000, 0);
}

/* a position: u16 x, u32 y (the original's layout) */
void Commands::at(int code, int x, int y, bool click)
{
    unsigned char buf[16] = {0};

    if (click) {
        click_sound();
    }
    buf[0] = (char)code;
    put_u16(buf + 1, (short)x);
    put_u32(buf + 3, (long)y);
    client().net.send(buf);
}

void Commands::one(int code, int v, bool click)
{
    unsigned char buf[16] = {0};

    if (click) {
        click_sound();
    }
    buf[0] = (char)code;
    put_u32(buf + 1, v);
    client().net.send(buf);
}

void Commands::three(int code, int a, int b, int c, bool click)
{
    unsigned char buf[16] = {0};

    if (click) {
        click_sound();
    }
    buf[0] = (char)code;
    put_u32(buf + 1, a);
    put_u32(buf + 5, b);
    put_u32(buf + 9, c);
    client().net.send(buf);
}

/* the world actions are framed messages; the click sound as before */
void Commands::post(const merc_Envelope &message, bool click)
{
    if (click) {
        click_sound();
    }
    client().net.post(message);
}

void Commands::mode(int speed)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_mode_tag;
    e.body.mode.speed = (uint32_t)speed;
    post(e, true);
}

void Commands::reset(void)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_reset_tag;
    post(e, true);
}

void Commands::exit_game(void)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_exit_tag;
    post(e, true);
}

void Commands::tile_action(pb_size_t tag, int x, int y, bool click)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = tag;
    e.body.move.x = (uint32_t)x; /* the six tile messages share one layout */
    e.body.move.y = (uint32_t)y;
    post(e, click);
}

void Commands::move(int x, int y)
{
    tile_action(merc_Envelope_move_tag, x, y, true);
}

void Commands::pickup(int x, int y)
{
    tile_action(merc_Envelope_pickup_tag, x, y, true);
}

void Commands::drop(int x, int y)
{
    tile_action(merc_Envelope_drop_tag, x, y, true);
}

void Commands::use(int x, int y)
{
    tile_action(merc_Envelope_use_tag, x, y, true);
}

void Commands::turn(int x, int y)
{
    tile_action(merc_Envelope_turn_tag, x, y, true);
}

void Commands::look_item(int x, int y)
{
    tile_action(merc_Envelope_look_item_tag, x, y, true);
}

void Commands::character_action(pb_size_t tag, int co, bool click)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = tag;
    e.body.attack.cn = (uint32_t)co; /* attack, give: just the number */
    post(e, click);
}

void Commands::attack(int co)
{
    character_action(merc_Envelope_attack_tag, co, true);
}

void Commands::give(int co)
{
    character_action(merc_Envelope_give_tag, co, true);
}

void Commands::look_at(pb_size_t tag, int co, bool click)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = tag;
    e.body.look.cn = (uint32_t)co & 0x7fff; /* look and auto_look: the number and the depot flag */
    e.body.look.depot = (co & 0x8000) != 0;
    post(e, click);
}

void Commands::look(int co)
{
    look_at(merc_Envelope_look_tag, co, true);
}

void Commands::shop(int co, int slot)
{
    at(CL_CMD_SHOP, co, slot, true);
}

void Commands::stat(int which, int times)
{
    at(CL_CMD_STAT, which, times, true);
}

void Commands::skill(int skill, int co, int strength)
{
    three(CL_CMD_SKILL, skill, co, strength, true);
}

void Commands::inv(InvAction what, int slot, int co)
{
    three(CL_CMD_INV, (int)what, slot, co, true);
}

void Commands::inv_look(int slot, int co)
{
    three(CL_CMD_INV_LOOK, slot, 0, co, true);
}

void Commands::move_quiet(int x, int y)
{
    tile_action(merc_Envelope_move_tag, x, y, false);
}

void Commands::look_quiet(int co)
{
    look_at(merc_Envelope_look_tag, co, false);
}

void Commands::autolook(int co)
{
    look_at(merc_Envelope_auto_look_tag, co, false);
}

void Commands::ctick(int ticker)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_tick_reply_tag;
    e.body.tick_reply.ticker = (uint32_t)ticker;
    post(e, false);
}

void Commands::say(const char *text)
{
    static const unsigned char codes[8] = {CL_CMD_INPUT1, CL_CMD_INPUT2, CL_CMD_INPUT3, CL_CMD_INPUT4,
                                           CL_CMD_INPUT5, CL_CMD_INPUT6, CL_CMD_INPUT7, CL_CMD_INPUT8};
    unsigned char buf[16];

    for (int piece = 0; piece < 8; piece++) {
        buf[0] = codes[piece];
        for (int n = 0; n < 15; n++) {
            buf[n + 1] = text[n + piece * 15];
        }
        client().net.send(buf);
    }
}
