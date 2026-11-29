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

using CharTemplateId = EntityId<struct CharTemplateTag, MAXTCHARS>;
using ItemTemplateId = EntityId<struct ItemTemplateTag, MAXTITEM>;

static_assert(!std::is_convertible_v<CharTemplateId, CharId> && !std::is_convertible_v<ItemTemplateId, ItemId>,
              "a template number is not a character or item number");

class CharTemplate {
  public:
    constexpr CharTemplate() = default;
    constexpr explicit CharTemplate(CharTemplateId id) : id_(id)
    {}
    constexpr explicit CharTemplate(int n) : id_(n)
    {}

    constexpr CharTemplateId id() const
    {
        return id_;
    }
    constexpr int nr() const
    {
        return id_.value;
    }
    constexpr explicit operator bool() const
    {
        return id_.value != 0;
    }

    /* the record (unchecked: test sane() first where the number may be bad) */
    struct character &rec() const
    {
        return game_world().char_templates[id_.value];
    }
    struct character *operator->() const
    {
        return &game_world().char_templates[id_.value];
    }

    constexpr bool sane() const
    {
        return id_.sane();
    } /* IS_SANECTEMPLATE */
    bool used() const
    {
        return rec().used != USE_EMPTY;
    }
    bool sane_used() const
    {
        return sane() && used();
    }
    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    }

    constexpr bool operator==(const CharTemplate &o) const
    {
        return id_ == o.id_;
    }

  private:
    CharTemplateId id_;
};

class ItemTemplate {
  public:
    constexpr ItemTemplate() = default;
    constexpr explicit ItemTemplate(ItemTemplateId id) : id_(id)
    {}
    constexpr explicit ItemTemplate(int n) : id_(n)
    {}

    constexpr ItemTemplateId id() const
    {
        return id_;
    }
    constexpr int nr() const
    {
        return id_.value;
    }
    constexpr explicit operator bool() const
    {
        return id_.value != 0;
    }

    struct item &rec() const
    {
        return game_world().item_templates[id_.value];
    }
    struct item *operator->() const
    {
        return &game_world().item_templates[id_.value];
    }

    constexpr bool sane() const
    {
        return id_.sane();
    } /* IS_SANEITEMPLATE */
    bool used() const
    {
        return rec().used != USE_EMPTY;
    }
    bool sane_used() const
    {
        return sane() && used();
    }
    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    }
    int driver() const
    {
        return rec().driver;
    }

    constexpr bool operator==(const ItemTemplate &o) const
    {
        return id_ == o.id_;
    }

  private:
    ItemTemplateId id_;
};

#endif
