/*
 * The world's data files (see world.h). Replaces load()/update()/unload()
 * of the original svr_disk.c; same files, sizes, fill records and log lines.
 */
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "server.h"
#include "world.h"

World world;

/* appends copies of <fill> (or zero records) until the file is at least
   <bytes> long, like the original extend(): whole records from the current
   end, so a file that isn't a multiple of the record size ends up longer */
static bool extend(int fd, size_t bytes, size_t record, const void *fill)
{
	off_t length = lseek(fd, 0, SEEK_END);
	void *zeros = nullptr;

	if (length<0)
	{
		return(false);
	}
	if ((size_t)length>=bytes)
	{
		return(true);
	}
	xlog("Current size = %ldK, extending to %ldK", (long)length / 1024, (long)bytes / 1024);
	if (!fill)
	{
		fill = zeros = calloc(1, record);
		if (!zeros)
		{
			return(false);
		}
	}
	for (; (size_t)length<bytes; length += record)
	{
		xwrite(fd, fill, record);
	}
	free(zeros);
	return(true);
}

bool MappedRegion::map(const char *path, size_t bytes, size_t record, const void *fill, Create create)
{
	struct stat st;
	void *p;
	int fd;

	unmap();
	path_ = path;

	fd = open(path, O_RDWR);
	if (fd==-1 && create==Create::yes)
	{
		fd = open(path, O_RDWR | O_CREAT, 0600);
	}
	if (fd==-1)
	{
		if (create==Create::yes)
		{
			xlog("ERROR: cannot open %s: %s", path, strerror(errno));
		}
		else
		{
			fprintf(stderr, "merc-server: %s: %s\n", path, strerror(errno));
		}
		return(false);
	}

	if (create==Create::yes)
	{
		if (!extend(fd, bytes, record, fill))
		{
			xlog("ERROR: cannot extend %s", path);
			close(fd);
			return(false);
		}
	}
	else if (fstat(fd, &st) || (size_t)st.st_size<bytes)
	{
		fprintf(stderr, "merc-server: %s is too small (%lld bytes, need %zu)\n",
		        path, (long long)st.st_size, bytes);
		close(fd);
		return(false);
	}

	p = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	close(fd);
	if (p==MAP_FAILED)
	{
		if (create==Create::yes)
		{
			xlog("ERROR: mmap(%s) %s", path, strerror(errno));
		}
		else
		{
			fprintf(stderr, "merc-server: cannot map %s: %s\n", path, strerror(errno));
		}
		return(false);
	}
	base_ = p;
	bytes_ = bytes;
	return(true);
}

bool MappedRegion::sync(bool wait) const
{
	if (base_ && msync(base_, bytes_, wait ? MS_SYNC : MS_ASYNC))
	{
		xlog("ERROR: msync(%s) %s", path_, strerror(errno));
		return(false);
	}
	return(true);
}

void MappedRegion::unmap()
{
	if (base_ && munmap(base_, bytes_))
	{
		xlog("ERROR: munmap(%s) %s", path_, strerror(errno));
	}
	base_ = nullptr;
	bytes_ = 0;
}

/* the original load()'s messages, then the mapping */
template<typename T>
static bool open_file(MappedFile<T> &f, const char *label, const char *what, const char *path,
                      size_t count, const T *fill = nullptr)
{
	if (count==1)
	{
		xlog("Loading %s: Item size=%zu, file size=%zub", label, sizeof(T), sizeof(T) * count);
	}
	else
	{
		xlog("Loading %s: Item size=%zu, file size=%zuK", label, sizeof(T), (sizeof(T) * count) >> 10);
	}
	if (access(path, F_OK))
	{
		xlog("Building %s", what);
	}
	return(f.map(path, count, fill));
}

bool World::open()
{
	struct map ground;

	memset(&ground, 0, sizeof(ground));
	ground.sprite = SPR_GROUND1;   /* a new map is plain ground */

	if (!open_file(map, "MAP", "map", DATDIR "/map.dat", (size_t)MAPX * MAPY, &ground) ||
	    !open_file(chars, "CHAR", "characters", DATDIR "/char.dat", MAXCHARS) ||
	    !open_file(char_templates, "TCHAR", "tcharacters", DATDIR "/tchar.dat", MAXTCHARS) ||
	    !open_file(items, "ITEM", "items", DATDIR "/item.dat", MAXITEM) ||
	    !open_file(item_templates, "TITEM", "titems", DATDIR "/titem.dat", MAXTITEM) ||
	    !open_file(effects, "EFFECT", "effects", DATDIR "/effect.dat", MAXEFFECT) ||
	    !open_file(globals, "GLOBS", "globals", DATDIR "/global.dat", 1))
	{
		close();
		return(false);
	}

	return(true);
}

void World::sync(bool wait)
{
	xlog(wait ? "Flushing cache (sync)" : "SYNC");
	map.sync(wait);
	chars.sync(wait);
	items.sync(wait);
	char_templates.sync(wait);
	item_templates.sync(wait);
	effects.sync(wait);
	globals.sync(wait);
}

void World::close()
{
	if (globals.is_mapped())
	{
		xlog("Unloading data files");
	}
	map.unmap();
	chars.unmap();
	items.unmap();
	char_templates.unmap();
	item_templates.unmap();
	effects.unmap();
	globals.unmap();
}

bool World::write_image(const char *dir) const
{
	const struct { const MappedRegion *r; const char *name; } parts[] = {
		{ &map, "map.dat" }, { &chars, "char.dat" }, { &char_templates, "tchar.dat" }, { &items, "item.dat" },
		{ &item_templates, "titem.dat" }, { &effects, "effect.dat" }, { &globals, "global.dat" },
	};

	if (mkdir(dir, 0755) && errno!=EEXIST)
	{
		xlog("ERROR: world image: mkdir %s: %s", dir, strerror(errno));
		return(false);
	}
	for (const auto &p : parts)
	{
		std::string path = std::string(dir) + "/" + p.name;
		FILE *f = fopen(path.c_str(), "wb");
		bool ok = f && fwrite(p.r->data_ptr(), 1, p.r->bytes(), f)==p.r->bytes();

		if (f && fclose(f))
		{
			ok = false;
		}
		if (!ok)
		{
			xlog("ERROR: world image: cannot write %s: %s", path.c_str(), strerror(errno));
			return(false);
		}
	}
	return(true);
}
