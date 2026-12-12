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
 * Hand: what a character holds under the mouse cursor.
 */
#ifndef OPENMERC_CORE_ENTITY_CHARACTER_HAND_HAND_H
#define OPENMERC_CORE_ENTITY_CHARACTER_HAND_HAND_H

#include "core/entity/character.h"
#include "core/entity/item.h"

/* The record's citem holds one of three things: an item number, money
   (bit 31 set, the amount in silver below it) or, in build mode, a builder's
   marker (a map flag, a floor sprite or a template, build.cpp). Nothing is 0.
   Only this class reads or writes it (the ratchet's citem kind); everyone
   else asks for the one they mean and gets none for the others. */
class Hand {
  public:
    constexpr explicit Hand(Character c) : c_(c)
    {}

    /* nothing at all in the hand */
    bool empty() const
    {
        return !c_->citem;
    }
    /* the item held; none for money, a builder's marker (often a template
       number that is also some item's) or nothing */
    Item item() const
    {
        unsigned int in = c_->citem;
        return (in & money_bit) || c_.is_building() ? Item() : Item((int)in);
    }
    /* the money held, in silver; 0 for an item or nothing */
    int money() const
    {
        unsigned int in = c_->citem;
        return in & money_bit ? (int)(in & ~money_bit) : 0;
    }
    bool holds_money() const
    {
        return c_->citem & money_bit;
    }
    /* a builder's marker (build mode only) */
    int marker() const
    {
        return (int)c_->citem;
    }
    /* it is the item held */
    bool holds(Item it) const
    {
        return it && c_->citem == (unsigned int)it.nr();
    }

    /* it into the hand (whatever was there is forgotten; the caller sets
       it->carried) */
    void hold(Item it) const
    {
        c_->citem = it ? (unsigned int)it.nr() : 0;
    }
    void hold_money(int amount) const
    {
        c_->citem = amount > 0 ? money_bit | (unsigned int)amount : 0;
    }
    void hold_marker(int marker) const
    {
        c_->citem = (unsigned int)marker;
    }
    void clear() const
    {
        c_->citem = 0;
    }
    /* whatever this hand holds goes into other's, this one is left empty */
    void move_to(Hand other) const
    {
        other.c_->citem = c_->citem;
        c_->citem = 0;
    }
    /* the value as the client gets it (view_sync) */
    unsigned int raw() const
    {
        return c_->citem;
    }

  private:
    static constexpr unsigned int money_bit = 0x80000000u;
    Character c_;
};

inline Hand Character::hand() const
{
    return Hand(*this);
}

#endif
