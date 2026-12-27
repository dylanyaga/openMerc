/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Where the sprites stand in the messages of the server (Common/proto/merc.proto). The server looks here which names a
   client needs before a message, the client puts its own numbers there: a message with a sprite that is missing here would
   show nothing (a test compares it with merc.proto). */
#pragma once

#include <cstdint>

#include "Common/proto/gen/merc.pb.h"

/* f(sprite, is_somebody) for each sprite the tile tells, 0 too; is_somebody: it is one that walks, whose first picture
   stands for all */
template <class Tile, class F> void each_sprite_of_tile(Tile &t, F &&f)
{
    if (t.has_ba_sprite) {
        f(t.ba_sprite, false);
    }
    if (t.has_it_sprite) {
        f(t.it_sprite, false);
    }
    if (t.has_fg_sprite) {
        f(t.fg_sprite, false);
    }
    if (t.has_decor) {
        f(t.decor.sprite, false);
    }
    if (t.has_character) {
        f(t.character.sprite, true);
    }
}

/* the same for a whole message */
template <class Envelope, class F> void each_sprite(Envelope &e, F &&f)
{
    const auto rows = [&f](auto &row, pb_size_t count) {
        for (pb_size_t n = 0; n < count; n++) {
            f(row[n].sprite, false);
        }
    };

    switch (e.which_body) {
    case merc_Envelope_tiles_tag:
        for (pb_size_t n = 0; n < e.body.tiles.tile_count; n++) {
            each_sprite_of_tile(e.body.tiles.tile[n], f);
        }
        break;
    case merc_Envelope_slots_tag:
        rows(e.body.slots.slot, e.body.slots.slot_count);
        break;
    case merc_Envelope_hand_tag:
        f(e.body.hand.sprite, false);
        break;
    case merc_Envelope_look_at_tag:
        for (pb_size_t n = 0; n < e.body.look_at.worn_count; n++) {
            f(e.body.look_at.worn[n], false);
        }
        f(e.body.look_at.sprite, true);
        break;
    case merc_Envelope_look_slots_tag:
        rows(e.body.look_slots.slot, e.body.look_slots.slot_count);
        break;
    case merc_Envelope_quest_page_tag:
        rows(e.body.quest_page.line, e.body.quest_page.line_count);
        break;
    case merc_Envelope_quest_gifts_tag:
        rows(e.body.quest_gifts.gift, e.body.quest_gifts.gift_count);
        break;
    case merc_Envelope_quest_log_entry_tag:
        rows(e.body.quest_log_entry.line, e.body.quest_log_entry.line_count);
        break;
    default:
        break;
    }
}
