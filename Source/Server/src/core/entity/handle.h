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
 * Handle<Self, Id, Record>: what every entity handle has (Character, Item,
 * Effect, CharTemplate, ItemTemplate): a typed number (Id, core/entity/ids.h),
 * its record in the World (Self::table(), the handle's array) and the checks
 * on it. A handle derives from it with itself as Self (`class Effect : public
 * Handle<Effect, EffectId, struct effect>`), takes its constructors
 * (`using Handle::Handle;`), names its array and adds its own methods.
 */
#ifndef OPENMERC_ENTITY_HANDLE_H
#define OPENMERC_ENTITY_HANDLE_H

#include "core/data.h"
#include "core/entity/ids.h"

template <class Self, class Id, class Record> class Handle {
  public:
    constexpr Handle() = default;
    constexpr explicit Handle(Id id) : id_(id)
    {}
    constexpr explicit Handle(int n) : id_(n)
    {}

    constexpr Id id() const
    {
        return id_;
    }
    constexpr int nr() const
    {
        return id_.value;
    }
    /* someone or something (not checked: sane()) */
    constexpr explicit operator bool() const
    {
        return id_.value != 0;
    }

    /* the record (unchecked: test sane() first where the number may be bad) */
    Record &rec() const
    {
        return Self::table()[id_.value];
    }
    Record *operator->() const
    {
        return &Self::table()[id_.value];
    }

    /* in range: 1..the array's size - 1 */
    constexpr bool sane() const
    {
        return id_.sane();
    }
    bool used() const
    {
        return rec().used != USE_EMPTY;
    }
    bool sane_used() const
    {
        return sane() && used();
    }

    friend constexpr bool operator==(const Self &a, const Self &b)
    {
        return a.id_ == b.id_;
    }

  private:
    Id id_;
};

#endif
