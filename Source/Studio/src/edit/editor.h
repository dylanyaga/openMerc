/* Editing the map: brushes, undo and redo, and saving the changed chunks. No window needed. */
#ifndef STUDIO_EDITOR_H
#define STUDIO_EDITOR_H

#include <cstdint>
#include <string>
#include <vector>
#include "world/map_data.h"

enum class Tool {
    Select, /* only looks */
    Pencil, /* paints a square under the cursor, dragging paints a line */
    Rect,   /* paints a dragged rectangle */
    Fill,   /* paints the connected tiles that hold what the clicked one holds */
    Pick    /* takes the clicked tile's value into the brush */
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
        return dirty_count > 0;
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
    std::vector<std::vector<TileChange>> undo_stack, redo_stack;
    std::vector<TileChange> current; /* the step being made */
    std::vector<int> changed;
    bool in_stroke = false;
    int last_x = -1, last_y = -1;

    void change(int x, int y, Tile t);
    void apply_brush(int x, int y); /* the square around (x, y) */
    void paint_tile(int x, int y);  /* one tile */
    void commit();
    void mark(int index);
    void set_back(const std::vector<TileChange> &step, bool to_after);
};

#endif
