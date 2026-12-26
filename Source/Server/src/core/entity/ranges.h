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
 * Ranges over records for range-for loops (entity.h):
 *
 *   for (Character co : Character::all())        every character in use
 *   for (Item it : Item::all())                  every item in use
 *                                                (Effect, CharTemplate and ItemTemplate too)
 *   for (auto [slot, it] : c.inventory())        c's filled inventory slots
 *   for (auto [slot, it] : c.worn())             ... worn slots
 *   for (auto [slot, it] : c.spells())           ... spell slots
 *   for (auto [slot, it] : c.depot())            ... depot slots
 *
 * All go in index order (1.. for the records, 0.. for the slots) and skip
 * what is empty (used == USE_EMPTY; a slot holding 0), as the loops they
 * replace did with their first `continue`. Each step reads the record as it
 * is then, so a loop body may change the current record or slot. A loop
 * that must see empty records or slots stays an index loop.
 */
#ifndef OPENMERC_ENTITY_RANGES_H
#define OPENMERC_ENTITY_RANGES_H

/* the handles H(1) .. H(max - 1) whose used() is true */
template <class H, int max> class UsedRange {
  public:
    class iterator {
      public:
        explicit iterator(int n) : n_(n)
        {}
        H operator*() const
        {
            return H(n_);
        }
        iterator &operator++()
        {
            do {
                n_++;
            } while (n_ < max && !H(n_).used());
            return *this;
        }
        bool operator!=(const iterator &o) const
        {
            return n_ != o.n_;
        }

      private:
        int n_;
    };

    iterator begin() const
    {
        return ++iterator(0);
    }
    iterator end() const
    {
        return iterator(max);
    }
};

/* a filled slot of a character's item array */
template <class ItemH> struct ItemSlot {
    int slot;
    ItemH it;
};

/* the filled slots of one of a character's item arrays: Array gives the
   array's size and reads slot n of a record */
template <class CharH, class ItemH, class Array> class SlotRange {
  public:
    class iterator {
      public:
        iterator(CharH c, int n) : c_(c), n_(n)
        {}
        ItemSlot<ItemH> operator*() const
        {
            return {n_, ItemH((int)Array::get(c_.rec(), n_))};
        }
        iterator &operator++()
        {
            do {
                n_++;
            } while (n_ < Array::size && !Array::get(c_.rec(), n_));
            return *this;
        }
        bool operator!=(const iterator &o) const
        {
            return n_ != o.n_;
        }

      private:
        CharH c_;
        int n_;
    };

    explicit SlotRange(CharH c) : c_(c)
    {}
    iterator begin() const
    {
        return ++iterator(c_, -1);
    }
    iterator end() const
    {
        return iterator(c_, Array::size);
    }
    bool empty() const
    {
        return !(begin() != end());
    }

  private:
    CharH c_;
};

#endif
