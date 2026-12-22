/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Editing the map: brushes, undo and redo, and saving the changed chunks. No window needed. */
#ifndef STUDIO_EDITOR_H
#define STUDIO_EDITOR_H

#include <cstdint>
#include <functional>
#include <string>
#include <random>
#include <map>
#include <set>
#include <vector>
#include "world/item_family.h"
#include "world/map_data.h"
#include "world/shrines.h"

enum class Tool {
    Select, /* selects a tile, an item or an NPC; items and NPCs can be dragged */
    Pencil, /* paints a square under the cursor, dragging paints a line */
    Rect,   /* paints a dragged rectangle */
    Fill,   /* paints the connected tiles that hold what the clicked one holds */
    Pick,   /* takes the clicked tile's value into the brush */
    Item,   /* places the placed items from the templates */
    Region, /* selects a rectangle: cut, copy, paste, move */
    Wand,   /* selects the connected tiles that hold what the clicked one holds */
    Area    /* drags out a new named area */
};

enum class Layer {
    Flags,
    Floor,
    Fsprite,
    Zone
};

struct Brush {
    Tool tool = Tool::Select;
    Layer layer = Layer::Flags;
    int size = 1;        /* the pencil's square side, 1..5 */
    int flag_bit = 0;    /* the flag painted */
    bool flag_on = true; /* set the bit (false: clear it) */
    int sprite = 0;      /* the value for Floor and Fsprite (0 on Fsprite removes it) */
    int zone = 0;
    bool variants =
            true; /* a ground sprite that has variants (grass, street...) puts down one of them, as build mode does */

    /* the floor and the fsprite layer each remember their own sprite choice, so changing the layer never paints the
       other layer's sprite number */
    struct Memory {
        int sprite = 0;
    };
    Memory floor_memory, fsprite_memory;
    Layer remembered = Layer::Floor; /* which of the two `sprite` belongs to now */
    static constexpr int MAX_SIZE = 5;
    void use_layer(Layer to);
};

struct TileChange {
    int index;
    Tile before, after;
};

struct ItemChange {
    int index; /* into MapData::items, which only grows */
    PlacedItem before, after;
};

struct NpcChange {
    int index; /* into MapData::npcs */
    Npc before, after;
};

struct TemplateChange {
    int index; /* into MapData::item_templates, which only grows */
    ItemTemplate before, after;
};

/* one undo step: tile, item and NPC changes */
struct Step {
    std::vector<TileChange> tiles;
    std::vector<ItemChange> items;
    std::vector<NpcChange> npcs;
    std::vector<TemplateChange> templates;
    bool areas_touched = false; /* the list of areas changed: it is kept whole, there are only a hundred */
    std::vector<Area> areas_before, areas_after;
    bool recipes_touched = false; /* the books and the soulstone's equipment, kept whole too */
    Recipes recipes_before, recipes_after;
    bool zones_touched = false; /* the zones, kept whole (there are a handful) */
    std::map<int, Zone> zones_before, zones_after;
    bool empty() const
    {
        return tiles.empty() && items.empty() && npcs.empty() && templates.empty() && !areas_touched &&
               !recipes_touched && !zones_touched;
    }
};

/* Which layers a selection takes: the tiles, the placed items, the NPCs; with `flags` set, only the tiles that carry one of
   those map flags (and what stands on them). */
/* the parts of a tile a copy, cut, paste or move takes: the floor, the wall or object (its sprite and the flags that
   make it block the way and the sight) and the rest (the other flags and the zone) */
enum TilePart : unsigned {
    PART_FLOOR = 1,
    PART_FSPRITE = 2,
    PART_REST = 4,
    PART_ALL = 7
};
/* the flags a wall or object carries with it */
constexpr uint32_t FSPRITE_FLAGS = 3; /* MOVEBLOCK | SIGHTBLOCK */

struct SelectMask {
    bool tiles = true, items = true, npcs = true;
    uint32_t flags = 0;
    unsigned parts = PART_ALL; /* which parts of the selected tiles move with them */
    int item_family = -1;      /* only the placed items of this ItemFamily (-1: all of them) */
    bool takes_item(const TomlTable &item) const
    {
        return items && (item_family < 0 || (int)family_of(item) == item_family);
    }
};

/* the tiles (index y * MAP_SIZE + x), placed items (index into MapData::items) and NPCs (into MapData::npcs) selected */
struct Selection {
    std::set<int> tiles, items, npcs;
    bool empty() const
    {
        return tiles.empty() && items.empty() && npcs.empty();
    }
    void clear()
    {
        tiles.clear();
        items.clear();
        npcs.clear();
    }
};

enum class SelectMode {
    Replace,
    Add,
    Remove /* what is in both leaves; nothing ever joins */
};
enum class FlagAction {
    Set,
    Clear,
    Toggle
};

/* a copied rectangle of the map: its tiles, the placed items and the NPCs in it, relative to its top-left tile */
struct Clip {
    struct ClipItem {
        int dx, dy;
        TomlTable table;
    };
    struct ClipNpc {
        int dx, dy;
        int index; /* into MapData::npcs */
        TomlTable table;
        bool cut; /* taken off the map: pasting puts the same NPC back; a copy is pasted as a new NPC */
    };
    int w = 0, h = 0;
    std::vector<Tile> tiles;   /* w * h, row by row; only meant when tiles_layer */
    std::vector<char> in;      /* w * h: the tile is part of the selection (empty: all of them) */
    unsigned parts = PART_ALL; /* the parts of each tile that are cut and pasted (the others stay where they are) */
    bool tiles_layer = true;   /* the tiles are copied, cut and pasted (else only the items and NPCs on them) */
    bool items_layer = true;   /* the items on the tiles replace those at the destination */
    std::vector<ClipItem> items;
    std::vector<ClipNpc> npcs;
    bool empty() const
    {
        return w == 0 || h == 0;
    }
};

constexpr int MAX_ITEM_NUMBER = 96 * 1024 - 1; /* the server's MAXITEM - 1 */
constexpr int MAX_TCHAR_NUMBER = 4547;         /* the server's MAXTCHARS - 1 */

class Editor {
  public:
    explicit Editor(MapData &m)
        : map(m), dirty_chunk(CHUNKS * CHUNKS, false), recipes_saved(m.recipes), zones_saved(m.zones)
    {}
    static constexpr int CHUNKS = MAP_SIZE / CHUNK;
    static constexpr int FILL_LIMIT = 250000; /* a fill of more tiles is refused */

    Brush brush;

    /* a pencil stroke: begin, stroke_to for every tile the cursor reaches, end (one undo step) */
    void begin_stroke();
    void stroke_to(int x, int y);
    void end_stroke();
    /* ends the stroke and takes back what it painted (nothing is left on the undo or redo stack) */
    void cancel_stroke();
    bool stroking() const
    {
        return in_stroke;
    }
    /* one undo step each */
    void paint_rect(int x0, int y0, int x1, int y1);
    bool fill(int x, int y, std::string &err);
    /* the brush takes what tile (x, y) holds for the current layer */
    void pick(int x, int y);

    /* placed items (one undo step each); index = into map.items */
    bool move_item(int index, int x, int y, std::string &err);
    bool delete_item(int index);
    /* a copy on a free tile near the original; its index, or -1 with the reason */
    int duplicate_item(int index, std::string &err);
    /* a new item made from item template number tmpl (an index into map.item_templates) on tile (x, y) */
    int add_item(int tmpl, int x, int y, std::string &err);
    /* a portal from item template `ta` on (ax, ay), leading to (bx, by); with tb >= 0 also a portal from template tb
       on (bx, by), the two leading to a free tile next to each other. One undo step. Returns the first one's index, or
       -1 with the reason in err (nothing is changed then). */
    int add_portal(int ta, int ax, int ay, int tb, int bx, int by, std::string &err);
    /* A template is a fixture (a wall, a tree, a table) when nobody can take, look at or use it: build mode makes it the
       tile's fsprite and blocking flags and no item. */
    static bool is_fixture(const ItemTemplate &t);
    /* Places template tmpl on tile (x, y) as build mode does: a fixture becomes the tile's object (with the template's
       blocking flags), anything else a placed item. `item` gets the new item's index, or -1 for a fixture. */
    bool place_template(int tmpl, int x, int y, int &item, std::string &err);
    /* the difficulty level new pentagrams get (build mode's level) */
    int pentagram_level = 21;
    /* the generator for ground variants (a test sets the seed) */
    void seed(unsigned s)
    {
        rng.seed(s);
    }
    /* the item's fields replaced by `fields` (from the form); the tile must be free when it moves */
    bool replace_item(int index, const TomlTable &fields, std::string &err);
    /* the part of add_item that makes the item: no undo step is begun or committed. `adjust` changes the fields first. */
    int add_item_in_step(int tmpl, int x, int y, std::string &err, const std::function<void(TomlTable &)> &adjust);
    /* data[slot] = value on every item of `items` that does not have it yet, as one undo step; returns how many changed */
    int set_item_slots(const std::set<int> &items, size_t slot, int64_t value);
    /* whether an item (index, or -1 for a new one) may stand on tile (x, y) */
    bool can_place(int index, int x, int y, std::string &err) const
    {
        return place_ok(index, x, y, err);
    }
    int dirty_item_files() const
    {
        return (int)dirty_items.size();
    }

    /* NPCs (character templates with a place); one undo step each */
    bool move_npc(int index, int x, int y, std::string &err); /* x = y = 0 takes it off the map */
    bool replace_npc(int index, const TomlTable &fields, std::string &err);
    /* sets the fields `set` (key, value) on every listed NPC in one undo step; the NPCs' other fields stay as they
       are. Nothing changes if any of them could not take it. */
    bool set_npc_fields(const std::vector<int> &npcs, const TomlTable &set, std::string &err);
    bool can_place_npc(int index, int x, int y, std::string &err) const;
    /* a new NPC: a copy of template (or NPC) `source` with the next free template number, respawning on tile (x, y) */
    int add_npc(int source, int x, int y, std::string &err);
    /* a new character template off the map (no respawn, no place) with the fields given and the next free number; one
       undo step. Its index into map.npcs, or -1. */
    int add_char_template(const TomlTable &fields, std::string &err);
    /* a copy of an NPC on a free tile near it */
    int duplicate_npc(int index, std::string &err);
    /* item templates (item_templates/NNNN-slug.toml); one undo step each. A new template is a copy of the fields given
       (a placed item's, or another template's) with the next free template number; placed items keep their own copy
       of the fields, so changing a template changes nothing already on the map. Returns the index into
       map.item_templates, or -1. */
    int add_item_template(const TomlTable &fields, std::string &err);
    /* the part of add_item_template that makes the template: no undo step is begun or committed */
    int add_item_template_in_step(const TomlTable &fields, std::string &err);
    /* a new experience pole on tile (x, y): a template of its own (the next free bit, the legacy name, `exp` as
       the average experience) and the pole made from it, one undo step. Its index, or -1 with the reason. */
    int add_pole(int x, int y, int64_t exp, std::string &err);
    /* a new shrine of Kwai with its room: the room's tiles (background, foreground, flags) on the ground round (x, y),
       a template of its own with the next free bit and `name`, the shrine standing on (x, y), the door and the two
       candles; one undo step. Refused, nothing changed, when an item or a character stands in the room or it leaves the
       map. The shrine's index, or -1 with the reason. */
    int add_shrine(Facing facing, int x, int y, const std::string &name, std::string &err);
    /* builds the standard room (see add_shrine) round the shrine `item`, which stays where it is with its bit: the room's
       tiles are written, the Seyan'Du doors and black candles standing in the room's footprint are replaced by the
       standard door and two candles. Refused, nothing changed, when anything else (an item, a character) stands in the
       footprint or it leaves the map. One undo step. */
    bool rebuild_shrine_room(int item, Facing facing, std::string &err);
    /* gives the pole or shrine `item` the next free bit through a template of its own (one undo step), for a bit
       another one shares */
    bool give_free_bit(int item, std::string &err);
    bool replace_item_template(int index, const TomlTable &fields, std::string &err);
    int dirty_template_files() const
    {
        return (int)dirty_templates.size();
    }
    /* the files a save would write, in words ("map/03-04.toml", "item 12: Fire in Bowl", "recipes", "zone 1"...) */
    std::vector<std::string> unsaved_files() const;
    int dirty_npc_files() const
    {
        return (int)dirty_npcs.size();
    }

    /* ---- the named areas (one undo step each; areas.toml is written by save) ---- */
    /* whether an area is acceptable: corners ordered and on the map, a name, a known "how" */
    static bool area_ok(const Area &a, std::string &err);
    bool edit_area(int index, const Area &a, std::string &err);
    int add_area(const Area &a, std::string &err); /* its index, or -1 */
    bool delete_area(int index);

    /* the rectangle x0,y0 - x1,y1 (any corner order), clamped to the map */
    Clip copy(int x0, int y0, int x1, int y1, const SelectMask &mask = SelectMask()) const;
    /* copy, then empty the rectangle: tiles zeroed, items deleted, NPCs taken off the map (one undo step) */
    Clip cut(int x0, int y0, int x1, int y1, const SelectMask &mask = SelectMask());
    /* put a clip with its top-left tile on (x, y): its tiles replace the ones there, items already there are deleted,
       copies of the clip's items are added, NPCs of a cut clip are moved back (one undo step) */
    bool paste(const Clip &clip, int x, int y, std::string &err);
    /* cut and paste the rectangle so its top-left tile lands on (x, y), as one undo step */
    bool move_region(int x0, int y0, int x1, int y1, int x, int y, std::string &err,
                     const SelectMask &mask = SelectMask());
    /* move every selected tile (with what the mask takes of it) by (dx, dy) as one undo step; refused, nothing changed,
       when a tile would leave the map */
    bool move_selection(const Selection &sel, int dx, int dy, std::string &err, const SelectMask &mask = SelectMask());

    /* ---- selections: what the layer mask lets through ---- */
    /* the rectangle's tiles, and the items and NPCs on them */
    Selection select_rect(int x0, int y0, int x1, int y1, const SelectMask &mask) const;
    /* the one tile, its first item and its NPC */
    Selection select_at(int x, int y, const SelectMask &mask) const;
    /* every tile whose floor (Layer::Floor) or object (Layer::Fsprite) is sprite `nr` */
    Selection select_sprite(int nr, Layer layer, const SelectMask &mask) const;
    /* changes every floor or object `from` to `to`, as one undo step; the number of tiles changed */
    int replace_sprite(Layer layer, int from, int to);
    /* the connected tiles that hold what tile (x, y) holds: the same of the filter's flags, else the same floor and object */
    Selection select_connected(int x, int y, const SelectMask &mask) const;
    static void combine(Selection &into, const Selection &other, SelectMode mode);
    /* changes to everything selected, each one undo step; the number of tiles, items or NPCs changed */
    int edit_flags(const Selection &sel, uint32_t bits, FlagAction action);
    int set_layer(const Selection &sel, Layer layer, int value); /* Floor, Fsprite or Zone */
    /* whether a sprite may go on the layer: one the map only ever uses as a floor is no fsprite and the other way round
       (0 and sprites nothing uses yet, such as new imports, fit both); painting and filling refuse what does not fit */
    bool sprite_fits(Layer layer, int sprite) const;
    int delete_selected_items(const Selection &sel);
    int take_off_selected_npcs(const Selection &sel);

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

    bool dirty() const
    {
        return dirty_count > 0 || !dirty_items.empty() || !dirty_npcs.empty() || !dirty_templates.empty() ||
               areas_dirty || recipes_changed() || zones_changed();
    }
    /* ---- the crafting recipes (one undo step each; the changed books are written by save) ---- */
    /* replaces the books and the soulstone's equipment; every row must pass the rules the server reads them with */
    bool edit_recipes(const Recipes &after, std::string &err);
    /* whether the recipes differ from what was loaded or last saved */
    bool recipes_changed() const;
    /* ---- the weather zones (one undo step each; save writes the files of zones that changed, renamed or went) ---- */
    /* the zone `id` becomes `after` (a new one when there is none): it must pass what the server reads zone files with */
    bool edit_zone(int id, const Zone &after, std::string &err);
    /* removes a zone nothing on the map uses */
    bool delete_zone(int id, std::string &err);
    /* the smallest unused zone number */
    int next_zone() const;
    bool zones_changed() const
    {
        return map.zones != zones_saved;
    }
    bool areas_changed() const
    {
        return areas_dirty;
    }
    int dirty_chunks() const
    {
        return dirty_count;
    }
    /* writes every changed chunk; on a failure the chunks not yet written stay changed */
    bool save(const std::string &dir, std::string &err, int &written);
    /* forgets the history and the changes (the map was loaded anew) */
    void reset();

    /* the tiles changed since the last call (for the overview picture) */
    std::vector<int> take_changed();

  private:
    MapData &map;
    std::vector<bool> dirty_chunk, chunks_before_stroke;
    int dirty_count = 0;
    std::vector<Step> undo_stack, redo_stack;
    Step current; /* the step being made */
    std::set<int> dirty_items, dirty_npcs, dirty_templates;
    bool areas_dirty = false;
    Recipes recipes_saved;                   /* the recipes as the files hold them */
    std::map<int, Zone> zones_saved;         /* the zones as the files hold them */
    void set_areas(std::vector<Area> after); /* one step */
    std::vector<int> changed;
    bool in_stroke = false;
    int last_x = -1, last_y = -1;
    std::mt19937 rng{1};
    mutable std::vector<unsigned char>
            usage; /* by sprite: bit 1 used as a floor, bit 2 as an fsprite; empty = not built */

    void change(int x, int y, Tile t);
    void apply_brush(int x, int y); /* the square around (x, y) */
    void paint_tile(int x, int y);  /* one tile */
    void begin_step();              /* `current` is empty: the changes that follow are one undo step, until commit() */
    void commit();
    void mark(int index);
    void set_item(int index, const PlacedItem &state); /* no history */
    bool place_ok(int index, int x, int y, std::string &err) const;
    void change_item(int index, PlacedItem after);
    void set_npc(int index, const Npc &state); /* no history */
    void change_npc(int index, Npc after);
    void set_template(int index, const ItemTemplate &state); /* no history */
    void change_template(int index, ItemTemplate after);
    void build_room_in_step(const ShrineStamp &stamp, int x, int y);          /* the stamp's tiles, no commit */
    Clip cut_in_step(int x0, int y0, int x1, int y1, const SelectMask &mask); /* cut into `current`, no commit */
    bool paste_in_step(const Clip &clip, int x, int y, std::string &err);
    int next_item_number() const;
    void number_pentagram(TomlTable &fields) const;
    /* what a new mine skull or crystal must not take over from its template: the mine walls, the group */
    void fresh_spawner(TomlTable &fields) const;
    int new_npc(Npc n, int x, int y, std::string &err); /* in `current`; the index, or -1 */
    void place_npc(Npc &n, int x, int y) const;         /* its place, and whether it respawns there */
    int new_item(PlacedItem it);                        /* a placeholder, then the item in `current`; its index */
};

#endif
