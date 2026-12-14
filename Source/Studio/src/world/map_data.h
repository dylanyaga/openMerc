/* The world's map as the editor holds it: loaded from the server's content files
   (Server/content: the map, items and zones folders). */
#ifndef STUDIO_MAP_DATA_H
#define STUDIO_MAP_DATA_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

constexpr int MAP_SIZE = 1024; /* tiles per side (MAPX, MAPY) */
constexpr int CHUNK = 32;      /* tiles per chunk side */

struct Tile {
    uint16_t sprite = 0;  /* floor */
    uint16_t fsprite = 0; /* foreground object */
    uint16_t zone = 0;    /* weather zone, 0 = none */
    uint32_t flags = 0;   /* bits 0-31 */
};

struct PlacedItem {
    int x = 0, y = 0;
    int number = 0; /* the file's number */
    int sprite = 0; /* sprite[0] */
    std::string name;
    int next = -1; /* the next item on the same tile */
};

struct MapData {
    std::vector<Tile> tiles;       /* MAP_SIZE * MAP_SIZE, index x + y * MAP_SIZE */
    std::vector<PlacedItem> items; /* every placed item */
    std::vector<int> first_item;   /* per tile: index into items, -1 = none */
    std::map<int, std::string> zones;
    int chunk_files = 0;
    double load_seconds = 0;

    MapData() : tiles((size_t)MAP_SIZE * MAP_SIZE), first_item((size_t)MAP_SIZE * MAP_SIZE, -1)
    {}

    static bool inside(int x, int y)
    {
        return x >= 0 && y >= 0 && x < MAP_SIZE && y < MAP_SIZE;
    }
    const Tile &at(int x, int y) const
    {
        return tiles[(size_t)x + (size_t)y * MAP_SIZE];
    }
    int item_at(int x, int y) const
    {
        return first_item[(size_t)x + (size_t)y * MAP_SIZE];
    }

    /* reads <dir>/map, items and zones; false with a message naming the file */
    bool load(const std::string &dir, std::string &err);
};

/* the sprites the map uses as floor and as object, the most used first */
struct SpriteUse {
    int sprite;
    int count;
};
void sprite_usage(const MapData &map, std::vector<SpriteUse> &floors, std::vector<SpriteUse> &objects);

#endif
