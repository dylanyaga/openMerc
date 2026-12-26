/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The map on screen: the camera, scrolling and zooming, drawing the tiles as the game does (or the overview
   when zoomed far out), the flag overlay and the tile under the cursor. */
#ifndef STUDIO_MAP_VIEW_H
#define STUDIO_MAP_VIEW_H

#include <SDL3/SDL.h>
#include <cstdint>
#include <map>
#include <set>
#include <vector>
#include "gfx/sprite_store.h"
#include "view/overview.h"
#include "view/pick.h"
#include "view/projection.h"
#include "world/light.h"
#include "world/item_family.h"
#include "world/map_data.h"

struct ViewOptions {
    bool grid = false;
    uint32_t flag_mask = 0; /* the map flag bits tinted, each in its own colour */
    bool zone_overlay = false;
    bool hide_walls = false; /* walls and trees are drawn as their low sprite */
    bool show_floors = true;
    bool show_fsprites = true;      /* the tiles' fsprites (walls, trees, objects) */
    bool show_decor = true;         /* the decorations over them (a shield on a wall) */
    bool show_items = true;         /* the placed items' sprites */
    bool show_npcs = true;          /* the character templates that stand on the map */
    bool transparent_walls = false; /* walls drawn see-through instead of hidden */
    bool light_radius = false;      /* the light the placed items give each tile (sight-based, as the server) */
    bool area_names = false;
    bool force_overview = false;
};

class MapView {
  public:
    MapView(const MapData &m, SpriteStore &s, Overview &o) : map(m), store(s), overview(o)
    {}

    ViewOptions options;
    Camera camera;
    int hover_x = -1,
        hover_y = -1; /* the tile under the cursor, -1 when none (the object's tile when it points at one) */
    /* what a click can land on in the active workflow (found top-down: NPC, item, decoration, fsprite, floor), and what it did land
       on this frame; no target at all: just a pointer (areas, a drag in progress) */
    Targets targets = {false, false, false, true};
    Found found = Found::None;
    int item_family = -1;             /* only the placed items of this ItemFamily can be found (-1: any) */
    int cursor_x = -1, cursor_y = -1; /* the tile the cursor is really on (hover_x/y can be an object's tile) */
    bool snap_to_object =
            true; /* the hover tile becomes the highlighted sprite's tile (else only the highlight moves) */
    bool hover_object = false;          /* the cursor is on a sprite: an NPC, an item, a decoration or an fsprite */
    SDL_FRect hover_box = {0, 0, 0, 0}; /* that sprite's place on the screen */
    int hover_sprite = 0;               /* ... and its number: drawn again as a white mask, as the game does */
    ~MapView();
    /* its picture is another one or gone: the shape it is lightened with is made anew */
    void forget_sprite(int nr);
    int selected_x = -1, selected_y = -1;
    bool select_on_click = true; /* a click selects the tile (off while a paint tool uses the click) */
    bool grabbing = false;       /* the map is being dragged (the click is not a paint) */
    /* a rectangle drag (Region Select, Rect Fill) is in progress: when the cursor leaves the map into the panels the
       drag stays alive, the map scrolls slowly toward the cursor and the hover tile is the nearest tile on the map */
    bool edge_drag = false;
    bool edge_scrolling = false; /* ... and it is outside the map now (set by update) */

    /* a rectangle of tiles drawn as an outline over the map (the brush, a dragged rectangle) */
    struct Marker {
        int x0, y0, x1, y1;
        Uint8 r, g, b;
    };
    std::vector<Marker> markers;
    /* sprites drawn half-transparent where something being dragged or placed would land, each standing on its tile, its
       picture moved right and down from there */
    struct Ghost {
        int x, y, sprite;
        int right = 0, down = 0;
    };
    std::vector<Ghost> ghosts;
    const std::set<int> *selected_tiles = nullptr; /* tile indices (y * MAP_SIZE + x) drawn as selected */

    /* the camera on tile (x, y) */
    void centre_on(int x, int y);
    /* input for this frame; area is the part of the window the map fills; mouse_free: no window over the cursor */
    void update(SDL_FRect area, bool mouse_free, float dt);
    void draw(SDL_Renderer *r, SDL_FRect area);
    /* the area names, as ImGui text under the windows: call between NewFrame and Render */
    void draw_area_names(SDL_FRect area);
    /* short texts standing over tiles (a pentagram's number and level), drawn like the area names */
    struct Tag {
        int x, y;
        std::string text;
        Uint8 r, g, b;
    };
    std::vector<Tag> tags;
    void draw_tags(SDL_FRect area);

    /* arrows from one tile to another (a portal to where it leads) and rings round a tile (the place it leads to),
       drawn like the tags; `thick` for the one chosen */
    struct Wire {
        int x0, y0, x1, y1;
        Uint8 r, g, b;
        bool thick;
    };
    struct Ring {
        int x, y;
        Uint8 r, g, b;
    };
    std::vector<Wire> wires;
    std::vector<Ring> rings;
    void draw_wires(SDL_FRect area);
    /* the named areas: the one chosen (by clicking its name or in the Area panel) gets a box and eight handles;
       area_override is its shape while a handle is being dragged */
    int selected_area = -1;
    const Area *area_override = nullptr;
    int active_handle = -1; /* the handle being dragged, or -1 */
    const Area *edited_area() const;
    /* the area whose name is drawn under (x, y), or -1 (as of the last draw_area_names) */
    int area_label_at(float x, float y) const;
    /* the handle (0..7) under (x, y), or -1; area_handle_sx/sy: which edges it moves, -1 first, +1 second, 0 none */
    int area_handle_at(float x, float y) const;
    static int area_handle_sx(int handle);
    static int area_handle_sy(int handle);
    /* the zoom steps: 1/16 ... 4 */
    void zoom_by(int steps, Vec cursor, Vec area_middle);
    /* the overview as a texture (nullptr until it is done), for the minimap */
    SDL_Texture *overview_picture() const
    {
        return overview_texture;
    }
    bool showing_overview() const;

  private:
    /* where sprite `s` standing on tile (x, y) lies on the screen, moved (right, down) pixels of the picture; mid = the
       middle of the view */
    SDL_FRect sprite_box(const Sprite &s, int x, int y, Vec mid, int right = 0, int down = 0) const;
    struct AreaLabel {
        float x, y, w, h;
        int index;
    };
    std::vector<AreaLabel> area_labels;
    float area_handle_pos[8][2] = {};
    bool area_handles_valid = false;
    const MapData &map;
    SpriteStore &store;
    Overview &overview;
    SDL_Texture *overview_texture = nullptr;
    LightMap light;
    std::map<int, SDL_Texture *> masks; /* a sprite's shape in white, by sprite number (the hover highlight) */
    bool dragging = false;
    uint64_t uploaded_version = 0;

    bool decor_shown(const Tile &t) const;
    bool find_sprite_under(Found kind, Vec mouse, Vec mid);
    /* the tiles from (x0, y0) to (x1, y1), both ends in it; none when x1 < x0 or y1 < y0 */
    struct TileRange {
        int x0, y0, x1, y1;
    };
    /* the tiles whose sprites can reach the area */
    TileRange tiles_reaching(SDL_FRect area, Vec mid) const;
    struct Painter; /* lays the sprites of the tiles on the screen, in the game's order */
    void draw_tiles(SDL_Renderer *r, SDL_FRect area);
    void draw_light(SDL_Renderer *r, Vec mid, const TileRange &in);
    /* what lies over the tiles: their flags and zones, the selected ones, the grid */
    void draw_tints(SDL_Renderer *r, Vec mid, const TileRange &in) const;
    void draw_selected(SDL_Renderer *r, Vec mid, const TileRange &in) const;
    void draw_grid(SDL_Renderer *r, Vec mid, const TileRange &in) const;
    void draw_overview(SDL_Renderer *r, SDL_FRect area);
    void draw_marks(SDL_Renderer *r, SDL_FRect area);
    void draw_ghosts(SDL_Renderer *r, SDL_FRect area);
};

#endif
