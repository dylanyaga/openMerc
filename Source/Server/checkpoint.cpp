/*
 * World checkpoints (see checkpoint.h).
 *
 * Layout: <checkpoint_dir>/ckpt-YYYYMMDD-HHMMSSZ/{map,char,...}.dat plus
 * MANIFEST ("file bytes" per line, then "ticker N"). Being written:
 * <checkpoint_dir>/.tmp-<name>/. Files replaced by a restore are moved to
 * <checkpoint_dir>/replaced-<time>/ (never deleted automatically).
 */
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <dirent.h>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include "server.h"
#include "checkpoint.h"
#include "config.h"
#include "world.h"

namespace {

struct Part
{
	const char *file;       /* name inside .dat/ and the checkpoint */
	size_t bytes;
};

std::string dir = ".checkpoint";
int minutes = 15;
int keep = 4;
time_t next_due = 0;

std::thread writer;
/* one buffer for every checkpoint: after the first, the copy touches memory
   that is already there (no page faults), which keeps the pause in the game
   loop short. Only the writer reads it, and only while `writing` is set. */
std::unique_ptr<char[]> buffer;
std::atomic<bool> writing{false};

/* the seven mappings, in a fixed order */
std::vector<std::pair<const MappedRegion *, const char *>> regions()
{
	return {
		{ &world.map, "map.dat" }, { &world.chars, "char.dat" }, { &world.char_templates, "tchar.dat" },
		{ &world.items, "item.dat" }, { &world.item_templates, "titem.dat" },
		{ &world.effects, "effect.dat" }, { &world.globals, "global.dat" },
	};
}

/* the sizes every checkpoint must have (the World's mapping sizes) */
std::vector<Part> expected_parts()
{
	return {
		{ "map.dat", MAPSIZE }, { "char.dat", CHARSIZE }, { "tchar.dat", TCHARSIZE },
		{ "item.dat", ITEMSIZE }, { "titem.dat", TITEMSIZE },
		{ "effect.dat", EFFECTSIZE }, { "global.dat", sizeof(struct global) },
	};
}

bool write_all(int fd, const char *p, size_t n)
{
	while (n)
	{
		ssize_t w = write(fd, p, n);

		if (w<0 && errno==EINTR)
		{
			continue;
		}
		if (w<=0)
		{
			return(false);
		}
		p += w;
		n -= (size_t)w;
	}
	return(true);
}

bool write_file(const std::string &path, const char *p, size_t n)
{
	int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
	bool ok;

	if (fd==-1)
	{
		return(false);
	}
	ok = write_all(fd, p, n) && fsync(fd)==0;
	return(close(fd)==0 && ok);
}

bool fsync_dir(const std::string &path)
{
	int fd = open(path.c_str(), O_RDONLY | O_DIRECTORY);
	bool ok;

	if (fd==-1)
	{
		return(false);
	}
	ok = fsync(fd)==0;
	close(fd);
	return(ok);
}

void remove_tree(const std::string &path)
{
	DIR *d = opendir(path.c_str());
	struct dirent *e;

	if (d)
	{
		while ((e = readdir(d)))
		{
			if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
			{
				unlink((path + "/" + e->d_name).c_str());
			}
		}
		closedir(d);
	}
	rmdir(path.c_str());
}

/* complete checkpoints, oldest first */
std::vector<std::string> list_checkpoints()
{
	std::vector<std::string> out;
	DIR *d = opendir(dir.c_str());
	struct dirent *e;

	if (!d)
	{
		return(out);
	}
	while ((e = readdir(d)))
	{
		if (strncmp(e->d_name, "ckpt-", 5)==0)
		{
			out.push_back(e->d_name);
		}
	}
	closedir(d);
	std::sort(out.begin(), out.end());
	return(out);
}

std::string stamp(time_t t)
{
	char buf[32];
	struct tm tm;

	gmtime_r(&t, &tm);
	strftime(buf, sizeof(buf), "%Y%m%d-%H%M%SZ", &tm);
	return(buf);
}

/* background part: write the copy, fsync, rename into place, prune */
void write_checkpoint(const char *copy, std::string name, int ticker,
                      std::chrono::steady_clock::time_point began, double copy_ms)
{
	std::string tmp = dir + "/.tmp-" + name, final_dir = dir + "/" + name, manifest;
	std::vector<Part> parts = expected_parts();
	size_t off = 0;
	bool ok;

	remove_tree(tmp);           /* left over from a crash while writing */
	ok = mkdir(tmp.c_str(), 0700)==0;

	for (const Part &p : parts)
	{
		ok = ok && write_file(tmp + "/" + p.file, copy + off, p.bytes);
		manifest += std::string(p.file) + " " + std::to_string(p.bytes) + "\n";
		off += p.bytes;
	}
	manifest += "ticker " + std::to_string(ticker) + "\n";
	ok = ok && write_file(tmp + "/MANIFEST", manifest.data(), manifest.size()) && fsync_dir(tmp) &&
	     rename(tmp.c_str(), final_dir.c_str())==0 && fsync_dir(dir);

	if (!ok)
	{
		xlog("Checkpoint %s FAILED: %s", name.c_str(), strerror(errno));
		remove_tree(tmp);
	}
	else
	{
		std::vector<std::string> all = list_checkpoints();
		double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();

		for (size_t n = 0; keep>0 && all.size()>(size_t)keep && n<all.size() - (size_t)keep; n++)
		{
			remove_tree(dir + "/" + all[n]);
		}
		xlog("Checkpoint %s written (tick %d; copy %.0f ms in the game loop, %.1f s in all)",
		     name.c_str(), ticker, copy_ms, secs);
	}
	writing = false;
}

/* copy all mappings now (between ticks: one consistent instant) and start
   the writer */
bool take(void)
{
	size_t total = 0, off = 0;
	auto began = std::chrono::steady_clock::now();
	struct global *g;
	time_t now = time(NULL);

	if (writing)
	{
		return(false);
	}
	if (writer.joinable())
	{
		writer.join();
	}
	for (const Part &p : expected_parts())
	{
		total += p.bytes;
	}
	if (!buffer)
	{
		buffer.reset(new char[total]);
	}
	for (const auto &r : regions())
	{
		memcpy(buffer.get() + off, r.first->data_ptr(), r.first->bytes());
		off += r.first->bytes();
	}
	if (off!=total)
	{
		xlog("Checkpoint skipped: the World's mappings are not the expected size");
		return(false);
	}
	/* the copy is consistent: a restored world starts as cleanly shut down */
	g = (struct global *)(buffer.get() + total - sizeof(struct global));
	g->flags &= ~GF_DIRTY;

	mkdir(dir.c_str(), 0700);
	writing = true;
	int ticker = world.globals->ticker;     /* packed field: copy before passing it on */
	double copy_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();

	writer = std::thread(write_checkpoint, (const char *)buffer.get(), "ckpt-" + stamp(now) + "-t" + std::to_string(ticker),
	                     ticker, began, copy_ms);
	next_due = now + minutes * 60;
	return(true);
}

}       // namespace

void checkpoint_configure(void)
{
	int old = minutes;

	if (writing)
	{
		checkpoint_finish();    /* the writer reads dir and keep */
	}
	dir = config_get("checkpoint_dir", ".checkpoint");
	minutes = atoi(config_get("checkpoint_minutes", "15"));
	keep = atoi(config_get("checkpoint_keep", "4"));
	if (keep<1)
	{
		keep = 1;
	}
	if (minutes!=old && minutes>0)
	{
		next_due = time(NULL) + minutes * 60;
	}
}

void checkpoint_start(bool first)
{
	checkpoint_configure();
	if (minutes<=0)
	{
		xlog("Checkpoints are off (checkpoint_minutes = 0)");
		return;
	}
	xlog("Checkpoints every %d minute(s) in %s, keeping %d", minutes, dir.c_str(), keep);
	if (first)
	{
		take();     /* the clean start: a restore never goes back past it */
	}
	else
	{
		next_due = time(NULL) + minutes * 60;
	}
}

void checkpoint_poll(void)
{
	if (minutes>0 && time(NULL)>=next_due)
	{
		take();
	}
}

bool checkpoint_now(void)
{
	return(take());
}

void checkpoint_finish(void)
{
	if (writer.joinable())
	{
		writer.join();
	}
}

bool checkpoint_newest(char *name, int namesize, long *age)
{
	std::vector<std::string> all;
	struct stat st;

	dir = config_get("checkpoint_dir", ".checkpoint");
	all = list_checkpoints();
	if (all.empty() || stat((dir + "/" + all.back()).c_str(), &st))
	{
		return(false);
	}
	snprintf(name, namesize, "%s", all.back().c_str());
	*age = (long)(time(NULL) - st.st_mtime);
	return(true);
}

/* merc-server restore [list|<name>] */
int cmd_restore(const char *which, char *moved_to, int movedsize)
{
	std::vector<std::string> all;
	std::string name, src, moved;
	time_t now = time(NULL);

	config_load_quiet();
	dir = config_get("checkpoint_dir", ".checkpoint");
	all = list_checkpoints();

	if (which && strcmp(which, "list")==0)
	{
		if (all.empty())
		{
			printf("No checkpoints in %s.\n", dir.c_str());
		}
		for (const std::string &c : all)
		{
			struct stat st;

			if (stat((dir + "/" + c).c_str(), &st)==0)
			{
				printf("%s  (%ld min ago)\n", c.c_str(), (long)(now - st.st_mtime) / 60);
			}
		}
		return(0);
	}
	if (all.empty())
	{
		fprintf(stderr, "merc-server: no checkpoints in %s\n", dir.c_str());
		return(1);
	}
	name = which ? which : all.back();
	if (std::find(all.begin(), all.end(), name)==all.end())
	{
		fprintf(stderr, "merc-server: no checkpoint %s (see: merc-server restore list)\n", name.c_str());
		return(1);
	}
	src = dir + "/" + name;

	/* check it first: every file there and of the right size */
	for (const Part &p : expected_parts())
	{
		struct stat st;

		if (stat((src + "/" + p.file).c_str(), &st) || (size_t)st.st_size!=p.bytes)
		{
			fprintf(stderr, "merc-server: checkpoint %s is incomplete (%s)\n", name.c_str(), p.file);
			return(1);
		}
	}

	/* copy each file next to the live one, then swap them in; the live
	   files are moved aside, not deleted */
	moved = dir + "/replaced-" + stamp(now);
	if (mkdir(moved.c_str(), 0700))
	{
		perror(moved.c_str());
		return(1);
	}
	for (const Part &p : expected_parts())
	{
		std::string from = src + "/" + p.file, tmp = std::string(DATDIR "/") + p.file + ".restore";
		std::vector<char> buf(p.bytes);
		FILE *f = fopen(from.c_str(), "rb");
		bool ok = f && fread(buf.data(), 1, p.bytes, f)==p.bytes;
		struct stat live;

		if (f)
		{
			fclose(f);
		}
		/* a longer live file (the repo's global.dat is padded to 4 KB) keeps
		   its length: the bytes past the record are zero */
		if (stat((std::string(DATDIR "/") + p.file).c_str(), &live)==0 && (size_t)live.st_size>p.bytes)
		{
			buf.resize((size_t)live.st_size, 0);
		}
		if (!ok || !write_file(tmp, buf.data(), buf.size()))
		{
			fprintf(stderr, "merc-server: cannot copy %s: %s\n", from.c_str(), strerror(errno));
			return(1);
		}
	}
	for (const Part &p : expected_parts())
	{
		std::string live = std::string(DATDIR "/") + p.file;

		if (rename(live.c_str(), (moved + "/" + p.file).c_str()) && errno!=ENOENT)
		{
			perror(live.c_str());
			return(1);
		}
		if (rename((live + ".restore").c_str(), live.c_str()))
		{
			perror(live.c_str());
			return(1);
		}
	}
	fsync_dir(DATDIR);
	printf("Restored %s. The files it replaced are in %s.\n", name.c_str(), moved.c_str());
	if (moved_to)
	{
		snprintf(moved_to, movedsize, "%s", moved.c_str());
	}
	return(0);
}
