#include "core/compat.h"
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"

void copyspritex(int nr, int xpos, int ypos, int effect);

struct ui_rect ui[UI_PANELS];
int ui_skill_rows, ui_skill_count, ui_inv_cols, ui_inv_rows, ui_log_lines, ui_log_cols;
int ui_modern;
static int ui_skill_cap; /* modern: the skill rows that fit */
int ui_classic;          /* the player's choice (merc.dat): the original 800x600 interface */
struct ui_rect ui_world;
int ui_map_x0, ui_map_x1, ui_map_y0, ui_map_y1;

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
    ui_skill_count = UI_SKILLS;
    ui_inv_cols = 2;
    ui_inv_rows = 5;
    ui_log_lines = 22;
    ui_log_cols = 49;

    ui_modern = 0;
    ui_world = (struct ui_rect){0, 0, MODEX, MODEY}; /* the frame covers all but its hole */
    view_x = 0;
    view_y = 440;
    view_top = 200;
    /* clicks reach these tiles (the frame's hole is off-centre) */
    ui_map_x0 = 3;
    ui_map_x1 = TILEX - 7;
    ui_map_y0 = 7;
    ui_map_y1 = TILEY - 3;
}

/*
 * The modern interface for a w x h canvas: the world in the middle, all the
 * skills on the left, equipment, character, minimap, the whole backpack,
 * money, values and buttons on the right, a wide chat at the bottom.
 * Every panel's picture comes from the classic frame (ui_draw_frame).
 */

#define RIGHT_W 330 /* the right column */
#define LEFT_W  220 /* the stats and skills */

void layout_modern(int w, int h)
{
    int x0 = w - RIGHT_W, log_h, inv_y;

    ui_modern = 1;

    /* left: the learned skills, as many as the height allows */
    ui_skill_cap = min(UI_SKILLS, (h - 170) / 14);
    ui[UI_STATS] = (struct ui_rect){0, 0, 219, 0};
    ui_fit_skills(ui_skill_cap);

    /* right: equipment + character (as in the frame) and the minimap on top,
       the whole backpack, money and values, the buttons at the bottom */
    ui[UI_WORN] = (struct ui_rect){x0 + 1, 0, 70, 211};
    ui[UI_CHAR] = (struct ui_rect){x0 + 71, 0, 125, 200};
    ui[UI_MINIMAP] = (struct ui_rect){x0 + 201, 3, 128, 128};
    ui_inv_cols = 8;
    ui_inv_rows = 5;
    inv_y = 216;
    ui[UI_INV] = (struct ui_rect){x0 + 3, inv_y, ui_inv_cols * 35 + 3, ui_inv_rows * 35 + 2};
    ui[UI_MONEY] = (struct ui_rect){x0 + 3, inv_y + ui_inv_rows * 35 + 3, 83, 84};
    ui[UI_INFO] = (struct ui_rect){x0 + 91, inv_y + ui_inv_rows * 35 + 4, 158, 45};
    ui[UI_BUTTONS] = (struct ui_rect){w - 196, h - 100, 196, 100};

    /* bottom: the chat between the columns */
    ui_log_lines = min(30, max(12, (h / 4 - 12) / 10));
    log_h = ui_log_lines * 10 + 21;
    ui[UI_LOG] = (struct ui_rect){LEFT_W, h - log_h, x0 - LEFT_W, log_h};
    ui_log_cols = min(UI_LOG_WIDTH - 1, (ui[UI_LOG].w - 8) / 6);

    /* the world: the rest, the player in its middle (the classic frame
       shows him 25 lines below the middle of its hole: sprites reach up) */
    ui_world = (struct ui_rect){LEFT_W, 0, x0 - LEFT_W, h - log_h};
    view_x = ui_world.x + ui_world.w / 2 - MODEX / 2;
    view_y = ui_world.y + ui_world.h / 2 + 41;
    view_top = 0;
    ui_map_x0 = 1;
    ui_map_x1 = TILEX - 2;
    ui_map_y0 = 1;
    ui_map_y1 = TILEY - 2;

    /* a shop opens over the world, at its lower left */
    ui[UI_SHOP] = (struct ui_rect){ui_world.x + 16, max(0, ui_world.y + ui_world.h - 326), 296, 310};
}

/* the skill list shows the learned skills (skilltab is sorted with them
   first) and grows with them; it scrolls only when they don't all fit */
void ui_fit_skills(int learned)
{
    if (!ui_modern) {
        return;
    }
    ui_skill_count = learned;
    ui_skill_rows = min(learned, ui_skill_cap);
    ui[UI_STATS].h = 170 + ui_skill_rows * 14;
}

/* the canvas for a window of ww x wh pixels: the scale that keeps it near
   1920x1080 (whole numbers only, so the pixels stay sharp) */
void ui_canvas_for_window(int ww, int wh, int *cw, int *ch)
{
    int scale = max(1, (wh + 540) / 1080);

    while (scale > 1 && (ww / scale < UI_MIN_W || wh / scale < UI_MIN_H)) {
        scale--;
    }
    *cw = max(UI_MIN_W, ww / scale);
    *ch = max(UI_MIN_H, wh / scale);
}

int ui_inside(int p, int x, int y)
{
    return x >= ui[p].x && y >= ui[p].y && x < ui[p].x + ui[p].w && y < ui[p].y + ui[p].h;
}

/* over a panel's picture (modern only: there the world is everything else) */
int ui_over_panel(int x, int y)
{
    int p;

    if (!ui_modern) {
        return 0;
    }
    for (p = 0; p < UI_PANELS; p++) {
        if (p != UI_SHOP && ui_inside(p, x, y)) {
            return 1;
        }
    }
    return !(x >= ui_world.x && y >= ui_world.y && x < ui_world.x + ui_world.w && y < ui_world.y + ui_world.h);
}

/* ---- the panels' pictures, cut from the classic frame (sprite 1) ---- */

#define FRAME 1

/* a piece of the frame, once */
static void piece(int sx, int sy, int sw, int sh, int dx, int dy)
{
    render_sprite_rect(FRAME, sx, sy, sw, sh, dx, dy, sw, sh);
}

static void stats_frame(void)
{
    int x = ui[UI_STATS].x, y = ui[UI_STATS].y, rows = ui_skill_rows;

    piece(0, 0, 220, 112, x, y);                                            /* attributes and the three values */
    render_sprite_rect(FRAME, 0, 182, 220, 14, x, y + 112, 220, rows * 14); /* one skill row, repeated */
    piece(0, 252, 220, 58, x, y + 112 + rows * 14);                         /* Update, the current values */
    if (rows < ui_skill_count) {                                            /* the scroll arrows */
        piece(205, 112, 15, 42, x + 205, y + 112);
        piece(205, 210, 15, 42, x + 205, y + 70 + rows * 14);
    }
}

static void inventory_frame(void)
{
    int gx = ui[UI_INV].x - 1, gy = ui[UI_INV].y, c, r;

    for (r = 0; r < ui_inv_rows; r++) {
        render_sprite_rect(FRAME, 218, 0, 35, 35, gx, gy + r * 35, ui_inv_cols * 35, 35); /* the slots */
        piece(288, 0, 2, 35, gx + ui_inv_cols * 35, gy + r * 35);                         /* right edge */
    }
    for (c = 0; c < ui_inv_cols; c++) {
        piece(218, 175, 35, 2, gx + c * 35, gy + ui_inv_rows * 35); /* bottom edge */
    }
    piece(288, 175, 2, 2, gx + ui_inv_cols * 35, gy + ui_inv_rows * 35);
}

static void log_frame(void)
{
    int x = ui[UI_LOG].x, y = ui[UI_LOG].y, w = ui[UI_LOG].w, h = ui[UI_LOG].h;

    render_sprite_rect(FRAME, 505, 5, 285, 215, x, y, w, h);          /* the stone */
    render_sprite_rect(FRAME, 500, 0, 100, 2, x, y, w, 2);            /* top */
    render_sprite_rect(FRAME, 500, 239, 100, 2, x, y + h - 2, w, 2);  /* bottom */
    render_sprite_rect(FRAME, 520, 226, 100, 1, x, y + h - 14, w, 1); /* above the input line */
    render_sprite_rect(FRAME, 497, 20, 2, 100, x, y, 2, h);           /* left */
    render_sprite_rect(FRAME, 798, 20, 2, 100, x + w - 2, y, 2, h);   /* right */
}

/* everything but the world: the classic frame, or the modern panels on the
   dark blue of the frame */
void ui_draw_frame(void)
{
    int x0;

    if (!ui_modern) {
        copyspritex(FRAME, 0, 0, 0);
        return;
    }
    x0 = ui[UI_WORN].x - 1;

    render_sprite_rect(FRAME, 132, 504, 80, 80, 0, 0, LEFT_W, MAXY);     /* left column */
    render_sprite_rect(FRAME, 132, 504, 80, 80, x0, 0, MAXX - x0, MAXY); /* right column */
    stats_frame();
    piece(301, 0, 198, 212, x0, 0);                                      /* equipment and character */
    piece(0, 468, 132, 132, ui[UI_MINIMAP].x - 3, ui[UI_MINIMAP].y - 3); /* minimap */
    inventory_frame();
    piece(218, 175, 85, 86, ui[UI_MONEY].x - 1, ui[UI_MONEY].y - 1);      /* money */
    piece(641, 239, 159, 44, ui[UI_INFO].x - 1, ui[UI_INFO].y - 1);       /* values */
    piece(606, 503, 194, 96, ui[UI_BUTTONS].x + 2, ui[UI_BUTTONS].y + 3); /* buttons */
    log_frame();
}
