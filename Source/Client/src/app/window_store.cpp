/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include <stdio.h>
#include <string>
#include "Common/toml.h"
#include "game/layout.h"
#include "app/client_root.h"
#include "app/window_store.h"

void load_windows(void)
{
    Layout &l = client().layout;
    FILE *f = fopen("layout.toml", "rb");
    std::string text, err;
    char buf[4096];
    size_t n;
    TomlTable t;

    if (!f) {
        return;
    }
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        text.append(buf, n);
    }
    fclose(f);
    if (!toml_parse(text, t, err)) {
        return;
    }
    const TomlValue *rows = toml_find(t, "windows");
    int order[UI_WINDOWS], seen = 0;

    if (!rows) {
        return;
    }
    for (const TomlValue &row : rows->array) {
        int id = -1;

        if (row.array.size() < 9 || row.array.size() > 11 || row.array[0].type != TomlValue::Type::string) {
            continue;
        }
        for (int k = 0; k < UI_WINDOWS; k++) {
            if (row.array[0].string == ui_window_name(k)) {
                id = k;
            }
        }
        for (size_t k = 1; k < row.array.size() && id >= 0; k++) {
            if (row.array[k].type != TomlValue::Type::integer) {
                id = -1;
            }
        }
        if (id < 0) { /* a window this client does not know, or a damaged row */
            continue;
        }
        UiWindow &w = l.windows[id];
        auto num = [&](size_t k) {
            return (int)max<int64_t>(-100000, min<int64_t>(100000, row.array[k].integer));
        };

        w.moved = num(1) != 0;
        w.corner = num(2) & 3;
        w.off_x = num(3);
        w.off_y = num(4);
        w.sized = num(5) != 0;
        for (int which = 0; which < 2; which++) {
            int *unit = ui_window_unit(l, id, which);

            if (unit && num(6 + (size_t)which) > 0) { /* a missing number: the window's own beginning */
                *unit = num(6 + (size_t)which);
            }
        }
        w.locked = num(8) != 0;
        w.minimized = row.array.size() > 9 && num(9) != 0; /* an older file has no such columns: open */
        w.closed = row.array.size() > 10 && num(10) != 0 && ui_can_close(id);
        order[seen++] = id;
    }
    /* the stack: the windows the file named in its order, the rest in front of them as they were */
    int stack[UI_WINDOWS], at = 0;

    for (int k = 0; k < seen; k++) {
        bool again = false;

        for (int j = 0; j < k; j++) {
            again = again || order[j] == order[k];
        }
        if (!again) {
            stack[at++] = order[k];
        }
    }
    for (int k = 0; k < UI_WINDOWS; k++) {
        bool named = false;

        for (int j = 0; j < at; j++) {
            named = named || stack[j] == l.stack[k];
        }
        if (!named) {
            stack[at++] = l.stack[k];
        }
    }
    for (int k = 0; k < UI_WINDOWS; k++) {
        l.stack[k] = stack[k];
    }
}

void save_windows(void)
{
    Layout &l = client().layout;
    FILE *f = fopen("layout.toml.new", "wb");

    if (!f) {
        return;
    }
    fprintf(f, "# openMerc client windows: name, moved, corner, distance x, distance y, sized, size units, locked, "
               "minimized, closed\n");
    fprintf(f, "# (back to front; delete this file to put every window back where it starts)\nwindows = [\n");
    for (int k = 0; k < UI_WINDOWS; k++) {
        const int id = l.stack[k];
        const UiWindow &w = l.windows[id];
        const int *a = ui_window_unit(l, id, 0), *b = ui_window_unit(l, id, 1);

        fprintf(f, "  [\"%s\", %d, %d, %d, %d, %d, %d, %d, %d, %d, %d],\n", ui_window_name(id), w.moved ? 1 : 0,
                w.corner, w.off_x, w.off_y, w.sized ? 1 : 0, a ? *a : 0, b ? *b : 0, w.locked ? 1 : 0,
                w.minimized ? 1 : 0, w.closed ? 1 : 0);
    }
    fprintf(f, "]\n");
    bool ok = !ferror(f);

    if (fclose(f) != 0) {
        ok = false;
    }
    if (!ok) { /* a full disk never loses the old file */
        remove("layout.toml.new");
        return;
    }
#ifdef _WIN32
    remove("layout.toml"); /* MSVCRT rename() does not replace a file */
#endif
    rename("layout.toml.new", "layout.toml");
}
