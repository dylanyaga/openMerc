/*
 * The client's map: the tiles around the player as the server last sent them
 * (world.map), and what each tile shows. Indexing gives a tile (`cmap &`), the
 * handle the per-tile animation works on (tile_animation.cpp). Logic only: the
 * renderer reads the tiles, it is not called from here.
 */
#ifndef OPENMERC_CLIENT_MAP_H
#define OPENMERC_CLIENT_MAP_H

#include "core/common.h" /* struct cmap */

class ClientMap {
  public:
    ClientMap &operator=(struct cmap *tiles_) /* the storage (eng_init_map); tests point it at their own */
    {
        tiles = tiles_;
        return *this;
    }
    struct cmap &operator[](int n) const
    {
        return tiles[n];
    }
    explicit operator bool() const
    {
        return tiles != nullptr;
    }
    struct cmap *data() const
    {
        return tiles;
    }

    void tick(void); /* one server tick: every tile's sprites and animation step */

  private:
    struct cmap *tiles = nullptr;
};

/* the sprite of a tile's item / character for this tick; they step the tile's animation (status, idle_ani, offsets) */
int animate_item(struct cmap &t);
int animate_char(struct cmap &t);

#endif
