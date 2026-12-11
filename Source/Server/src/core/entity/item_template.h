/*
 * ItemTemplate: a handle on an item template record
 * (game_world().item_templates, struct item in data.h). A live record's
 * `temp` names its template (Item::tmpl()). See core/entity.h.
 */
#ifndef OPENMERC_ENTITY_ITEM_TEMPLATE_H
#define OPENMERC_ENTITY_ITEM_TEMPLATE_H

#include "core/data.h"
#include "core/entity/ids.h"
#include "core/entity/handle.h"

using ItemTemplateId = EntityId<struct ItemTemplateTag, MAXTITEM>;

static_assert(!std::is_convertible_v<ItemTemplateId, ItemId>, "a template number is not an item number");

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
