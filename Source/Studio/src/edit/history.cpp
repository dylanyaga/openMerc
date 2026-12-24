/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/history.h"

#include <algorithm>

namespace {

bool same_recipes(Recipes a, Recipes b)
{
    if (a.soulstone_equipment != b.soulstone_equipment) {
        return false;
    }
    const std::vector<Recipes::Named> ba = a.books(), bb = b.books();

    for (size_t i = 0; i < ba.size(); i++) {
        if (!(*ba[i].book == *bb[i].book)) {
            return false;
        }
    }
    return true;
}

} // namespace

History::History(MapData &m)
    : map(m), recipes_saved(m.recipes), zones_saved(m.zones), quests_saved(m.quests), knowledge_saved(m.knowledge)
{}

/* ---- one state into the map ---- */

void History::set(int index, const Tile &state)
{
    map.tiles[(size_t)index] = state;
    unsaved.chunks[(size_t)((index % MAP_SIZE) / CHUNK + (index / MAP_SIZE) / CHUNK * CHUNKS)] = true;
    changed.push_back(index);
}

void History::set(int index, const PlacedItem &state)
{
    PlacedItem &now = map.items[(size_t)index];
    const std::string file = now.file; /* where it is on disk now, whatever the state says */

    changed.push_back(now.x + now.y * MAP_SIZE);
    if (!now.deleted) {
        map.unlink_item(index);
    }
    now = state;
    now.file = file;
    now.next = -1;
    if (!now.deleted) {
        map.link_item(index);
    }
    changed.push_back(now.x + now.y * MAP_SIZE);
    unsaved.items.insert(index);
}

void History::set(int index, const Npc &state)
{
    Npc &now = map.npcs[(size_t)index];
    const std::string file = now.file;

    if (now.on_map()) {
        int &at = map.npc_at[(size_t)now.x + (size_t)now.y * MAP_SIZE];

        changed.push_back(now.x + now.y * MAP_SIZE);
        if (at == index) {
            at = -1;
        }
    }
    now = state;
    now.file = file;
    if (now.on_map()) {
        map.npc_at[(size_t)now.x + (size_t)now.y * MAP_SIZE] = index;
        changed.push_back(now.x + now.y * MAP_SIZE);
    }
    unsaved.npcs.insert(index);
}

void History::set(int index, const ItemTemplate &state)
{
    ItemTemplate &now = map.item_templates[(size_t)index];
    const std::string file = now.file;

    now = state;
    now.file = file;
    unsaved.templates.insert(index);
}

void History::apply(const Step &step, bool after)
{
    const auto each = [&](const auto &changes) {
        if (after) { /* later changes of the same thing win */
            for (const auto &c : changes) {
                set(c.index, c.after);
            }
        } else {
            for (size_t i = changes.size(); i-- > 0;) {
                set(changes[i].index, changes[i].before);
            }
        }
    };
    const auto whole = [&](const auto &change, auto &now) {
        if (change.made) {
            now = after ? change.after : change.before;
        }
    };

    each(step.tiles);
    each(step.items);
    each(step.npcs);
    each(step.templates);
    whole(step.areas, map.areas);
    whole(step.recipes, map.recipes);
    whole(step.zones, map.zones);
    whole(step.quests, map.quests);
    whole(step.knowledge, map.knowledge);
    unsaved.areas |= step.areas.made;
}

/* ---- a step ---- */

int History::begin()
{
    commit();
    open = true;
    unsaved_before = unsaved;
    return ++serial;
}

void History::commit()
{
    if (!current.empty()) {
        undo_stack.push_back(std::move(current));
        redo_stack.clear();
    }
    current = Step();
    open = false;
}

void History::roll_back()
{
    if (!open) {
        return;
    }
    apply(current, false);
    unsaved = unsaved_before;
    current = Step();
    open = false;
}

bool History::undo()
{
    commit();
    if (undo_stack.empty()) {
        return false;
    }
    redo_stack.push_back(std::move(undo_stack.back()));
    undo_stack.pop_back();
    apply(redo_stack.back(), false);
    return true;
}

bool History::redo()
{
    commit();
    if (redo_stack.empty()) {
        return false;
    }
    undo_stack.push_back(std::move(redo_stack.back()));
    redo_stack.pop_back();
    apply(undo_stack.back(), true);
    return true;
}

/* ---- the changes ---- */

bool History::change_tile(int x, int y, const Tile &t)
{
    const int i = x + y * MAP_SIZE;
    const Tile now = map.tiles[(size_t)i];

    if (now == t) {
        return false;
    }
    current.tiles.push_back({i, now, t});
    set(i, t);
    return true;
}

void History::change_item(int index, const PlacedItem &after)
{
    current.items.push_back({index, map.items[(size_t)index], after});
    set(index, after);
}

void History::change_npc(int index, const Npc &after)
{
    current.npcs.push_back({index, map.npcs[(size_t)index], after});
    set(index, after);
}

void History::change_template(int index, const ItemTemplate &after)
{
    current.templates.push_back({index, map.item_templates[(size_t)index], after});
    set(index, after);
}

/* appends the deleted placeholder that undo returns to; its index */
template <class Rec> static int placeholder(std::vector<Rec> &all, int number)
{
    all.emplace_back();
    all.back().deleted = true;
    all.back().number = number;
    return (int)all.size() - 1;
}

int History::add_item(const PlacedItem &it)
{
    const PlacedItem made = it; /* it may be one of the list's own */
    const int index = placeholder(map.items, made.number);

    change_item(index, made);
    return index;
}

int History::add_npc(const Npc &n)
{
    const Npc made = n;
    const int index = placeholder(map.npcs, made.number);

    change_npc(index, made);
    return index;
}

int History::add_template(const ItemTemplate &t)
{
    const ItemTemplate made = t;
    const int index = placeholder(map.item_templates, made.number);

    change_template(index, made);
    return index;
}

void History::set_areas(std::vector<Area> after)
{
    current.areas = {true, map.areas, after};
    map.areas = std::move(after);
    unsaved.areas = true;
}

void History::set_recipes(const Recipes &after)
{
    if (same_recipes(after, map.recipes)) {
        return;
    }
    current.recipes = {true, map.recipes, after};
    map.recipes = after;
}

void History::set_zones(std::map<int, Zone> after)
{
    current.zones = {true, map.zones, after};
    map.zones = std::move(after);
}

void History::set_quests(std::map<int, Quest> after)
{
    if (after == map.quests) {
        return;
    }
    current.quests = {true, map.quests, after};
    map.quests = std::move(after);
}

void History::set_knowledge(Knowledge after)
{
    if (after == map.knowledge) {
        return;
    }
    current.knowledge = {true, map.knowledge, after};
    map.knowledge = std::move(after);
}

/* ---- what is not saved: history_save.cpp writes it ---- */

bool History::recipes_changed() const
{
    return !same_recipes(map.recipes, recipes_saved);
}

int History::dirty_chunks() const
{
    return (int)std::count(unsaved.chunks.begin(), unsaved.chunks.end(), true);
}

bool History::dirty() const
{
    return dirty_chunks() > 0 || !unsaved.items.empty() || !unsaved.npcs.empty() || !unsaved.templates.empty() ||
           unsaved.areas || recipes_changed() || zones_changed() || quests_changed() || knowledge_changed();
}

void History::reset()
{
    unsaved = unsaved_before = Unsaved();
    recipes_saved = map.recipes;
    zones_saved = map.zones;
    quests_saved = map.quests;
    knowledge_saved = map.knowledge;
    held.clear();
    undo_stack.clear();
    redo_stack.clear();
    current = Step();
    open = false;
    changed.clear();
}

std::vector<int> History::take_changed()
{
    std::vector<int> out;

    out.swap(changed);
    return out;
}
