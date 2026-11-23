/*
 * Storage (storage.h): choosing it from server.conf, and the game calling
 * its hooks (a recording storage around DatStorage, in a simulated session).
 */
#include "testutil.h"

#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>

#include "server.h"
#include "cli.h"
#include "config.h"
#include "storage.h"
#include "db.h"

TEST_CASE("storage: server.conf picks it; dat is the default")
{
	TempDir d;
	Cwd cwd(d.path);

	write_file("server.conf", "");
	REQUIRE(config_load("server.conf")==0);
	CHECK(storage_select());
	CHECK(std::string(storage().name())=="dat");

	write_file("server.conf", "storage = dat\n");
	REQUIRE(config_load("server.conf")==0);
	CHECK(storage_select());

	write_file("server.conf", "storage = floppy\n");
	REQUIRE(config_load("server.conf")==0);
	CHECK_FALSE(storage_select());
	CHECK(std::string(storage().name())=="dat");    /* unchanged */

	write_file("server.conf", "");
	REQUIRE(config_load("server.conf")==0);
}

/* DatStorage underneath (the game needs the files); writes every call to a
   log file, one line each */
class RecordingStorage : public DatStorage
{
public:
	explicit RecordingStorage(FILE *f) : f_(f) {}

	bool open() override { fprintf(f_, "open\n"); return(DatStorage::open()); }
	void sync(bool wait) override { fprintf(f_, "sync %d\n", wait); DatStorage::sync(wait); }
	void close() override { fprintf(f_, "close\n"); DatStorage::close(); }
	void player_login(int cn) override { fprintf(f_, "login %d\n", cn); }
	void player_logout(int cn) override { fprintf(f_, "logout %d\n", cn); }
	void save_player(int cn) override { saves_++; DatStorage::save_player(cn); }
	void transfer(int cn, int co) override { fprintf(f_, "transfer %d %d\n", cn, co); }
	void finish() { fprintf(f_, "saves %d\n", saves_); }

private:
	FILE *f_;
	int saves_ = 0;
};

TEST_CASE("storage: a session opens, logs in, saves, logs out and closes through it")
{
	TempDir d;
	pid_t pid;
	int status = -1;

	copy_world(d.path);
	write_file(d.path / "test.sim",
	           "0    newlogin\n"
	           "2    challenge\n"
	           "40   move 520 512\n"
	           "300  exit\n");
	fflush(nullptr);
	pid = fork();
	if (pid==0)
	{
		FILE *f;
		int rc;

		if (chdir(d.path.c_str()) || !(f = fopen("calls.txt", "w")))
		{
			_exit(99);
		}
		RecordingStorage rec(f);
		storage_override(&rec);
		rc = cmd_simulate(400, 3, "test.sim", "capture.bin", nullptr, "sim.log");
		rec.finish();
		fclose(f);
		_exit(rc);
	}
	REQUIRE(pid>0);
	waitpid(pid, &status, 0);
	REQUIRE(WIFEXITED(status));
	REQUIRE(WEXITSTATUS(status)==0);

	std::string calls = read_file(d.path / "calls.txt");
	INFO(calls);
	CHECK(calls.rfind("open\n", 0)==0);
	size_t login = calls.find("login ");
	size_t logout = calls.find("logout ");
	size_t close = calls.find("close\n");
	REQUIRE(login!=std::string::npos);
	REQUIRE(logout!=std::string::npos);
	CHECK(login<logout);
	CHECK(logout<close);
	/* the same character both times */
	int cn_in = atoi(calls.c_str() + login + 6), cn_out = atoi(calls.c_str() + logout + 7);
	CHECK(cn_in>0);
	CHECK(cn_in==cn_out);
	/* 400 ticks (0..399): the clock offers a character every 32 */
	CHECK(calls.find("saves 13\n")!=std::string::npos);
}

namespace {

/* runs <script> for <ticks> in <dir> in a child process (the game keeps its
   state in globals); returns the exit status */
int simulate_in(const fs::path &dir, const char *script, long ticks)
{
	pid_t pid;
	int status = -1;

	write_file(dir / "test.sim", script);
	fflush(nullptr);
	pid = fork();
	if (pid==0)
	{
		if (chdir(dir.c_str()))
		{
			_exit(99);
		}
		_exit(cmd_simulate(ticks, 5, "test.sim", "capture.bin", nullptr, "sim.log"));
	}
	REQUIRE(pid>0);
	waitpid(pid, &status, 0);
	return(WIFEXITED(status) ? WEXITSTATUS(status) : -1);
}

const char *const session =
	"0    newlogin\n"
	"2    challenge\n"
	"40   move 520 512\n"
	"90   say hello there\n"
	"300  exit\n";

} // namespace

TEST_CASE("storage sqlite: refuses a world without a database")
{
	TempDir d;

	copy_world(d.path);
	write_file(d.path / "server.conf", "storage = sqlite\n");
	CHECK(simulate_in(d.path, session, 10)!=0);
	CHECK(read_file(d.path / "sim.log").find("import-dat")!=std::string::npos);
}

TEST_CASE("storage sqlite: the same session as with dat; the world ends up in world.db")
{
	TempDir a, b;
	std::string out, err;

	copy_world(a.path);
	copy_world(b.path);
	REQUIRE(run_cli({ "--data-dir", b.path.string(), "import-dat", "--yes" }, &out, &err)==0);
	write_file(b.path / "server.conf", "storage = sqlite\nsnapshot_seconds = 2\n");

	REQUIRE(simulate_in(a.path, session, 400)==0);
	REQUIRE(simulate_in(b.path, session, 400)==0);
	CHECK(read_file(a.path / "capture.bin")==read_file(b.path / "capture.bin"));
	for (const char *f : { "char.dat", "item.dat", "effect.dat", "tchar.dat", "titem.dat", "global.dat", "map.dat" })
	{
		INFO(f);
		CHECK(read_file(a.path / ".dat" / f)==read_file(b.path / ".dat" / f));
	}

	std::string log = read_file(b.path / "sim.log");
	INFO(log.substr(log.size()>3000 ? log.size() - 3000 : 0));
	CHECK(log.find("Storage sqlite: loaded globals 1")!=std::string::npos);
	CHECK(log.find("Storage sqlite: the world saved in world.db")!=std::string::npos);
	CHECK(log.find("failed: 0")!=std::string::npos);
	CHECK(log.find("ERROR")==std::string::npos);

	Db db;
	REQUIRE(db.open((b.path / "world.db").c_str(), false));
	Stmt st(db, "SELECT count(*) FROM characters WHERE is_player=1 AND used!=0 AND is_body=0");
	REQUIRE(st.step());
	CHECK(st.integer(0)==5);    /* the 4 imported and the new one */
	Stmt ticker(db, "SELECT ticker FROM globals");
	REQUIRE(ticker.step());
	CHECK(ticker.integer(0)>=400);
}
