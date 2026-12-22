/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The interface's panels: where each part of the game screen is drawn and
 * where it takes clicks. Every position in engine.cpp (drawing) and input.cpp
 * (mouse) is relative to its panel's corner, so a layout only sets these.
 *
 * layout_modern() docks them around the world for the window's size; the
 * panels' pictures are cut from the original frame picture (sprite 1).
 */
#ifndef OPENMERC_LAYOUT_H
#define OPENMERC_LAYOUT_H

enum ui_panel {
    UI_STATS,     /* attributes, hitpoints/endurance/mana, skills (+ scroll), Update */
    UI_VITALS,    /* current hitpoints, endurance, mana */
    UI_INV,       /* the backpack slots and their scroll bar */
    UI_WORN,      /* equipment (or the equipment of the character looked at) */
    UI_CHAR,      /* portrait, name, rank, bars, spells, money */
    UI_LOG,       /* the chat/log lines and the input line */
    UI_INFO,      /* weapon value, armor value, experience */
    UI_HOTKEYS,   /* the twelve user buttons (skills and spells) */
    UI_MINIMAP,   /* the 128x128 map */
    UI_SHOP,      /* a shop or depot, when open */
    UI_PURSE,     /* gold and silver */
    UI_DIALOG,    /* a window over the world (the purse's) */
    UI_SPELLS,    /* the active spells with their time left */
    UI_AUTOWALK,  /* the compass that starts walking in a direction */
    UI_LOGSCROLL, /* the chat's scroll bar, at its right edge */
    UI_MENU,      /* the buttons that open and close the windows, the speed/option buttons and Exit */
    UI_PANELS
};

struct ui_rect {
    int x, y, w, h;
};

/* The windows: groups of panels the player can move (and some resize). Each has a title bar with a padlock; a
   locked window stays where it is. Their positions are the player's (layout.toml, app/window_store.h). */
enum ui_window {
    W_STATS,    /* attributes, skills, spells (UI_STATS) */
    W_MAP,      /* the minimap and the compass (UI_MINIMAP, UI_AUTOWALK) */
    W_SPELLS,   /* the active spells (UI_SPELLS) */
    W_CHAR,     /* equipment, character, vitals, values (UI_WORN, UI_CHAR, UI_VITALS, UI_INFO) */
    W_BACKPACK, /* the backpack and the purse (UI_INV, UI_PURSE) */
    W_HOTKEYS,  /* the twelve user buttons (UI_HOTKEYS) */
    W_CHAT,     /* the chat (UI_LOG, UI_LOGSCROLL) */
    W_MENU,     /* open/close buttons, speed and option buttons, Exit (UI_MENU); never closes */
    UI_WINDOWS
};

struct UiWindow {
    int x = 0, y = 0, w = 0, h = 0; /* the whole window, title bar included */
    int title_w = 0;                /* the title bar's width (the stats' is narrower than the scroll bar's end) */
    bool locked = true;             /* a locked window cannot be moved or resized */
    bool moved = false;             /* put somewhere by the player: x/y follow the corner it is anchored to */
    bool sized = false;             /* sized by the player: its size units are kept when the canvas changes */
    bool minimized = false;         /* rolled up to its title bar (its panels take no clicks and are not drawn) */
    bool closed = false;            /* not shown at all until the Menu opens it again (it keeps its place and size) */
    int corner = 0;                 /* the canvas corner it keeps its distance to: 1 = right, 2 = bottom */
    int off_x = 0, off_y = 0;       /* the distances to that corner's edges */
};

/* what a window's grip changes: nothing, the stats' rows, the backpack's columns and rows (together at most 40
   slots), the minimap's size in steps, the chat's width and lines, the hotkeys' columns */
enum class Resize {
    None,
    Rows,
    Grid,
    Steps,
    Free,
    Flow /* the hotkeys: as many columns as the width holds */
};

struct UiWindowInfo {
    const char *name;  /* the key in layout.toml */
    const char *title; /* the title bar's text */
    Resize resize;
};
extern const UiWindowInfo ui_window_info[UI_WINDOWS];

/* the minimap's sizes: its box is 128 * step pixels */
#define UI_MAP_STEP     128
#define UI_MAP_MAX      3
#define UI_TITLE_H      22 /* a window's title bar */
#define UI_SPELL_W      38 /* an active spell's cell: the 32 pixel icon with the time under it ("12:34" is 30 wide) */
#define UI_SPELL_H      44
#define UI_SPELL_ROWS   2  /* the spell panel's height in rows, whatever is active (more rows: when buffs come) */
#define UI_HOTKEY_COUNT 12 /* the user buttons */
#define UI_HOTKEY_W     49 /* a hotkey's cell */
#define UI_HOTKEY_H     16

/* where the equipment and the character are drawn inside UI_WORN and
   UI_CHAR */
struct ui_char_geo {
    int worn_x[2], worn_y0;                    /* slot n: column n % 2, row n / 2 (35 apart) */
    int sprite_x, sprite_y, sprite_scale;      /* the portrait */
    int text_x, text_w;                        /* names and rank are centred in this */
    int top_name_y, name_y, rank_y;            /* selected/own name; own name; rank */
    int rank_x, rank_spr_y;                    /* the rank insignia */
    int bar_x, bar_y, bar_dy, bar_h, bar_full; /* hitpoints, endurance, mana; full = 100% */
};
/* The isometric minimap: the tile (dx, dy) from the player's, east (x + 1) and
   north (y + 1) as the world view turns them, under the pixel X/Y from the
   box's middle, a tile being 2 * zoom pixels wide and zoom high. */
void ui_iso_tile(int X, int Y, int zoom, int *dx, int *dy);

/* the autowalk square n (North, East, West, South) inside UI_AUTOWALK: the box's corners, whatever its size */
struct TextStyle;
void ui_text(int x, int y, int font, const TextStyle &style, const char *text); /* a line of the interface's text */
struct ui_rect ui_walk_square(int n);

#define UI_SKILLS    50  /* skill list entries (skill_order) */
#define UI_INV_SLOTS 40  /* backpack slots (pl.item) */
#define UI_LOG_WIDTH 512 /* longest stored chat entry, with the 0 */

/* the layout in use: client().layout (app/client_root.h); layout_modern() sets it */
struct Layout {
    struct ui_rect panels[UI_PANELS] = {};
    UiWindow windows[UI_WINDOWS] = {};
    int stack[UI_WINDOWS] = {W_STATS, W_MAP,      W_CHAT, W_HOTKEYS,
                             W_MENU,  W_BACKPACK, W_CHAR, W_SPELLS}; /* back to front */
    int canvas_w = 0, canvas_h = 0;
    int map_size = 2 * UI_MAP_STEP; /* the minimap's box in pixels */
    /* a window being moved (1) or resized (2) by the mouse: its place when the button went down */
    struct {
        int mode = 0, id = -1, grab_x = 0, grab_y = 0, w0 = 0, h0 = 0;
    } drag;
    bool dirty = false; /* the windows changed: the client writes layout.toml */

    /* where the world is drawn: view_x/view_y place the isometric map (the old
       XPOS/YPOS), view_top is the first line of the world (the frame covers the
       lines above it); the renderer reads them */
    int view_x = 0, view_y = 440, view_top = 200;
    /* the world is drawn this many times larger about the middle of `world` (the wheel changes it; GPU renderer
       only, 1 otherwise); the wheel steps through whole sizes (ui_next_zoom) */
    float world_zoom = 1.0f;

    /* the panels' sizes in rows and columns */
    int skill_rows = 0;              /* skills shown at once */
    int skill_count = 0;             /* skills in the list (the learned ones) */
    int inv_cols = 0, inv_rows = 0;  /* backpack slots shown (of 40) */
    int log_lines = 0, log_cols = 0; /* chat lines shown, characters per line */
    int map_iso_zoom = 2;            /* the minimap (isometric): the tile's height in pixels; the wheel changes it */
    int hotkey_cols = 4;             /* the hotkeys' columns (1..UI_HOTKEY_COUNT); the window's width sets it */

    struct ui_char_geo cg = {};
    int stat_base = 0; /* the tables have a cell this wide for the base value (after the total) */
    int stat_wide = 0; /* the tables are this much wider (in the cost column) */

    /* the world's area */
    struct ui_rect world = {};
    /* the tiles that take clicks (mouse_mapbox) */
    int map_x0 = 0, map_x1 = 0, map_y0 = 0, map_y1 = 0;

    /* counts the layout works out (layout.cpp) */
    int skills_learned = 0;                        /* learned skills that aren't spells (they sort first) */
    int skill_cap = 0;                             /* the skill rows that fit */
    int right_spell_cap = 0, right_spell_rows = 0; /* the spells' window: rows that fit, rows shown (UI_SPELL_ROWS) */
};

/* the smallest canvas the layout is made for */
#define UI_MIN_W 1024
#define UI_MIN_H 768

void layout_modern(int w, int h);
/* the window's members (panels) and size from its place and units; call after changing any of them */
void ui_place_window(int id);
/* the window that is frontmost at the point, -1 = none; the window a panel belongs to, -1 = none */
int ui_window_at(int x, int y);
int ui_window_of(int panel);
void ui_raise(int id);
/* closes or reopens a window (the Menu never closes); a reopened one comes to the front */
void ui_set_closed(int id, bool closed);
/* back to its default place and size */
void ui_reset_window(int id);
/* keeps the window's distance to the nearest canvas corner (for when the canvas changes) */
void ui_anchor(int id);
/* what the grip may do: set the window's units from the size the pointer asks for */
void ui_resize_to(int id, int want_w, int want_h);
/* the padlock and the grip, in canvas pixels */
struct ui_rect ui_padlock_rect(int id);
struct ui_rect ui_minimize_rect(int id); /* left of the close button (or of the padlock where there is none) */
struct ui_rect ui_close_rect(int id);    /* between the minimize button and the padlock */
bool ui_can_close(int id);               /* every window but the Menu, which brings the others back */
/* the hotkey slot n (0..11) inside UI_HOTKEYS, and the slot at a canvas point (-1 = none) */
struct ui_rect ui_hotkey_rect(int n);
int ui_hotkey_at(int x, int y);
/* the Menu's window buttons: button n (0..UI_WINDOWS-2) opens or closes window n (the Menu has none); its place
   inside UI_MENU */
struct ui_rect ui_menu_button_rect(int n);
/* a Menu cell (4 columns; rows 0-1 the window buttons, rows 2-3 below them the speed and option buttons) */
struct ui_rect ui_menu_cell(int col, int row);
struct ui_rect ui_grip_rect(int id);
struct ui_rect ui_title_rect(int id);
void ui_draw_background(void); /* the stone behind the world */
void ui_draw_window(int id);   /* a window's picture, titled */
void ui_canvas_for_window(int ww, int wh, int *cw, int *ch);
int ui_over_panel(int x, int y);
/* the canvas point the world is zoomed about: the player's own tile, which stays where it is */
void ui_zoom_centre(int *cx, int *cy);
/* whether the point is over the world and not over a panel */
int ui_in_world(int x, int y);
/* the sizes the wheel steps through, smallest first; the next one up or down from `zoom` (dir 1 = closer) */
float ui_next_zoom(float zoom, int dir);
void ui_draw_box(int x, int y, int w, int h);      /* stone with a gold border, from the frame */
void ui_draw_navy_box(int x, int y, int w, int h); /* the same on the navy stone (the item tooltip) */
void ui_fit_skills(int learned, int spells);
void ui_draw_scrollbar(int x, int y, int w, int h, int button_h, bool framed); /* the stats' and the chat's */
struct ui_rect ui_equip_rect(int n); /* where the item in place n of the equipment is drawn (game/equipment.h) */
int ui_equip_place(int x, int y);    /* the place under the point, -1 for none */
void ui_title(int x, int y, int w, const char *text);
/* a section's title bar */

/* the stats panel's rows: 0-4 attributes, 5-7 hitpoints/endurance/mana,
   8.. the skill rows shown, then Update, with titled gaps before the skills
   and the spells. */
int ui_row_top(int row);       /* the row's top inside UI_STATS */
int ui_stats_bar_h(void);      /* the skill list's scroll bar */
int ui_stats_bar_button(void); /* its arrow buttons' height */
int ui_row_at(int y);          /* the row at y inside UI_STATS, -1 between the sections */

/* is (x,y) inside panel p? */
int ui_inside(int p, int x, int y);

#endif
