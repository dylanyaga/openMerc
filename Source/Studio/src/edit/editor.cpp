#include "edit/editor.h"

#include <algorithm>
#include <cstdlib>
#include "world/chunk_writer.h"

namespace {
int index_of(int x, int y)
{
    return x + y * MAP_SIZE;
}
} // namespace

void Editor::mark(int index)
{
    const int c = (index % MAP_SIZE) / CHUNK + (index / MAP_SIZE) / CHUNK * CHUNKS;

    if (!dirty_chunk[(size_t)c]) {
        dirty_chunk[(size_t)c] = true;
        dirty_count++;
    }
    changed.push_back(index);
}

void Editor::change(int x, int y, Tile t)
{
    const int i = index_of(x, y);
    Tile &now = map.tiles[(size_t)i];

    if (now.sprite == t.sprite && now.fsprite == t.fsprite && now.zone == t.zone && now.flags == t.flags) {
        return;
    }
    current.push_back({i, now, t});
    now = t;
    mark(i);
}

void Editor::paint_tile(int x, int y)
{
    if (!MapData::inside(x, y)) {
        return;
    }
    Tile t = map.at(x, y);

    switch (brush.layer) {
    case Layer::Flags:
        if (brush.flag_on) {
            t.flags |= 1u << brush.flag_bit;
        } else {
            t.flags &= ~(1u << brush.flag_bit);
        }
        break;
    case Layer::Floor:
        t.sprite = (uint16_t)brush.sprite;
        break;
    case Layer::Object:
        t.fsprite = (uint16_t)brush.sprite;
        break;
    case Layer::Zone:
        t.zone = (uint16_t)brush.zone;
        break;
    }
    change(x, y, t);
}

void Editor::apply_brush(int x, int y)
{
    const int n = std::clamp(brush.size, 1, 9);

    for (int dy = -(n - 1) / 2; dy <= n / 2; dy++) {
        for (int dx = -(n - 1) / 2; dx <= n / 2; dx++) {
            paint_tile(x + dx, y + dy);
        }
    }
}

void Editor::commit()
{
    if (!current.empty()) {
        undo_stack.push_back(std::move(current));
        redo_stack.clear();
    }
    current.clear();
}

void Editor::begin_stroke()
{
    in_stroke = true;
    last_x = last_y = -1;
    current.clear();
}

void Editor::stroke_to(int x, int y)
{
    if (!in_stroke || !MapData::inside(x, y)) {
        return;
    }
    if (last_x < 0) {
        apply_brush(x, y);
    } else {
        /* every tile on the way from the last one, so a fast drag leaves no gaps */
        const int steps = std::max(std::abs(x - last_x), std::abs(y - last_y));

        for (int s = 1; s <= steps; s++) {
            apply_brush(last_x + (x - last_x) * s / steps, last_y + (y - last_y) * s / steps);
        }
    }
    last_x = x;
    last_y = y;
}

void Editor::end_stroke()
{
    if (in_stroke) {
        commit();
    }
    in_stroke = false;
}

void Editor::paint_rect(int x0, int y0, int x1, int y1)
{
    current.clear();
    for (int y = std::max(std::min(y0, y1), 0); y <= std::min(std::max(y0, y1), MAP_SIZE - 1); y++) {
        for (int x = std::max(std::min(x0, x1), 0); x <= std::min(std::max(x0, x1), MAP_SIZE - 1); x++) {
            paint_tile(x, y);
        }
    }
    commit();
}

bool Editor::fill(int x, int y, std::string &err)
{
    if (!MapData::inside(x, y)) {
        return true;
    }
    auto key = [&](const Tile &t) -> uint32_t {
        switch (brush.layer) {
        case Layer::Flags:
            return t.flags >> brush.flag_bit & 1;
        case Layer::Floor:
            return t.sprite;
        case Layer::Object:
            return t.fsprite;
        case Layer::Zone:
            return t.zone;
        }
        return 0;
    };
    const uint32_t wanted = key(map.at(x, y));
    std::vector<int> region, todo = {index_of(x, y)};
    std::vector<bool> seen((size_t)MAP_SIZE * MAP_SIZE, false);

    seen[(size_t)todo[0]] = true;
    while (!todo.empty()) {
        const int i = todo.back();
        const int tx = i % MAP_SIZE, ty = i / MAP_SIZE;

        todo.pop_back();
        region.push_back(i);
        if ((int)region.size() > FILL_LIMIT) {
            err = "the region is larger than " + std::to_string(FILL_LIMIT) + " tiles: nothing was changed";
            return false;
        }
        const int next[4][2] = {{tx - 1, ty}, {tx + 1, ty}, {tx, ty - 1}, {tx, ty + 1}};

        for (const auto &n : next) {
            if (MapData::inside(n[0], n[1]) && !seen[(size_t)index_of(n[0], n[1])] &&
                key(map.at(n[0], n[1])) == wanted) {
                seen[(size_t)index_of(n[0], n[1])] = true;
                todo.push_back(index_of(n[0], n[1]));
            }
        }
    }
    current.clear();
    for (int i : region) {
        paint_tile(i % MAP_SIZE, i / MAP_SIZE);
    }
    commit();
    return true;
}

void Editor::pick(int x, int y)
{
    if (!MapData::inside(x, y)) {
        return;
    }
    const Tile &t = map.at(x, y);

    switch (brush.layer) {
    case Layer::Flags:
        break; /* a flag is chosen by name */
    case Layer::Floor:
        brush.sprite = t.sprite;
        break;
    case Layer::Object:
        brush.sprite = t.fsprite;
        break;
    case Layer::Zone:
        brush.zone = t.zone;
        break;
    }
}

void Editor::set_back(const std::vector<TileChange> &step, bool to_after)
{
    for (size_t i = step.size(); i-- > 0;) {
        map.tiles[(size_t)step[i].index] = to_after ? step[i].after : step[i].before;
    }
    for (const TileChange &c : step) {
        mark(c.index);
    }
}

bool Editor::undo()
{
    if (undo_stack.empty()) {
        return false;
    }
    std::vector<TileChange> step = std::move(undo_stack.back());

    undo_stack.pop_back();
    set_back(step, false);
    redo_stack.push_back(std::move(step));
    return true;
}

bool Editor::redo()
{
    if (redo_stack.empty()) {
        return false;
    }
    std::vector<TileChange> step = std::move(redo_stack.back());

    redo_stack.pop_back();
    /* to_after in forward order: later changes of a tile win */
    for (const TileChange &c : step) {
        map.tiles[(size_t)c.index] = c.after;
        mark(c.index);
    }
    undo_stack.push_back(std::move(step));
    return true;
}

bool Editor::save(const std::string &dir, std::string &err, int &written)
{
    written = 0;
    for (int c = 0; c < CHUNKS * CHUNKS; c++) {
        if (!dirty_chunk[(size_t)c]) {
            continue;
        }
        if (!save_chunk(map, dir, c % CHUNKS, c / CHUNKS, err)) {
            return false;
        }
        dirty_chunk[(size_t)c] = false;
        dirty_count--;
        written++;
    }
    return true;
}

void Editor::reset()
{
    std::fill(dirty_chunk.begin(), dirty_chunk.end(), false);
    dirty_count = 0;
    undo_stack.clear();
    redo_stack.clear();
    current.clear();
    changed.clear();
    in_stroke = false;
}

std::vector<int> Editor::take_changed()
{
    std::vector<int> out;

    out.swap(changed);
    return out;
}
