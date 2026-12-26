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
 * CharTemplate: a handle on a character template record
 * (game_world().char_templates, struct character in data.h). A live
 * record's `temp` names its template (Character::tmpl()). See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_CHAR_TEMPLATE_H
#define OPENMERC_ENTITY_CHAR_TEMPLATE_H

#include <string>
#include "core/data.h"
#include "core/entity/ids.h"
#include "core/entity/handle.h"
#include "core/entity/ranges.h"

using CharTemplateId = EntityId<struct CharTemplateTag, MAXTCHARS>;

static_assert(!std::is_convertible_v<CharTemplateId, CharId>, "a template number is not a character number");

class CharTemplate : public Handle<CharTemplate, CharTemplateId, struct character> {
  public:
    using Handle::Handle;
    static auto &table()
    {
        return game_world().char_templates;
    }
    /* every one in use, from 1 in index order (core/entity/ranges.h) */
    static UsedRange<CharTemplate, MAXTCHARS> all()
    {
        return {};
    }

    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    }
    /* what a list of names says after it: an NPC and its kind have the same name */
    std::string standing() const
    {
        return has(CF_RESPAWN) ? "NPC at " + std::to_string(rec().x) + "," + std::to_string(rec().y) : "a kind";
    }
};

#endif
