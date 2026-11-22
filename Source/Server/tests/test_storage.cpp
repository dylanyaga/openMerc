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
		rc = cmd_simulate(400, 3, "test.sim", "capture.bin", "sim.log");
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
