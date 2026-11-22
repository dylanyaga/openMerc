/*
 * Unit test helpers (make test). Include this first: it pulls in the
 * standard headers before server.h (gendefs.h defines min/max macros).
 */
#ifndef OPENMERC_TESTUTIL_H
#define OPENMERC_TESTUTIL_H

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "doctest.h"

namespace fs = std::filesystem;

/* the game records are packed: doctest's CHECK binds a reference to its left
   side, which a packed field can't give, so checks copy them first: v(world.chars[n].x) */
template<typename T>
T v(T x)
{
	return(x);
}

/* the Source/Server directory (the .dat snapshot, badnames.txt, ...) */
fs::path source_dir(void);

/* a fresh directory under $TMPDIR, removed with everything in it */
struct TempDir
{
	fs::path path;

	TempDir();
	~TempDir();
	TempDir(const TempDir &) = delete;
	TempDir &operator=(const TempDir &) = delete;
};

/* chdir for the lifetime of the object */
struct Cwd
{
	fs::path old;

	explicit Cwd(const fs::path &p);
	~Cwd();
};

/* a copy of the repo's world in <dir> (.dat, .save, .tmp, badnames/words) */
void copy_world(const fs::path &dir);

/* a private copy of the world, current directory, mapped (World::open);
   closed and deleted afterwards */
struct OpenWorld
{
	TempDir dir;
	Cwd cwd;

	OpenWorld();
	~OpenWorld();
};

/* what f() wrote to stdout / stderr */
std::string capture_stdout(const std::function<void()> &f);
std::string capture_stderr(const std::function<void()> &f);

/* run merc-server's command line in-process; returns the exit status */
int run_cli(const std::vector<std::string> &args, std::string *out = nullptr, std::string *err = nullptr);

/* contents of a file */
std::string read_file(const fs::path &p);
void write_file(const fs::path &p, const std::string &text);

#endif
