/* The map on screen: the camera, scrolling and zooming, drawing the tiles as the game does (or the overview
   when zoomed far out), the flag overlay and the tile under the cursor. */
#ifndef STUDIO_MAP_VIEW_H
#define STUDIO_MAP_VIEW_H

#include <SDL3/SDL.h>
#include <vector>
#include "gfx/sprite_store.h"
#include "view/overview.h"
#include "view/projection.h"
#include "world/map_data.h"

struct ViewOptions {
    bool grid = false;
    bool overlay = false;
    int overlay_bit = 0; /* the flag bit tinted (MOVEBLOCK) */
    bool zone_overlay = false;
    bool force_overview = false;
};

class MapView {
  public:
    MapView(const MapData &m, SpriteStore &s, Overview &o) : map(m), store(s), overview(o)
    {}

    ViewOptions options;
    Camera camera;
    int hover_x = -1, hover_y = -1; /* the tile under the cursor, -1 when none */
    int selected_x = -1, selected_y = -1;
    bool select_on_click = true; /* a click selects the tile (off while a paint tool uses the click) */
    bool grabbing = false;       /* the map is being dragged (the click is not a paint) */

    /* a rectangle of tiles drawn as an outline over the map (the brush, a dragged rectangle) */
    struct Marker {
        int x0, y0, x1, y1;
        Uint8 r, g, b;
    };
    std::vector<Marker> markers;

    /* the camera on tile (x, y) */
    void centre_on(int x, int y);
    /* input for this frame; area is the part of the window the map fills; mouse_free: no window over the cursor */
    void update(SDL_FRect area, bool mouse_free, float dt);
    void draw(SDL_Renderer *r, SDL_FRect area);
    /* the zoom steps: 1/16 ... 4 */
    void zoom_by(int steps, Vec cursor, Vec area_middle);
    bool showing_overview() const;

  private:
    const MapData &map;
    SpriteStore &store;
    Overview &overview;
    SDL_Texture *overview_texture = nullptr;
    bool dragging = false;
    uint64_t uploaded_version = 0;

    void draw_tiles(SDL_Renderer *r, SDL_FRect area);
    void draw_overview(SDL_Renderer *r, SDL_FRect area);
    void draw_marks(SDL_Renderer *r, SDL_FRect area);
};

#endif
