#include "core/compat.h"
#include "app/app.h"
#include "core/common.h"
#include "core/client.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "app/client_root.h"

/* the autowalk squares in UI_AUTOWALK: North (top left), East, West, South,
   as the compass letters and the classic squares at the world's corners */
const struct ui_rect ui_walk_square[4] = {{32, 35, 30, 16}, {66, 35, 30, 16}, {32, 53, 30, 16}, {66, 53, 30, 16}};

/* the original interface: the panels of the frame picture (sprite 1) */
void layout_classic(void)
{
    Layout &l = client().layout;
    static const struct ui_rect classic[UI_PANELS] = {
            /* in enum ui_panel's order; the modern-only panels stay empty */
            {0, 0, 219, 310},     /* UI_STATS */
            {0, 266, 158, 44},    /* UI_VITALS */
            {219, 0, 83, 176},    /* UI_INV */
            {219, 176, 83, 84},   /* UI_MONEY */
            {302, 0, 70, 211},    /* UI_WORN */
            {372, 0, 125, 200},   /* UI_CHAR */
            {497, 0, 303, 240},   /* UI_LOG */
            {642, 240, 158, 45},  /* UI_INFO */
            {604, 500, 196, 100}, /* UI_BUTTONS */
            {3, 471, 128, 128},   /* UI_MINIMAP */
            {220, 260, 296, 310}, /* UI_SHOP */
    };
    static_assert(UI_SHOP == 10, "the classic table lists the panels up to UI_SHOP in order");
    int n;

    for (n = 0; n < UI_PANELS; n++) {
        l.panels[n] = classic[n];
    }
    l.skill_rows = 10;
    l.skill_count = UI_SKILLS;
    l.inv_cols = 2;
    l.inv_rows = 5;
    l.log_lines = 22;
    l.log_cols = 49;
    l.map_zoom = 1;
    l.stat_wide = 0;
    l.cg = (struct ui_char_geo){{1, 36}, 2, 30, 32, 1, 2, 125, 28, 152, 172, 91, 54 - 16, 1, 127, 7, 6, 62};

    l.modern = 0;
    l.world = (struct ui_rect){0, 0, MODEX, MODEY}; /* the frame covers all but its hole */
    client().layout.view_x = 0;
    client().layout.view_y = 440;
    client().layout.view_top = 200;
    /* clicks reach these tiles (the frame's hole is off-centre) */
    l.map_x0 = 3;
    l.map_x1 = TILEX - 7;
    l.map_y0 = 7;
    l.map_y1 = TILEY - 3;
}

/*
 * The modern interface for a w x h canvas: the world in the middle, all the
 * skills on the left, equipment, character, minimap, the whole backpack,
 * money, values and buttons on the right, a wide chat at the bottom.
 * Every panel's picture comes from the classic frame (ui_draw_frame).
 */

#define RIGHT_W 330                    /* the right column */
#define LEFT_W  276                    /* attributes, skills, spells, the minimap below them */
#define STATS_W 207                    /* the frame's stats table, to its gold edge */
#define WIDE    55                     /* modern: the tables as wide as the minimap's frame (262) */
#define MAP_BOX 262                    /* the minimap at 2x (256) in its frame */
#define TITLE_H 22                     /* a section's title bar */
#define SECTION 34                     /* a table's closing line, a gap, a title bar (before skills, spells) */
#define CHAR_W  (RIGHT_W - 8 - 2 * 37) /* the character between the two equipment columns */
#define SPELL_W 53                     /* an active spell: icon, bar, time */
#define SPELL_H 44

static void place_right(int rows);

void layout_modern(int w, int h)
{
    Layout &l = client().layout;
    int x0 = w - RIGHT_W, log_h;

    l.modern = 1;

    /* left: the learned skills, as many as the height allows above the
       minimap, which sits in the bottom left corner as in the original */
    l.stat_wide = WIDE;
    l.skill_cap = min(UI_SKILLS, max(1, (h - MAP_BOX - 266) / 14));
    l.panels[UI_STATS] = (struct ui_rect){7, 6 + TITLE_H + 2, STATS_W + WIDE, 0};
    ui_fit_skills(l.skill_cap, 0);
    l.map_zoom = 2;
    l.panels[UI_MINIMAP] = (struct ui_rect){10, h - MAP_BOX - 1, 128 * 2, 128 * 2};

    /* right: the active spells on top, the character (equipment on both
       sides of a larger portrait, the bars, the vitals and values), the
       backpack with the purse; the autowalk compass and the buttons at the
       bottom. The spells' rows move the rest down (place_right) */
    l.cg = (struct ui_char_geo){{2, RIGHT_W - 8 - 37 + 2}, 2,   60, 16, 2,  0, CHAR_W, 4, 146, 157, CHAR_W - 34, 2,
                                (CHAR_W - 200) / 2,        172, 12, 8,  200};
    l.inv_cols = 8;
    l.inv_rows = 5;
    /* the purse replaces the coin buttons and the money under the character */
    l.panels[UI_MONEY] = (struct ui_rect){0, 0, 0, 0};
    l.right_x0 = x0;
    /* the spell rows that fit above the compass's title: everything below
       the spells takes 575 lines plus 44 per row of spells */
    l.right_spell_cap = max(1, (h - 100 - TITLE_H - 2 - 8 - 575) / SPELL_H);
    place_right(1);
    /* the compass and the buttons end where the chat does (h - 4) */
    l.panels[UI_AUTOWALK] = (struct ui_rect){x0 + 2, h - 100, 128, 96}; /* as tall as the buttons' art */
    /* the buttons' art (194 x 96, drawn at +2/+3, its own gold border)
       beside the compass, under a title of the same width */
    l.panels[UI_BUTTONS] = (struct ui_rect){x0 + 132, h - 100 - 3, 196, 100};

    /* bottom: the chat between the columns */
    /* level with the minimap's frame and as tall (24 lines) */
    l.log_lines = (MAP_BOX - 21) / 10;
    log_h = MAP_BOX;
    l.panels[UI_LOG] = (struct ui_rect){LEFT_W, l.panels[UI_MINIMAP].y - 3, x0 - LEFT_W, log_h};
    l.log_cols = min(UI_LOG_WIDTH - 1, (l.panels[UI_LOG].w - 8 - 17) / 6); /* room for the scroll bar */
    l.panels[UI_LOGSCROLL] = (struct ui_rect){l.panels[UI_LOG].x + l.panels[UI_LOG].w - 17, l.panels[UI_LOG].y + 2, 15,
                                              l.panels[UI_LOG].h - 16};

    /* the world: the rest, the player in its middle (the classic frame
       shows him 25 lines below the middle of its hole: sprites reach up) */
    l.world =
            (struct ui_rect){LEFT_W, 0, x0 - LEFT_W, l.panels[UI_LOG].y - 3 - TITLE_H - 4}; /* above the chat's title */
    client().layout.view_x = l.world.x + l.world.w / 2 - MODEX / 2;
    client().layout.view_y = l.world.y + l.world.h / 2 + 41;
    client().layout.view_top = 0;
    l.map_x0 = 1;
    l.map_x1 = TILEX - 2;
    l.map_y0 = 1;
    l.map_y1 = TILEY - 2;

    /* a window (the purse's) in the middle of the world */
    l.panels[UI_DIALOG] =
            (struct ui_rect){l.world.x + (l.world.w - 280) / 2, l.world.y + (l.world.h - 124) / 2, 280, 124};

    /* a shop opens over the world, in its middle (the original's place) */
    l.panels[UI_SHOP] =
            (struct ui_rect){l.world.x + (l.world.w - 296) / 2, l.world.y + (l.world.h - 310) / 2, 296, 310};
}

/* the skill list shows the learned skills (skill_order is sorted with them
   first) and grows with them; it scrolls only when they don't all fit */
void ui_fit_skills(int learned, int spells)
{
    Layout &l = client().layout;
    if (!l.modern) {
        return;
    }
    l.skill_count = learned;
    l.skills_learned = learned - spells;
    l.skill_rows = min(learned, l.skill_cap);
    l.panels[UI_STATS].h = ui_row_top(8 + l.skill_rows) + 14; /* down to Update (the vitals are on the right) */
    l.panels[UI_STATS].w = STATS_W + WIDE + (l.skill_rows < l.skill_count ? 12 : 0); /* with the scroll bar */
}

/* the right column below the spells' title, for rows rows of spells */
static void place_right(int rows)
{
    Layout &l = client().layout;
    int x0 = l.right_x0, cy, inv_y;

    l.right_spell_rows = rows;
    l.panels[UI_SPELLS] = (struct ui_rect){x0 + 4, 4 + TITLE_H + 2, RIGHT_W - 8, rows * SPELL_H + 4};
    cy = l.panels[UI_SPELLS].y + l.panels[UI_SPELLS].h + 8 + TITLE_H + 2;
    l.panels[UI_WORN] = (struct ui_rect){x0 + 4, cy, RIGHT_W - 8, 212};
    l.panels[UI_CHAR] = (struct ui_rect){x0 + 4 + 37, cy, CHAR_W, 212};
    l.panels[UI_VITALS] = (struct ui_rect){x0 + 4, cy + 214, 158, 42};
    l.panels[UI_INFO] = (struct ui_rect){x0 + 168, cy + 215, 158, 45};
    inv_y = cy + 214 + 44 + 8 + TITLE_H + 2;
    l.panels[UI_INV] = (struct ui_rect){x0 + (RIGHT_W - 282) / 2 + 1, inv_y, l.inv_cols * 35 + 3, l.inv_rows * 35 + 2};
    l.panels[UI_PURSE] = (struct ui_rect){x0 + 4, inv_y + l.inv_rows * 35 + 4, RIGHT_W - 8, 32};
}

void ui_fit_spells(int active)
{
    Layout &l = client().layout;
    int per_row = (RIGHT_W - 8) / SPELL_W, rows = max(1, (active + per_row - 1) / per_row);

    if (!l.modern) {
        return;
    }
    rows = min(rows, l.right_spell_cap);
    if (rows != l.right_spell_rows) {
        place_right(rows);
    }
}

int ui_worn_slot(int x, int y, int *tx, int *ty)
{
    Layout &l = client().layout;
    int px = x - l.panels[UI_WORN].x, py = y - l.panels[UI_WORN].y, c;

    if (!l.modern) { /* the frame's two columns */
        if (px > 0 && px < 69 && py > 1 && py < 175 + 35) {
            *tx = px / 35;
            *ty = (py - 1) / 35;
            return 1;
        }
        return 0;
    }
    for (c = 0; c < 2; c++) { /* a column on each side of the character */
        int lx = px - l.cg.worn_x[c] + 1, ly = py - l.cg.worn_y0 + 1;

        if (lx >= 0 && lx < 35 && ly >= 0 && ly < 6 * 35) {
            *tx = c;
            *ty = ly / 35;
            return 1;
        }
    }
    return 0;
}

/* skill rows shown that are skills (the rest are spells) */
static int skill_rows_shown(void)
{
    return max(0, min(client().layout.skill_rows, client().layout.skills_learned - (int)client().screen.skill_pos));
}

int ui_row_top(int row)
{
    int top = 2 + row * 14;

    if (!client().layout.modern || row < 8) {
        return top;
    }
    top += SECTION; /* the skills' title */
    if (row - 8 >= skill_rows_shown() && skill_rows_shown() < client().layout.skill_rows) {
        top += SECTION; /* a spell row, or Update after the spells */
    }
    return top;
}

int ui_row_at(int y)
{
    int row;

    for (row = 0; row <= 8 + client().layout.skill_rows; row++) {
        if (y >= ui_row_top(row) && y < ui_row_top(row) + 14) {
            return row;
        }
    }
    return -1;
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
    Layout &l = client().layout;
    return x >= l.panels[p].x && y >= l.panels[p].y && x < l.panels[p].x + l.panels[p].w &&
           y < l.panels[p].y + l.panels[p].h;
}

/* over a panel's picture (modern only: there the world is everything else) */
int ui_over_panel(int x, int y)
{
    Layout &l = client().layout;
    int p;

    if (!l.modern) {
        return 0;
    }
    for (p = 0; p < UI_PANELS; p++) {
        /* not the shop (over the world, checked before) nor the purse's
           window (its place is kept while closed; open, it takes all input) */
        if (p != UI_SHOP && p != UI_DIALOG && ui_inside(p, x, y)) {
            return 1;
        }
    }
    return !(x >= l.world.x && y >= l.world.y && x < l.world.x + l.world.w && y < l.world.y + l.world.h);
}

/* ---- the panels' pictures, cut from the classic frame (sprite 1) ---- */

#define FRAME 1

/* a piece of the frame, once */
static void piece(int sx, int sy, int sw, int sh, int dx, int dy)
{
    app().renderer->sprite_rect(FRAME, sx, sy, sw, sh, dx, dy, sw, sh);
}

/* frame rows sx..sx+sw, sy..sy+h at dx/dy, widened by WIDE inside the cost
   column (x 170 of the frame), so the numbers keep their places. The added
   part is one piece of row msy of the frame (x 40.., inside the name column,
   which has no dividers): one stretch of line and stone, not a repeated
   slice (that made the gold line jagged) */
static void wide_rows(int sx, int sy, int sw, int h, int msy, int dx, int dy, int rows)
{
    int r;

    for (r = 0; r < rows; r++, dy += h) {
        piece(sx, sy, 170 - sx, h, dx, dy);
        piece(40, msy, WIDE, h, dx + 170 - sx, dy);
        piece(170, sy, sx + sw - 170, h, dx + 170 - sx + WIDE, dy);
    }
}

/* table rows at dx/dy, each a different row of the frame's stats table (its
   18 rows of 14, y 0-251, have the same columns), starting at frame row
   first: one row repeated showed its pattern over and over */
static void varied_rows(int first, int dx, int dy, int rows)
{
    int r, sy;

    for (r = 0; r < rows; r++) {
        sy = 14 * ((first + r) % 18);
        wide_rows(0, sy, STATS_W, 14, sy, dx, dy + r * 14, 1);
    }
}

void ui_title(int x, int y, int w, const char *text)
{
    ui_draw_box(x, y, w, TITLE_H);
    app().renderer->xputtext(x + 8, y + 7, 1, (char *)"%s", text);
}

/* a title bar over the left column */
static void title(int y, const char *text)
{
    ui_title(6, y, STATS_W + WIDE + 2, text);
}

/* attributes, skills, spells (titled tables), Update below the last */
static void stats_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_STATS].x, y = l.panels[UI_STATS].y, skills = skill_rows_shown(), spells = l.skill_rows - skills,
        t;

    title(y - TITLE_H - 2, "ATTRIBUTES");
    wide_rows(0, 0, STATS_W, 112, 0, x, y, 1); /* attributes, hitpoints, endurance, mana */
    wide_rows(0, 14, STATS_W, 2, 14, x, y + 112, 1);

    t = ui_row_top(8) - 2; /* the skills' first row line */
    title(y + t - TITLE_H - 2, "SKILLS");
    varied_rows(8, x, y + t, skills);
    if (spells) {
        wide_rows(0, 14, STATS_W, 2, 14, x, y + t + skills * 14, 1);
        t = ui_row_top(8 + skills) - 2;
        title(y + t - TITLE_H - 2, "SPELLS");
        varied_rows(3, x, y + t, spells);
    }
    t = ui_row_top(8 + l.skill_rows) - 2;
    wide_rows(0, 252, STATS_W, 14, 182, x, y + t, 1);       /* Update */
    wide_rows(108, 266, 99, 2, 14, x + 108, y + t + 14, 1); /* the line under its cells */

    if (l.skill_rows < l.skill_count) { /* the scroll bar: arrows and the track between */
        t = ui_row_top(8) - 2;
        app().renderer->sprite_rect(FRAME, 205, 182, 15, 14, x + 205 + WIDE, y + t, 15, l.skill_rows * 14);
        piece(205, 112, 15, 42, x + 205 + WIDE, y + t);
        piece(205, 210, 15, 42, x + 205 + WIDE, y + t + l.skill_rows * 14 - 42);
    }

    title(l.panels[UI_MINIMAP].y - 3 - TITLE_H - 4, "MAP");
}

/* the minimap's frame: gold lines around it, black inside */
static void minimap_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_MINIMAP].x - 3, y = l.panels[UI_MINIMAP].y - 3, s = l.panels[UI_MINIMAP].w + 6;

    app().renderer->fillrect(x, y, s, s, 0);
    app().renderer->sprite_rect(FRAME, 500, 0, 100, 2, x, y, s, 2);           /* top */
    app().renderer->sprite_rect(FRAME, 500, 239, 100, 2, x, y + s - 2, s, 2); /* bottom */
    app().renderer->sprite_rect(FRAME, 497, 20, 2, 100, x, y, 2, s);          /* left */
    app().renderer->sprite_rect(FRAME, 798, 20, 2, 100, x + s - 2, y, 2, s);  /* right */
}

static void inventory_frame(void)
{
    Layout &l = client().layout;
    int gx = l.panels[UI_INV].x - 1, gy = l.panels[UI_INV].y, c, r;

    for (r = 0; r < l.inv_rows; r++) {
        app().renderer->sprite_rect(FRAME, 218, 0, 35, 35, gx, gy + r * 35, l.inv_cols * 35, 35); /* the slots */
        piece(288, 0, 2, 35, gx + l.inv_cols * 35, gy + r * 35);                                  /* right edge */
    }
    for (c = 0; c < l.inv_cols; c++) {
        piece(218, 175, 35, 2, gx + c * 35, gy + l.inv_rows * 35); /* bottom edge */
    }
    piece(288, 175, 2, 2, gx + l.inv_cols * 35, gy + l.inv_rows * 35);
}

/* a panel of the frame's stone with its gold border */
void ui_draw_box(int x, int y, int w, int h)
{
    app().renderer->sprite_rect(FRAME, 505, 5, 270, 204, x, y, w,
                                h); /* the stone: 3 x 2 of its 90 x 102 repeat: no seams */
    app().renderer->sprite_rect(FRAME, 500, 0, 100, 2, x, y, w, 2);           /* top */
    app().renderer->sprite_rect(FRAME, 500, 239, 100, 2, x, y + h - 2, w, 2); /* bottom */
    app().renderer->sprite_rect(FRAME, 497, 20, 2, 100, x, y, 2, h);          /* left */
    app().renderer->sprite_rect(FRAME, 798, 20, 2, 100, x + w - 2, y, 2, h);  /* right */
}

/* the purse: a pile of gold and a pile of silver (cut from the coin
   buttons) with the amounts beside them (purse.cpp) */
static void purse_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_PURSE].x, y = l.panels[UI_PURSE].y, w = l.panels[UI_PURSE].w;

    ui_draw_box(x, y, w, l.panels[UI_PURSE].h);
    piece(274, 203, 29, 30, x, y + 1);         /* the 1,000 gold pile */
    piece(246, 175, 30, 30, x + w / 2, y + 1); /* the 10 silver pile */
    app().renderer->sprite_rect(FRAME, 497, 20, 2, 100, x + w / 2 - 2, y, 2, l.panels[UI_PURSE].h); /* between them */
}

static void log_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_LOG].x, y = l.panels[UI_LOG].y, w = l.panels[UI_LOG].w, h = l.panels[UI_LOG].h;

    app().renderer->sprite_rect(FRAME, 505, 5, 270, 204, x, y, w,
                                h); /* the stone: 3 x 2 of its 90 x 102 repeat: no seams */
    app().renderer->sprite_rect(FRAME, 500, 0, 100, 2, x, y, w, 2);            /* top */
    app().renderer->sprite_rect(FRAME, 500, 239, 100, 2, x, y + h - 2, w, 2);  /* bottom */
    app().renderer->sprite_rect(FRAME, 520, 226, 100, 1, x, y + h - 14, w, 1); /* above the input line */
    app().renderer->sprite_rect(FRAME, 497, 20, 2, 100, x, y, 2, h);           /* left */
    app().renderer->sprite_rect(FRAME, 798, 20, 2, 100, x + w - 2, y, 2, h);   /* right */
}

/* the character panel: its title, the frame's two equipment columns on
   either side, stone between them (portrait, names, bars: engine.cpp), the
   vitals and the values side by side below */
static void character_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_WORN].x, y = l.panels[UI_WORN].y;

    ui_title(x - 2, y - TITLE_H - 2, RIGHT_W - 4, "CHARACTER");
    piece(301, 0, 37, 212, x, y);                            /* Head, Body, Neck, Right Hand, Right Ring, Legs */
    piece(336, 0, 37, 212, x + l.panels[UI_WORN].w - 37, y); /* Back, Arms, Belt, Left Hand, Left Ring, Feet */
    ui_draw_box(l.panels[UI_CHAR].x, y, l.panels[UI_CHAR].w, 212);
    /* vitals: hitpoints, endurance, mana; their table is 2 narrower than the
       values' in the frame: a slice of a row widens it, then its edge */
    piece(0, 266, 155, 42, l.panels[UI_VITALS].x, l.panels[UI_VITALS].y);
    piece(150, 266, 2, 42, l.panels[UI_VITALS].x + 155, l.panels[UI_VITALS].y);
    piece(155, 266, 2, 42, l.panels[UI_VITALS].x + 157, l.panels[UI_VITALS].y);
    /* the line under Mana (the frame's own there is faint: a row line) */
    piece(0, 294, 155, 2, l.panels[UI_VITALS].x, l.panels[UI_VITALS].y + 42);
    piece(150, 294, 2, 2, l.panels[UI_VITALS].x + 155, l.panels[UI_VITALS].y + 42);
    piece(155, 294, 2, 2, l.panels[UI_VITALS].x + 157, l.panels[UI_VITALS].y + 42);
    piece(641, 239, 159, 44, l.panels[UI_INFO].x - 1, l.panels[UI_INFO].y - 1); /* weapon, armor, experience */
}

/* the autowalk compass: the four brown squares (the classic ones at the
   corners of the world) around its centre, each in its direction (the
   view's diagonals: North top left, East top right, West bottom left,
   South bottom right) with its letter from the frame's compass outside;
   the triangles in them are drawn by panels.cpp */
static void autowalk_frame(void)
{
    Layout &l = client().layout;
    int x = l.panels[UI_AUTOWALK].x, y = l.panels[UI_AUTOWALK].y, n;

    ui_title(x, y - TITLE_H - 2, l.panels[UI_AUTOWALK].w, "AUTOWALK");
    ui_draw_box(x, y, l.panels[UI_AUTOWALK].w, l.panels[UI_AUTOWALK].h);
    /* the frame's compass letters, each outside its square */
    static const struct ui_rect letter[4] = {
            {278, 566, 14, 13}, {319, 566, 11, 13}, {276, 582, 17, 13}, {320, 583, 10, 13}};
    static const int letter_x[4] = {14, 102, 13, 102}, letter_y[4] = {24, 24, 68, 68};
    /* each direction's own brown square, from its corner of the classic world */
    static const struct ui_rect square[4] = {
            {149, 307, 30, 16}, {621, 307, 30, 16}, {215, 509, 30, 16}, {555, 509, 30, 16}};

    app().renderer->sprite_rect_navy(FRAME, 505, 5, 270, 204, x + 2, y + 2, l.panels[UI_AUTOWALK].w - 4,
                                     l.panels[UI_AUTOWALK].h - 4); /* blue */
    for (n = 0; n < 4; n++) {
        if (n == 0) { /* North's top left corner in the frame holds a piece of another line */
            piece(157, 307, 22, 3, x + ui_walk_square[n].x + 8, y + ui_walk_square[n].y);
            piece(149, 310, 30, 13, x + ui_walk_square[n].x, y + ui_walk_square[n].y + 3);
        } else {
            piece(square[n].x, square[n].y, 30, 16, x + ui_walk_square[n].x, y + ui_walk_square[n].y);
        }
        piece(letter[n].x, letter[n].y, letter[n].w, letter[n].h, x + letter_x[n], y + letter_y[n]);
    }
}

/* everything but the world: the classic frame, or the modern panels on the
   dark blue of the frame */
void ui_draw_frame(void)
{
    Layout &l = client().layout;
    int x0;

    if (!l.modern) {
        app().renderer->copyspritex(FRAME, 0, 0, 0);
        return;
    }
    x0 = l.panels[UI_WORN].x - 4;

    app().renderer->sprite_rect_navy(FRAME, 505, 5, 270, 204, 0, 0, LEFT_W, app().renderer->height()); /* left column */
    app().renderer->sprite_rect_navy(FRAME, 505, 5, 270, 204, x0, 0, app().renderer->width() - x0,
                                     app().renderer->height()); /* right column */
    stats_frame();
    minimap_frame();
    character_frame();
    ui_title(x0 + 2, l.panels[UI_INV].y - TITLE_H - 4, RIGHT_W - 4, "BACKPACK");
    /* stone around the grid, so the backpack is as wide as the column */
    ui_draw_box(x0 + 4, l.panels[UI_INV].y - 2, RIGHT_W - 8, l.inv_rows * 35 + 6);
    inventory_frame();
    purse_frame();
    ui_title(x0 + 2, l.panels[UI_SPELLS].y - TITLE_H - 2, RIGHT_W - 4, "ACTIVE SPELLS");
    ui_draw_box(l.panels[UI_SPELLS].x, l.panels[UI_SPELLS].y, l.panels[UI_SPELLS].w, l.panels[UI_SPELLS].h);
    autowalk_frame();
    piece(606, 503, 194, 96, l.panels[UI_BUTTONS].x + 2, l.panels[UI_BUTTONS].y + 3); /* buttons */
    log_frame();
    /* the chat's and the buttons' titles, level with the map's and the compass's */
    ui_title(l.panels[UI_LOG].x, l.panels[UI_LOG].y - TITLE_H - 4, l.panels[UI_LOG].w, "CHAT");
    ui_title(l.panels[UI_BUTTONS].x + 2, l.panels[UI_AUTOWALK].y - TITLE_H - 2, 194, "HOTKEYS");
}
