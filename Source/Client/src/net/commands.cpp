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

/* the commands are framed messages; the click sound as before */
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
    if (tag == merc_Envelope_look_tag) {
        e.body.look.refresh = !click;
    }
    post(e, click);
}

void Commands::look(int co)
{
    look_at(merc_Envelope_look_tag, co, true);
}

void Commands::quest(merc_QuestAct_Action action, unsigned quest, unsigned co, unsigned choice)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_quest_act_tag;
    e.body.quest_act = {action, quest, co, choice};
    post(e, true);
}

void Commands::describe(int place, int slot, int x, int y, int co, bool depot, unsigned request)
{
    merc_Envelope e = merc_Envelope_init_zero;
    merc_Describe &d = e.body.describe;

    e.which_body = merc_Envelope_describe_tag;
    d.place = (merc_Describe_Place)place;
    d.slot = (uint32_t)slot;
    d.x = (uint32_t)x;
    d.y = (uint32_t)y;
    d.cn = (uint32_t)co;
    d.depot = depot;
    d.request = request;
    post(e, false);
}

void Commands::shop(int co, int slot)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_shop_tag;
    e.body.shop.cn = (uint32_t)co & 0x7fff; /* the number and the depot flag */
    e.body.shop.depot = (co & 0x8000) != 0;
    e.body.shop.slot = (uint32_t)slot;
    post(e, true);
}

void Commands::stat(int which, int times)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_stat_tag;
    e.body.stat.which = (uint32_t)which;
    e.body.stat.times = (uint32_t)times;
    post(e, true);
}

void Commands::skill(int skill, int co)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_skill_tag;
    e.body.skill.skill = (uint32_t)skill;
    e.body.skill.cn = (uint32_t)co;
    post(e, true);
}

void Commands::inv(InvAction what, int slot, int co)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_inv_tag;
    e.body.inv.action = (uint32_t)what;
    e.body.inv.slot = (uint32_t)slot;
    e.body.inv.cn = (uint32_t)co;
    post(e, true);
}

void Commands::inv_look(int slot)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_inv_look_tag;
    e.body.inv_look.slot = (uint32_t)slot;
    post(e, true);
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
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_say_tag;
    snprintf(e.body.say.text, sizeof(e.body.say.text), "%.119s", text);
    post(e, false);
}
