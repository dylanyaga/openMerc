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
#include <string>
#include <set>
#include <vector>
#include "world/map_data.h"

enum class Tool {
    Select, /* only looks */
    Pencil, /* paints a square under the cursor, dragging paints a line */
    Rect,   /* paints a dragged rectangle */
    Fill,   /* paints the connected tiles that hold what the clicked one holds */
    Pick,   /* takes the clicked tile's value into the brush */
    Item    /* selects, moves and places the placed items */
};

enum class Layer {
    Flags,
    Floor,
    Object,
    Zone
};

struct Brush {
    Tool tool = Tool::Select;
    Layer layer = Layer::Flags;
    int size = 1;        /* the pencil's square side, 1..9 */
    int flag_bit = 0;    /* the flag painted */
    bool flag_on = true; /* set the bit (false: clear it) */
    int sprite = 0;      /* the value for Floor and Object (0 on Object removes it) */
    int zone = 0;
};

struct TileChange {
    int index;
    Tile before, after;
};

struct ItemChange {
    int index; /* into MapData::items, which only grows */
    PlacedItem before, after;
};

/* one undo step: tile changes or item changes */
struct Step {
    std::vector<TileChange> tiles;
    std::vector<ItemChange> items;
    bool empty() const
    {
        return tiles.empty() && items.empty();
    }
};

constexpr int MAX_ITEM_NUMBER = 96 * 1024 - 1; /* the server's MAXITEM - 1 */

class Editor {
  public:
    explicit Editor(MapData &m) : map(m), dirty_chunk(CHUNKS * CHUNKS, false)
    {}
    static constexpr int CHUNKS = MAP_SIZE / CHUNK;
    static constexpr int FILL_LIMIT = 250000; /* a fill of more tiles is refused */

    Brush brush;

    /* a pencil stroke: begin, stroke_to for every tile the cursor reaches, end (one undo step) */
    void begin_stroke();
    void stroke_to(int x, int y);
    void end_stroke();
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
    /* the item's fields replaced by `fields` (from the form); the tile must be free when it moves */
    bool replace_item(int index, const TomlTable &fields, std::string &err);
    /* whether an item (index, or -1 for a new one) may stand on tile (x, y) */
    bool can_place(int index, int x, int y, std::string &err) const
    {
        return place_ok(index, x, y, err);
    }
    int dirty_item_files() const
    {
        return (int)dirty_items.size();
    }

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
        return dirty_count > 0 || !dirty_items.empty();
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
    std::vector<bool> dirty_chunk;
    int dirty_count = 0;
    std::vector<Step> undo_stack, redo_stack;
    Step current; /* the step being made */
    std::set<int> dirty_items;
    std::vector<int> changed;
    bool in_stroke = false;
    int last_x = -1, last_y = -1;

    void change(int x, int y, Tile t);
    void apply_brush(int x, int y); /* the square around (x, y) */
    void paint_tile(int x, int y);  /* one tile */
    void commit();
    void mark(int index);
    void set_item(int index, const PlacedItem &state); /* no history */
    bool place_ok(int index, int x, int y, std::string &err) const;
    void change_item(int index, PlacedItem after);
};

#endif
