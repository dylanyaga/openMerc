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
#include "Common/sprite_numbers.h"
#include "edit/history.h"
#include "world/item_family.h"
#include "world/map_data.h"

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
    Decor, /* what hangs on or lies on the fsprite: a sprite and its shift */
    Zone
};

struct Brush {
    Tool tool = Tool::Select;
    Layer layer = Layer::Flags;
    int size = 1;            /* the pencil's square side, 1..5 */
    int flag_bit = 0;        /* the flag painted */
    bool flag_on = true;     /* set the bit (false: clear it) */
    int sprite = 0;          /* the value for Floor, Fsprite and Decor (0 on the last two removes it) */
    int right = 0, down = 0; /* Decor: how far its picture is moved from the tile's own place, in pixels */
    int zone = 0;
    bool variants = true; /* a ground sprite that has variants (grass, street...) puts down one of them */

    /* the floor, the fsprite and the decoration layer each remember their own sprite choice, so changing the layer never
       paints another layer's sprite number */
    int memory[3] = {};
    /* a ready-made object (the art library's scenery): while its picture is the brush's, its flags are painted with it */
    int object_sprite = 0; /* 0 = none */
    uint32_t object_flags = 0;
    Layer remembered = Layer::Floor; /* which of the three `sprite` belongs to now */
    static constexpr int MAX_SIZE = 5;
    void use_layer(Layer to);
    /* a sprite alone */
    void use_sprite(int nr)
    {
        sprite = nr;
        object_sprite = 0;
        object_flags = 0;
    }
    /* a ready-made object: its picture and flags */
    void use_object(int nr, uint32_t flags)
    {
        sprite = object_sprite = nr;
        object_flags = flags;
    }
    bool paints_object() const
    {
        return object_sprite && layer == Layer::Fsprite && sprite == object_sprite;
    }
};

/* Which layers a selection takes: the tiles, the placed items, the NPCs; with `flags` set, only the tiles that carry one of
   those map flags (and what stands on them). */
/* the parts of a tile a copy, cut, paste or move takes: the floor, the wall or object (its sprite, the flags that make it
   block the way and the sight or a table, and how high things lie on it), the decoration and the rest (the other flags
   and the zone) */
enum TilePart : unsigned {
    PART_FLOOR = 1,
    PART_FSPRITE = 2,
    PART_REST = 4,
    PART_DECOR = 8,
    PART_ALL = 15
};
/* the flags a wall or object carries with it */
constexpr uint32_t FSPRITE_FLAGS = MF_MOVEBLOCK | MF_SIGHTBLOCK | MF_SURFACE;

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
        uint32_t own;
    };
    struct ClipNpc {
        int dx, dy;
        int index; /* into MapData::npcs */
        TomlTable table;
        uint32_t own;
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

class Editor {
  public:
    explicit Editor(MapData &m) : history(m), map(m)
    {}
    inline static const NumberedSprites NO_SPRITES;
    static constexpr int FILL_LIMIT = 250000; /* a fill of more tiles is refused */

    /* undo, redo, saving; every change below goes through it as one step of its own */
    History history;
    Brush brush;
    /* what the sprites are: the brush asks which floors are painted with a mix of pictures. The desk's; else there are none */
    const NumberedSprites *sprites = &NO_SPRITES;

    /* the map was loaded anew */
    void reset()
    {
        history.reset();
        usage.clear();
    }
    const MapData &content() const
    {
        return map;
    }

    /* a pencil stroke: begin, stroke_to for every tile the cursor reaches, end (one undo step) */
    void begin_stroke();
    void stroke_to(int x, int y);
    void end_stroke();
    /* ends the stroke and takes back what it painted (nothing is left on the undo or redo stack) */
    void cancel_stroke();
    bool stroking() const
    {
        return history.making(stroke);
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
    /* a new item made from item template number tmpl (an index into map.item_templates) on tile (x, y); `own`: a record whose
       name, texts and slots it has of its own (empty: as its kind) */
    int add_item(int tmpl, int x, int y, std::string &err, const TomlTable &own = {});
    /* the difficulty level new pentagrams get (as many of the game have) */
    int pentagram_level = 21;
    /* the generator for ground variants (a test sets the seed) */
    void seed(unsigned s)
    {
        rng.seed(s);
    }
    /* the item's fields replaced by `fields` (from the form); the tile must be free when it moves */
    bool replace_item(int index, const TomlTable &fields, std::string &err);
    /* the part of add_item that makes the item, inside a step of the caller's. `adjust` changes the fields first. */
    int add_item_in_step(int tmpl, int x, int y, std::string &err,
                         const std::function<void(TomlTable &)> &adjust = nullptr);
    /* data[slot] = value on every item of `items` that does not have it yet, as one undo step; returns how many changed */
    int set_item_slots(const std::set<int> &items, size_t slot, int64_t value);
    /* whether an item (index, or -1 for a new one) may stand on tile (x, y) */
    bool can_place(int index, int x, int y, std::string &err) const;

    /* NPCs and character templates; one undo step each */
    /* x = y = 0 takes it off the map: a placed NPC is removed then, a template stays */
    bool move_npc(int index, int x, int y, std::string &err);
    /* The fields of a character changed to these. A template's change reaches every NPC placed of it, but for the values
       of their own. What may be a placed NPC's own becomes so; what is its kind's is refused, but when it is the only
       one placed: then kind and NPC are edited as one, and only what was its own already stays its own. */
    bool replace_npc(int index, const TomlTable &fields, std::string &err);
    /* sets the fields `set` (key, value) on every listed NPC in one undo step, as replace_npc does; their other fields
       stay as they are. Nothing changes if any of them could not take it. */
    bool set_npc_fields(const std::vector<int> &npcs, const TomlTable &set, std::string &err);
    bool can_place_npc(int index, int x, int y, std::string &err) const;
    /* a new NPC on tile (x, y) with the next free number: of the kind `source`, or of the same kind and with the same own
       values as the NPC `source`. `own`: a record whose name, belongings and so on a new one of a kind has as its own
       where they are not the kind's (empty: as the kind has them) */
    int add_npc(int source, int x, int y, std::string &err, const TomlTable &own = {});
    /* a new character template off the map (no respawn, no place) with the fields given and the next free number; one
       undo step. Its index into map.npcs, or -1. */
    int add_char_template(const TomlTable &fields, std::string &err);
    /* a kind made of a placed NPC as it is, which it follows from now on; one undo step. Its index, or -1. */
    int make_own_npc_kind(int index, std::string &err);
    /* these values (bits, Common/placed_npc.h) of a placed NPC are its kind's again; one undo step */
    bool use_npc_kinds_values(int index, uint32_t values, std::string &err);
    /* a copy of an NPC on a free tile near it */
    int duplicate_npc(int index, std::string &err);
    /* item templates (item_templates/NNNN-slug.toml); one undo step each. A new template is a copy of the fields given
       (a placed item's, or another template's) with the next free template number. Returns the index into
       map.item_templates, or -1. */
    int add_item_template(const TomlTable &fields, std::string &err);
    /* the part of add_item_template that makes the template, inside a step of the caller's */
    int add_item_template_in_step(const TomlTable &fields, std::string &err);
    /* the placed items made from it change with it, but for the values that are their own */
    bool replace_item_template(int index, const TomlTable &fields, std::string &err);
    /* the item gets a kind of its own, a new template that is what the item is now; the template's index, or -1. One undo
       step. */
    int make_own_kind(int item, std::string &err);
    /* these values (bits, Common/placed_item.h) of a placed item are its kind's again; one undo step */
    bool use_kinds_values(int item, uint32_t values, std::string &err);
    /* ---- the named areas (one undo step each) ---- */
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
    /* every tile whose floor (Layer::Floor), object (Layer::Fsprite) or decoration (Layer::Decor) is sprite `nr` */
    Selection select_sprite(int nr, Layer layer, const SelectMask &mask) const;
    /* changes every floor, object or decoration `from` to `to` (which keeps its shift), as one undo step; the number of
       tiles changed */
    int replace_sprite(Layer layer, int from, int to);
    /* the connected tiles that hold what tile (x, y) holds: the same of the filter's flags, else the same floor and object */
    Selection select_connected(int x, int y, const SelectMask &mask) const;
    static void combine(Selection &into, const Selection &other, SelectMode mode);
    /* changes to everything selected, each one undo step; the number of tiles, items or NPCs changed */
    int edit_flags(const Selection &sel, uint32_t bits, FlagAction action);
    int set_layer(const Selection &sel, Layer layer,
                  int value); /* Floor, Fsprite, Decor (at the brush's shift) or Zone */
    /* whether a sprite may go on the layer: one the map only ever uses as a floor is no fsprite and the other way round
       (0 and sprites nothing uses yet, such as new imports, fit both; anything can be a decoration); painting and filling
       refuse what does not fit */
    bool sprite_fits(Layer layer, int sprite) const;
    int delete_selected_items(const Selection &sel);
    int take_off_selected_npcs(const Selection &sel);

    /* ---- what hangs on walls and lies on tables (editor_scenery.cpp; each one undo step) ---- */
    static constexpr int MAX_SHIFT = 127; /* pixels each way */
    /* the decorations on the tiles: moved by, or put at, (right, down) pixels from their tile's own place; the number of
       them changed */
    int nudge_decor(const std::set<int> &tiles, int right, int down);
    int place_decor(const std::set<int> &tiles, int right, int down);
    /* whether things can be put on the tiles' foreground (a table) and how far whatever item is there is drawn from the
       tile's own place; the number of tiles changed */
    int set_table(const std::set<int> &tiles, bool table, int right, int down);
    /* A placed item that only decorates becomes the decoration of its tile, or of the tile (dx, dy) from there: the wall
       it seems to hang on. Its picture stays where it is; what it blocked its tile goes on blocking. The tile it now
       belongs to, or -1 with the reason. */
    int make_decor(int item, int dx, int dy, std::string &err);
    /* whether make_decor would do it: an item that can be taken, used, gives light or has a driver stays an item */
    bool can_decorate(int item, int dx, int dy, std::string &err) const;

    /* ---- the crafting recipes (one undo step each) ---- */
    /* replaces the books and the soulstone's equipment; every row must pass the rules the server reads them with */
    bool edit_recipes(const Recipes &after, std::string &err);
    /* ---- the quests (one undo step each) ---- */
    /* any state of a quest can be kept, so that it can be written bit by bit: only a save asks for a whole one */
    void put_quest(const Quest &q);
    void delete_quest(int number);
    /* what the NPCs know, as a whole (one undo step); any state can be kept, as with quests */
    void put_knowledge(const Knowledge &after);
    /* a quest item (there only for the player on the quest) that looks like and is named after this item template; its
       index, -1 with the reason */
    int make_quest_item(int like, std::string &err);
    /* ---- the weather zones (one undo step each) ---- */
    /* the zone `id` becomes `after` (a new one when there is none): it must pass what the server reads zone files with */
    bool edit_zone(int id, const Zone &after, std::string &err);
    /* removes a zone nothing on the map uses */
    bool delete_zone(int id, std::string &err);
    /* the smallest unused zone number */
    int next_zone() const;

  private:
    MapData &map;
    int stroke = -1; /* the step of the pencil's stroke */
    int last_x = -1, last_y = -1;
    std::mt19937 rng{1};
    mutable std::vector<unsigned char>
            usage; /* by sprite: bit 1 used as a floor, bit 2 as an fsprite; empty = not built */

    /* what tables of the foreground sprite about to be put down are like, so that a new one is one too */
    struct TableLook {
        bool table = false;
        int8_t right = 0, down = 0;
    } table_look;
    void learn_table(Layer layer, int sprite);
    void put_foreground(Tile &t, int sprite) const;
    static void put_decor(Tile &t, int sprite, int right, int down);

    void apply_brush(int x, int y); /* the square around (x, y) */
    void paint_tile(int x, int y);
    void set_areas(std::vector<Area> after); /* one step */
    /* `there` with these parts (PART_...) taken from the other tile; the rest of it stays */
    static Tile with_parts(Tile there, const Tile &from, unsigned parts);
    /* every item on the tile is deleted, in the step under way */
    void take_items_off(int x, int y);
    Clip cut_in_step(int x0, int y0, int x1, int y1, const SelectMask &mask);
    bool paste_in_step(const Clip &clip, int x, int y, std::string &err);
    int next_item_number() const;
    void number_pentagram(TomlTable &fields) const;
    /* what a new mine skull or crystal must not take over from its template: the mine walls, the group */
    void fresh_spawner(TomlTable &fields) const;
    bool number_npc(Npc &n, std::string &err) const;    /* the next free number, as a new one; false: none is left */
    int new_npc(Npc n, int x, int y, std::string &err); /* inside a step; the index, or -1 */
    int new_char_template(const TomlTable &fields, std::string &err); /* the same for a template */
    /* its place, and whether it respawns there; a placed NPC taken off the map (0, 0) is removed */
    void place_npc(Npc &n, int x, int y) const;
    /* what changes, by index, when this character gets these fields: itself, its kind, the others of the kind. `changed`
       has what the step changes already. */
    bool npc_changes(int index, TomlTable fields, std::map<int, Npc> &changed, std::string &err) const;
    void change_npcs(const std::map<int, Npc> &changed); /* one step */
};

#endif
