/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* Every change of the content goes through here: it is kept as part of an undo step, and marks what a save has to write.
   Nothing else writes to the map. A step is begun, changed into, and committed; or rolled back when it turns out that it
   cannot be finished. No window needed. */
#ifndef STUDIO_HISTORY_H
#define STUDIO_HISTORY_H

#include <map>
#include <set>
#include <string>
#include <vector>
#include "world/map_data.h"

/* one record of the content before and after */
template <class Rec> struct Change {
    int index; /* into the MapData's list, which only grows */
    Rec before, after;
};

/* a list that is small enough to be kept whole */
template <class List> struct WholeChange {
    bool made = false;
    List before, after;
};

/* one undo step */
struct Step {
    std::vector<Change<Tile>> tiles;
    std::vector<Change<PlacedItem>> items;
    std::vector<Change<Npc>> npcs;
    std::vector<Change<ItemTemplate>> templates;
    WholeChange<std::vector<Area>> areas;
    WholeChange<Recipes> recipes;
    WholeChange<std::map<int, Zone>> zones;
    WholeChange<std::map<int, Quest>> quests;
    WholeChange<Knowledge> knowledge;

    bool empty() const
    {
        return tiles.empty() && items.empty() && npcs.empty() && templates.empty() && !areas.made && !recipes.made &&
               !zones.made && !quests.made && !knowledge.made;
    }
};

class History {
  public:
    static constexpr int CHUNKS = MAP_SIZE / CHUNK;

    explicit History(MapData &m);

    /* ---- a step ---- */
    /* the changes that follow are one undo step, until commit(). A step that is still open (a brush stroke, when a key is
       pressed with the mouse button held) is committed first: each is a step of its own, in the order they were made.
       Returns the step's number. */
    int begin();
    /* the step can be undone from now on; one without changes leaves nothing */
    void commit();
    /* takes back what the open step changed, as if it had never begun */
    void roll_back();
    /* whether this step is still open */
    bool making(int step) const
    {
        return open && step == serial;
    }

    /* ---- the changes, inside a step ---- */
    /* false when the tile is like that already */
    bool change_tile(int x, int y, const Tile &t);
    void change_item(int index, const PlacedItem &after);
    void change_npc(int index, const Npc &after);
    void change_template(int index, const ItemTemplate &after);
    /* a new record, whose number is set; its index. Undone, a deleted placeholder is left there. */
    int add_item(const PlacedItem &it);
    int add_npc(const Npc &n);
    int add_template(const ItemTemplate &t);
    void set_areas(std::vector<Area> after);
    void set_recipes(const Recipes &after);
    void set_zones(std::map<int, Zone> after);
    void set_quests(std::map<int, Quest> after);
    void set_knowledge(Knowledge after);

    bool undo();
    bool redo();
    bool can_undo() const
    {
        return !undo_stack.empty();
    }
    bool can_redo() const
    {
        return !redo_stack.empty();
    }

    /* ---- what is not saved ---- */
    bool dirty() const;
    bool areas_changed() const
    {
        return unsaved.areas;
    }
    bool recipes_changed() const;
    bool zones_changed() const
    {
        return map.zones != zones_saved;
    }
    bool quests_changed() const
    {
        return map.quests != quests_saved;
    }
    bool knowledge_changed() const
    {
        return !(map.knowledge == knowledge_saved);
    }
    int dirty_chunks() const;
    int dirty_item_files() const
    {
        return (int)unsaved.items.size();
    }
    int dirty_npc_files() const
    {
        return (int)unsaved.npcs.size();
    }
    int dirty_template_files() const
    {
        return (int)unsaved.templates.size();
    }
    /* the files a save would write, in words ("map/03-04.toml", "item 12: Fire in Bowl", "recipes", "zone 1"...) */
    std::vector<std::string> unsaved_files() const;
    /* writes every changed file, the sprites by name; when that fails nothing is changed on disk and everything stays
       unsaved */
    bool save(const std::string &dir, const SpriteIds &ids, std::string &err, int &written);
    /* the quests and knowledge files the last save left out, and why: the server would refuse them (they stay unsaved);
       "" = none */
    const std::string &held_back() const
    {
        return held;
    }

    /* forgets the steps and what is unsaved (the map was loaded anew) */
    void reset();
    /* the tiles changed since the last call (for the overview picture) */
    std::vector<int> take_changed();

  private:
    /* what a save has to write; recipes, zones, quests and knowledge are compared with what the files hold */
    struct Unsaved {
        std::vector<bool> chunks = std::vector<bool>((size_t)CHUNKS * CHUNKS);
        std::set<int> items, npcs, templates;
        bool areas = false;
    };

    MapData &map;
    Step current;
    bool open = false;
    int serial = 0;
    std::vector<Step> undo_stack, redo_stack;
    Unsaved unsaved, unsaved_before; /* ... and when the open step was begun */
    Recipes recipes_saved;
    std::map<int, Zone> zones_saved;
    std::map<int, Quest> quests_saved;
    Knowledge knowledge_saved;
    std::string held;
    std::vector<int> changed;

    /* puts the step's states into the map: the ones after it, or (from the last to the first) the ones before it */
    void apply(const Step &step, bool after);
    /* one state into the map, without a step */
    void set(int index, const Tile &state);
    void set(int index, const PlacedItem &state);
    void set(int index, const Npc &state);
    void set(int index, const ItemTemplate &state);
};

#endif
