/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "net/told_sprites.h"

#include <string>

#include "app/app.h"
#include "game/chat.h"

void ToldSprites::told(const merc_SpriteNames &names)
{
    for (pb_size_t n = 0; n < names.sprite_count; n++) {
        const merc_SpriteName &one = names.sprite[n];
        const int number = app().sprites.number_of(std::string(one.name));

        means(one.number, number ? number : unknown(one.name));
    }
}

void ToldSprites::means(uint32_t theirs, int ours)
{
    if (!theirs || theirs > ITEM_SPRITE_MAX) {
        return; /* (no such number) */
    }
    if (ours_.size() <= theirs) {
        ours_.resize((size_t)theirs + 1);
    }
    ours_[theirs] = ours;
}

int ToldSprites::ours(uint32_t theirs, bool is_somebody)
{
    if (!theirs) {
        return 0;
    }
    const int number = theirs < ours_.size() ? ours_[theirs] : 0;

    if (!number) {
        return unknown("number " + std::to_string(theirs));
    }
    return is_somebody && !app().sprites.is_character(number) ? app().sprites.end() : number;
}

int ToldSprites::unknown(const std::string &what)
{
    if (!complained_) {
        complained_ = true;
        xlog(1, "The server shows something this client has no picture of (%s). A newer client will have it.",
             what.c_str());
    }
    return app().sprites.end();
}
