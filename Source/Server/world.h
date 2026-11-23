/*
 * The world: the seven data files in .dat/, memory-mapped.
 *
 * MappedFile<T> owns one shared mapping of an array of T records; World
 * owns all seven. The game state *is* these mappings (MAP_SHARED), so a
 * change is in the file as soon as it is made; sync() only asks the kernel
 * to write it out.
 *
 * The game code reaches the records through the one global `world`:
 * world.chars[cn], world.char_templates[n], world.items[in],
 * world.item_templates[n], world.map[m], world.effects[n] and
 * world.globals-> (S9 replaced the old pointers ch, ch_temp, it, it_temp,
 * map, fx and globs; data.h keeps them for the C tools only).
 */
#ifndef OPENMERC_WORLD_H
#define OPENMERC_WORLD_H

#include <cstddef>

#include "data.h"

/* untyped core of MappedFile (world.cpp) */
class MappedRegion
{
public:
	enum class Create { yes, no };

	MappedRegion() = default;
	~MappedRegion() { unmap(); }
	MappedRegion(const MappedRegion &) = delete;
	MappedRegion &operator=(const MappedRegion &) = delete;

	/* maps the first <bytes> of <path>, read-write and shared. With
	   Create::yes a missing file is created and a short one extended by
	   appending copies of <fill> (<record> bytes; nullptr = zeros), as the
	   original server did. With Create::no the file must exist and be
	   big enough. Logs errors (to the server log with Create::yes, else
	   stderr). */
	bool map(const char *path, size_t bytes, size_t record, const void *fill, Create create);
	bool sync(bool wait) const;     /* msync: MS_SYNC if wait, else MS_ASYNC */
	void unmap();

	bool is_mapped() const { return(base_!=nullptr); }
	const void *data_ptr() const { return(base_); }
	size_t bytes() const { return(bytes_); }
	const char *path() const { return(path_); }

protected:
	void *base_ = nullptr;
	size_t bytes_ = 0;
	const char *path_ = "";
};

template<typename T>
class MappedFile : public MappedRegion
{
public:
	/* <count> records of T */
	bool map(const char *path, size_t count, const T *fill = nullptr, Create create = Create::yes)
	{
		return(MappedRegion::map(path, count * sizeof(T), sizeof(T), fill, create));
	}

	T *data() const { return(static_cast<T *>(base_)); }
	size_t count() const { return(bytes_ / sizeof(T)); }
	T &operator[](size_t n) const { return(data()[n]); }
	/* the first record: for one-record files (global.dat: world.globals->ticker) */
	T *operator->() const { return(data()); }
};

class World
{
public:
	MappedFile<struct map>       map;
	MappedFile<struct character> chars;
	MappedFile<struct character> char_templates;
	MappedFile<struct item>      items;
	MappedFile<struct item>      item_templates;
	MappedFile<struct effect>    effects;
	MappedFile<struct global>    globals;

	/* maps all seven files (creating or extending them if needed);
	   false on failure */
	bool open();
	void sync(bool wait);           /* all files; logged */
	void close();                   /* unmaps all seven */
	/* the seven arrays as raw files <dir>/{map,char,tchar,item,titem,
	   effect,global}.dat (the on-disk layout): what the golden test
	   hashes; false (logged) on failure */
	bool write_image(const char *dir) const;
};

extern World world;

#endif
