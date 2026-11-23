#include "core/compat.h"
#include "game/layout.h"

struct ui_rect ui[UI_PANELS];
int ui_skill_rows, ui_inv_cols, ui_inv_rows, ui_log_lines, ui_log_cols;

/* the original interface: the panels of the frame picture (sprite 1) */
void layout_classic(void)
{
    static const struct ui_rect classic[UI_PANELS] = {
            [UI_STATS] = {0, 0, 219, 310},    [UI_INV] = {219, 0, 83, 176},        [UI_MONEY] = {219, 176, 83, 84},
            [UI_WORN] = {302, 0, 70, 211},    [UI_CHAR] = {372, 0, 125, 200},      [UI_LOG] = {497, 0, 303, 240},
            [UI_INFO] = {642, 240, 158, 45},  [UI_BUTTONS] = {604, 500, 196, 100}, [UI_MINIMAP] = {3, 471, 128, 128},
            [UI_SHOP] = {220, 260, 296, 310},
    };
    int n;

    for (n = 0; n < UI_PANELS; n++) {
        ui[n] = classic[n];
    }
    ui_skill_rows = 10;
    ui_inv_cols = 2;
    ui_inv_rows = 5;
    ui_log_lines = 22;
    ui_log_cols = 49;
}

int ui_inside(int p, int x, int y)
{
    return x >= ui[p].x && y >= ui[p].y && x < ui[p].x + ui[p].w && y < ui[p].y + ui[p].h;
}
