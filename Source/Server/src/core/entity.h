/*
 * Entity handles: Character and Item are a typed index into the World's
 * records (struct character / struct item, data.h). They own nothing and
 * are as cheap as the int they wrap; the records stay byte-identical on
 * disk. Methods replace the IS_* macros and, step by step, the free
 * helper functions that take a cn or in.
 *
 * CharId / ItemId are distinct types, so a character number can't be
 * passed where an item number is expected. Converting from a plain int is
 * explicit; .nr() gives the int back for code that isn't converted yet.
 *
 * The handles reach the records through the World (world.chars,
 * world.items: world.h).
 */
#ifndef OPENMERC_ENTITY_H
#define OPENMERC_ENTITY_H

#include <type_traits>

#include "core/gendefs.h"
#include "core/data.h"
#include "core/numbers.h"

template <typename Tag, int Max> struct EntityId {
    int value = 0;

    constexpr EntityId() = default;
    constexpr explicit EntityId(int v) : value(v)
    {}

    /* in range (1..Max-1); 0 is "none" */
    constexpr bool sane() const
    {
        return value > 0 && value < Max;
    }
    constexpr explicit operator bool() const
    {
        return value != 0;
    }
    constexpr bool operator==(const EntityId &o) const
    {
        return value == o.value;
    }
};

using CharId = EntityId<struct CharTag, MAXCHARS>;
using ItemId = EntityId<struct ItemTag, MAXITEM>;

/* the point of the types: no silent mix-ups */
static_assert(!std::is_convertible_v<CharId, ItemId> && !std::is_convertible_v<ItemId, CharId>,
              "character and item numbers must not convert into each other");
static_assert(!std::is_convertible_v<int, CharId> && !std::is_convertible_v<int, ItemId>,
              "a plain int must be converted explicitly");

class Item;

class Character {
  public:
    constexpr Character() = default;
    constexpr explicit Character(CharId id) : id_(id)
    {}
    constexpr explicit Character(int cn) : id_(cn)
    {}

    constexpr CharId id() const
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
    } /* someone (not checked: sane()) */

    /* the record (unchecked: test sane() first where the number may be bad) */
    struct character &rec() const
    {
        return world.chars[id_.value];
    }
    struct character *operator->() const
    {
        return &world.chars[id_.value];
    }

    /* number and state */
    constexpr bool sane() const
    {
        return id_.sane();
    }
    bool used() const
    {
        return rec().used != USE_EMPTY;
    }
    bool active() const
    {
        return sane() && rec().used == USE_ACTIVE;
    } /* IS_ACTIVECHAR */
    bool living() const
    {
        return sane() && rec().used != USE_EMPTY;
    } /* IS_LIVINGCHAR */
    bool sane_used() const
    {
        return sane() && used();
    }

    /* flags */
    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    }
    bool is_player() const
    {
        return has(CF_PLAYER);
    }
    bool is_staff() const
    {
        return has(CF_STAFF);
    }
    bool is_god() const
    {
        return has(CF_GOD);
    }
    bool is_imp() const
    {
        return has(CF_IMP);
    }
    bool is_usurp() const
    {
        return has(CF_USURP);
    }
    bool is_qm() const
    {
        return has(CF_IMP | CF_USURP);
    }
    bool is_ccp() const
    {
        return has(CF_CCP);
    }
    bool is_building() const
    {
        return has(CF_BUILDMODE);
    }
    bool is_invisible() const
    {
        return has(CF_INVISIBLE);
    }
    bool is_ignoring_spells() const
    {
        return has(CF_SPELLIGNORE);
    }
    bool is_body() const
    {
        return has(CF_BODY);
    }

    /* kind */
    bool is_purple() const
    {
        return (rec().kindred & KIN_PURPLE) != 0;
    }
    bool is_female() const
    {
        return (rec().kindred & KIN_FEMALE) != 0;
    }
    bool is_companion() const
    {
        return sane() && rec().temp == CT_COMPANION;
    } /* checks the number */

    /* data[] slots (chardata.h names); the records are packed, so no references */
    int data(int slot) const
    {
        return rec().data[slot];
    }
    void set_data(int slot, int v) const
    {
        rec().data[slot] = v;
    }
    int group() const
    {
        return rec().data[CHD_GROUP];
    }
    Character master() const
    {
        return Character(rec().data[CHD_MASTER]);
    } /* NPCs */
    Character companion() const
    {
        return Character(rec().data[CHD_COMPANION]);
    } /* players */

    /* place */
    int x() const
    {
        return rec().x;
    }
    int y() const
    {
        return rec().y;
    }
    int pos() const
    {
        return rec().x + rec().y * MAPX;
    } /* CHPOSM */

    /* pronouns */
    const char *he_she() const
    {
        return is_female() ? "she" : "he";
    }
    const char *he_she_capital() const
    {
        return is_female() ? "She" : "He";
    }
    const char *his_her() const
    {
        return is_female() ? "her" : "his";
    }
    const char *him_her() const
    {
        return is_female() ? "her" : "him";
    }

    constexpr bool operator==(const Character &o) const
    {
        return id_ == o.id_;
    }

  private:
    CharId id_;
};

class Item {
  public:
    constexpr Item() = default;
    constexpr explicit Item(ItemId id) : id_(id)
    {}
    constexpr explicit Item(int in) : id_(in)
    {}

    constexpr ItemId id() const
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
        return world.items[id_.value];
    }
    struct item *operator->() const
    {
        return &world.items[id_.value];
    }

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
    } /* IS_SANEUSEDITEM */

    bool has(unsigned long long flag) const
    {
        return (rec().flags & flag) != 0;
    }
    int driver() const
    {
        return rec().driver;
    }
    unsigned int data(int slot) const
    {
        return rec().data[slot];
    } /* itemdrivers.h IDD_ names */
    void set_data(int slot, unsigned int v) const
    {
        rec().data[slot] = v;
    }
    Character carried() const
    {
        return Character((int)rec().carried);
    }

    constexpr bool operator==(const Item &o) const
    {
        return id_ == o.id_;
    }

  private:
    ItemId id_;
};

#endif
