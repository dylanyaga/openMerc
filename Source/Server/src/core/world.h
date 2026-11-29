/*
 * The world: seven arrays of records in memory.
 *
 * Records<T> owns one array of T; World owns all seven. The storage
 * (storage.h) fills them at start-up from world.db and saves them back;
 * the game only ever works on these arrays.
 *
 * The game code reaches the records through the one global `world`:
 * game().world.chars[cn], game().world.char_templates[n], game().world.items[in],
 * game().world.item_templates[n], game().world.map[m], game().world.effects[n] and
 * globals()->x.
 *
 * The records keep the original i386 layout (data.h): the database's
 * field tables (record_fields.cpp) and import-dat (the old .dat files)
 * rely on it.
 */
#ifndef OPENMERC_WORLD_H
#define OPENMERC_WORLD_H

#include <cstddef>

#include "core/gendefs.h" /* data.h needs its sizes */
#include "core/data.h"

/* untyped core of Records (world.cpp) */
class RecordRegion {
  public:
    RecordRegion() = default;
    ~RecordRegion()
    {
        release();
    }
    RecordRegion(const RecordRegion &) = delete;
    RecordRegion &operator=(const RecordRegion &) = delete;

    /* <bytes> of zeros, or copies of <fill> (<record> bytes) if given;
	   false (logged) if there is no memory */
    bool allocate(size_t bytes, size_t record, const void *fill);
    void release();

    bool is_open() const
    {
        return base_ != nullptr;
    }
    const void *data_ptr() const
    {
        return base_;
    }
    void *data_ptr()
    {
        return base_;
    }
    size_t bytes() const
    {
        return bytes_;
    }

  protected:
    void *base_ = nullptr;
    size_t bytes_ = 0;
};

template <typename T> class Records : public RecordRegion {
  public:
    /* <count> records of T */
    bool allocate(size_t count, const T *fill = nullptr)
    {
        return RecordRegion::allocate(count * sizeof(T), sizeof(T), fill);
    }

    T *data() const
    {
        return static_cast<T *>(base_);
    }
    size_t count() const
    {
        return bytes_ / sizeof(T);
    }
    T &operator[](size_t n) const
    {
        return data()[n];
    }
    /* the first record: for the one-record table (globals()->ticker) */
    T *operator->() const
    {
        return data();
    }
};

class World {
  public:
    Records<struct map> map;
    Records<struct character> chars;
    Records<struct character> char_templates;
    Records<struct item> items;
    Records<struct item> item_templates;
    Records<struct effect> effects;
    Records<struct global> globals;

    /* an empty world: everything zero, the map plain ground (as the
	   original made a new one); false (logged) if there is no memory */
    bool create();
    void close(); /* frees all seven */
    bool is_open() const
    {
        return globals.is_open();
    }

    /* the seven arrays as raw files <dir>/{map,char,tchar,item,titem,
	   effect,global}.dat (the original .dat layout): write_image is what
	   the golden test hashes; read_image reads an old world's .dat files
	   (import-dat; a longer file is fine, the repo's global.dat was padded
	   to 4 KB). false (logged) on failure */
    bool write_image(const char *dir) const;
    bool read_image(const char *dir);
};

/* the world's records are game().world (app/game.h; Game owns the World).
   Game code reaches records through the entity handles (core/entity/) and
   the globals record as globals()->x; both are defined in app/game.h,
   which core/server.h includes. game_world() is for the entity headers,
   which can't see Game (it is the_game.world: no reference to load). */
inline World &game_world(void);
inline struct global *globals(void);

#endif
