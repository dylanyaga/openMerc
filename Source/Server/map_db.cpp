/*
 * The map in world.db (map_db.h).
 */
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "db.h"
#include "map_db.h"
#include "record_db.h"
#include "server.h"

namespace {

struct MapField
{
	const char *column;
	size_t offset;
	Elem elem;
};

#define MF(f) #f, offsetof(struct map, f)

/* every field of struct map, in record order */
const MapField fields[] = {
	{ MF(sprite), Elem::u16 },
	{ MF(fsprite), Elem::u16 },
	{ MF(ch), Elem::u32 },
	{ MF(to_ch), Elem::u32 },
	{ MF(it), Elem::u32 },
	{ MF(dlight), Elem::u16 },
	{ MF(light), Elem::i16 },
	{ MF(flags), Elem::u64 },
};

#undef MF

const int NFIELDS = (int)(sizeof(fields) / sizeof(fields[0]));
const int CHUNKS_X = MAPX / MAP_CHUNK, CHUNKS_Y = MAPY / MAP_CHUNK;
const size_t ROW_BYTES = MAP_CHUNK * sizeof(struct map);     /* one chunk row of tiles */

static_assert(MAPX % MAP_CHUNK==0 && MAPY % MAP_CHUNK==0, "the map must be whole chunks");

std::vector<unsigned char> &copy(void)
{
	static std::vector<unsigned char> c(MAPSIZE);
	return(c);
}

std::vector<int> &pending(void)
{
	static std::vector<int> p;      /* chunk numbers written, not committed */
	return(p);
}

const unsigned char *map_bytes(void)
{
	return((const unsigned char *)world.map.data());
}

/* the byte offset of chunk row r (0..31) of chunk (cx, cy) */
size_t row_offset(int cx, int cy, int r)
{
	return(((size_t)(cy * MAP_CHUNK + r) * MAPX + (size_t)cx * MAP_CHUNK) * sizeof(struct map));
}

bool chunk_is_zero(const unsigned char *base, int cx, int cy)
{
	for (int r = 0; r<MAP_CHUNK; r++)
	{
		const unsigned char *p = base + row_offset(cx, cy, r);

		for (size_t i = 0; i<ROW_BYTES; i++)
		{
			if (p[i])
			{
				return(false);
			}
		}
	}
	return(true);
}

bool chunk_changed(int cx, int cy)
{
	for (int r = 0; r<MAP_CHUNK; r++)
	{
		size_t o = row_offset(cx, cy, r);

		if (memcmp(map_bytes() + o, copy().data() + o, ROW_BYTES))
		{
			return(true);
		}
	}
	return(false);
}

void remember_chunk(int cx, int cy)
{
	for (int r = 0; r<MAP_CHUNK; r++)
	{
		size_t o = row_offset(cx, cy, r);

		memcpy(copy().data() + o, map_bytes() + o, ROW_BYTES);
	}
}

/* the column of one field: the chunk's values, x first, little-endian */
std::vector<unsigned char> column(int cx, int cy, const MapField &f)
{
	size_t es = elem_size(f.elem);
	std::vector<unsigned char> out(MAP_CHUNK * MAP_CHUNK * es);
	unsigned char *o = out.data();

	for (int r = 0; r<MAP_CHUNK; r++)
	{
		const unsigned char *tile = map_bytes() + row_offset(cx, cy, r);

		for (int x = 0; x<MAP_CHUNK; x++, tile += sizeof(struct map), o += es)
		{
			memcpy(o, tile + f.offset, es);    /* x86: the record is little-endian already */
		}
	}
	return(out);
}

class Writer
{
public:
	explicit Writer(Db &db)
		: del_(db, "DELETE FROM map_chunks WHERE cx=? AND cy=?"),
		  ins_(db, "INSERT INTO map_chunks (cx, cy, sprite, fsprite, ch, to_ch, it, dlight, light, flags) "
		           "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?) ON CONFLICT(cx, cy) DO UPDATE SET "
		           "sprite=excluded.sprite, fsprite=excluded.fsprite, ch=excluded.ch, to_ch=excluded.to_ch, "
		           "it=excluded.it, dlight=excluded.dlight, light=excluded.light, flags=excluded.flags")
	{
	}

	bool write(int cx, int cy)
	{
		if (chunk_is_zero(map_bytes(), cx, cy))
		{
			del_.reset();
			return(del_.bind(1, (int64_t)cx).bind(2, (int64_t)cy).run());
		}
		ins_.reset();
		ins_.bind(1, (int64_t)cx).bind(2, (int64_t)cy);
		for (int i = 0; i<NFIELDS; i++)
		{
			std::vector<unsigned char> c = column(cx, cy, fields[i]);

			ins_.bind_blob(3 + i, c.data(), c.size());
		}
		return(ins_.run());
	}

private:
	Stmt del_, ins_;
};

} // namespace

bool map_db_save_all(Db &db)
{
	if (!db.exec("DELETE FROM map_chunks"))
	{
		return(false);
	}
	Writer w(db);
	for (int cy = 0; cy<CHUNKS_Y; cy++)
	{
		for (int cx = 0; cx<CHUNKS_X; cx++)
		{
			if (!chunk_is_zero(map_bytes(), cx, cy) && !w.write(cx, cy))
			{
				return(false);
			}
		}
	}
	memcpy(copy().data(), map_bytes(), MAPSIZE);
	pending().clear();
	return(true);
}

bool map_db_load_all(Db &db, size_t *chunks)
{
	unsigned char *base = (unsigned char *)world.map.data();
	size_t n = 0;

	{
		Stmt c(db, "SELECT count(*) FROM map_chunks");

		if (!c.step() || c.int64(0)==0)
		{
			return(false);
		}
	}
	Stmt st(db, "SELECT cx, cy, sprite, fsprite, ch, to_ch, it, dlight, light, flags FROM map_chunks");
	memset(base, 0, MAPSIZE);
	while (st.step())
	{
		int cx = st.integer(0), cy = st.integer(1);

		if (cx<0 || cx>=CHUNKS_X || cy<0 || cy>=CHUNKS_Y)
		{
			xlog("ERROR: database %s: map chunk %d,%d out of range", db.path().c_str(), cx, cy);
			return(false);
		}
		for (int i = 0; i<NFIELDS; i++)
		{
			size_t es = elem_size(fields[i].elem);
			const unsigned char *v = (const unsigned char *)st.blob(2 + i);

			if (st.bytes(2 + i)!=MAP_CHUNK * MAP_CHUNK * es)
			{
				xlog("ERROR: database %s: map chunk %d,%d column %s: %zu bytes, expected %zu", db.path().c_str(),
				     cx, cy, fields[i].column, st.bytes(2 + i), MAP_CHUNK * MAP_CHUNK * es);
				return(false);
			}
			for (int r = 0; r<MAP_CHUNK; r++)
			{
				unsigned char *tile = base + row_offset(cx, cy, r);

				for (int x = 0; x<MAP_CHUNK; x++, tile += sizeof(struct map), v += es)
				{
					memcpy(tile + fields[i].offset, v, es);
				}
			}
		}
		n++;
	}
	if (st.failed())
	{
		return(false);
	}
	memcpy(copy().data(), base, MAPSIZE);
	pending().clear();
	if (chunks)
	{
		*chunks = n;
	}
	return(true);
}

bool map_db_save_changed(Db &db, size_t *written)
{
	Writer w(db);
	size_t n = 0;

	pending().clear();
	for (int cy = 0; cy<CHUNKS_Y; cy++)
	{
		for (int cx = 0; cx<CHUNKS_X; cx++)
		{
			if (!chunk_changed(cx, cy))
			{
				continue;
			}
			if (!w.write(cx, cy))
			{
				pending().clear();
				return(false);
			}
			pending().push_back(cy * CHUNKS_X + cx);
			n++;
		}
	}
	if (written)
	{
		*written = n;
	}
	return(true);
}

/* the map doesn't change between save_changed and the commit (both run
   between ticks), so the copy is taken from the map itself */
void map_db_committed(void)
{
	for (int k : pending())
	{
		remember_chunk(k % CHUNKS_X, k / CHUNKS_X);
	}
	pending().clear();
}

void map_db_rolled_back(void)
{
	pending().clear();
}
