/*
 * CharTemplate / ItemTemplate: handles on the template records
 * (game_world().char_templates, game_world().item_templates: struct character /
 * struct item in data.h). A live record's `temp` names its template
 * (Character::tmpl(), Item::tmpl()). See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_TEMPLATES_H
#define OPENMERC_ENTITY_TEMPLATES_H

#include "core/data.h"
#include "core/entity/ids.h"
#include "core/entity/handle.h"

using CharTemplateId = EntityId<struct CharTemplateTag, MAXTCHARS>;
using ItemTemplateId = EntityId<struct ItemTemplateTag, MAXTITEM>;

static_assert(!std::is_convertible_v<CharTemplateId, CharId> && !std::is_convertible_v<ItemTemplateId, ItemId>,
              "a template number is not a character or item number");

class CharTemplate : public Handle<CharTemplate, CharTemplateId, struct character> {
  public:
    using Handle::Handle;
    static auto &table()
    {
        return game_world().char_templates;
    }

    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    }
};

class ItemTemplate : public Handle<ItemTemplate, ItemTemplateId, struct item> {
  public:
    using Handle::Handle;
    static auto &table()
    {
        return game_world().item_templates;
    }

    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    }
    int driver() const
    {
        return rec().driver;
    }
};

#endif
