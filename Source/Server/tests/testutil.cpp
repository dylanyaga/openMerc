/*
 * Unit test helpers and the test runner's main().
 */
#define DOCTEST_CONFIG_IMPLEMENT
#include "testutil.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <unistd.h>

#include "server.h"
#include "cli.h"
#include "logfile.h"
#include "world.h"

fs::path source_dir(void)
{
	return(MERC_SOURCE_DIR);
}

TempDir::TempDir()
{
	const char *base = getenv("TMPDIR");
	std::string tmpl = std::string(base && *base ? base : "/tmp") + "/merc-test-XXXXXX";
	std::vector<char> buf(tmpl.begin(), tmpl.end());

	buf.push_back(0);
	if (!mkdtemp(buf.data()))
	{
		perror("mkdtemp");      /* also used outside test cases: no REQUIRE */
		abort();
	}
	path = buf.data();
}

TempDir::~TempDir()
{
	std::error_code ec;

	fs::remove_all(path, ec);
}

Cwd::Cwd(const fs::path &p)
{
	old = fs::current_path();
	fs::current_path(p);
}

Cwd::~Cwd()
{
	std::error_code ec;

	fs::current_path(old, ec);
}

void copy_world(const fs::path &dir)
{
	fs::path src = source_dir();

	for (const char *d : { ".dat", ".save", ".tmp" })
	{
		fs::create_directories(dir / d);
	}
	for (const auto &e : fs::directory_iterator(src / ".dat"))
	{
		if (e.path().extension()==".dat")
		{
			fs::copy_file(e.path(), dir / ".dat" / e.path().filename());
		}
	}
	for (const char *f : { "badnames.txt", "badwords.txt" })
	{
		fs::copy_file(src / f, dir / f);
	}
}

OpenWorld::OpenWorld() : cwd((copy_world(dir.path), dir.path))
{
	REQUIRE(world.open());
}

OpenWorld::~OpenWorld()
{
	world.close();
}

static std::string capture_fd(int fd, FILE *stream, const std::function<void()> &f)
{
	char name[] = "/tmp/merc-test-out-XXXXXX";
	int tmp = mkstemp(name), saved;
	std::string text;

	if (tmp==-1)
	{
		perror("mkstemp");
		abort();
	}
	fflush(stream);
	saved = dup(fd);
	dup2(tmp, fd);
	f();
	fflush(stream);
	dup2(saved, fd);
	close(saved);
	text = read_file(name);
	close(tmp);
	unlink(name);
	return(text);
}

std::string capture_stdout(const std::function<void()> &f)
{
	return(capture_fd(1, stdout, f));
}

std::string capture_stderr(const std::function<void()> &f)
{
	return(capture_fd(2, stderr, f));
}

int run_cli(const std::vector<std::string> &args, std::string *out, std::string *err)
{
	std::vector<std::string> argv_s = { "merc-server" };
	std::vector<char *> argv;
	int ret = 0;
	std::string o, e;

	argv_s.insert(argv_s.end(), args.begin(), args.end());
	for (std::string &a : argv_s)
	{
		argv.push_back(&a[0]);
	}
	argv.push_back(nullptr);

	/* the command line may chdir (--data-dir): put the directory back */
	Cwd keep(fs::current_path());
	e = capture_stderr([&] {
		o = capture_stdout([&] { ret = cli_main((int)argv_s.size(), argv.data()); });
	});
	if (out)
	{
		*out = o;
	}
	if (err)
	{
		*err = e;
	}
	return(ret);
}

std::string read_file(const fs::path &p)
{
	std::ifstream f(p, std::ios::binary);
	std::stringstream ss;

	ss << f.rdbuf();
	return(ss.str());
}

void write_file(const fs::path &p, const std::string &text)
{
	std::ofstream f(p, std::ios::binary | std::ios::trunc);

	f << text;
}

int main(int argc, char **argv)
{
	doctest::Context context;
	static TempDir logdir;
	static std::string logfile;

	/* the server's log goes to a file, not into the test output */
	logfile = (logdir.path / "test.log").string();
	log_open(logfile.c_str(), false);

	context.applyCommandLine(argc, argv);
	return(context.run());
}
