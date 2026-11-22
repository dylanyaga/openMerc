/*
 * The merc-server command line (cli.cpp), run in-process.
 */
#include "testutil.h"

#include <cstdlib>
#include <unistd.h>

#include "server.h"

static bool has(const std::string &s, const char *text)
{
	return(s.find(text)!=std::string::npos);
}

TEST_CASE("cli: usage, help, version")
{
	std::string out, err;

	CHECK(run_cli({}, &out, &err)==2);
	CHECK(has(err, "Usage: merc-server <command>"));
	CHECK(run_cli({ "--help" }, &out)==0);
	CHECK(has(out, "serve"));
	CHECK(has(out, "restore"));
	CHECK(run_cli({ "help", "serve" }, &out)==0);
	CHECK(has(out, "--allow-dirty"));
	CHECK(run_cli({ "serve", "--help" }, &out)==0);
	CHECK(has(out, "--port"));
	CHECK(run_cli({ "--version" }, &out)==0);
	CHECK(has(out, "merc-server 2."));
}

TEST_CASE("cli: bad command lines exit 2 with a reason")
{
	std::string err;

	CHECK(run_cli({ "frobnicate" }, nullptr, &err)==2);
	CHECK(has(err, "unknown command \"frobnicate\""));
	CHECK(run_cli({ "console" }, nullptr, &err)==2);
	CHECK(has(err, "\"console\" is now \"merc-server serve\""));
	CHECK(run_cli({ "pop" }, nullptr, &err)==2);
	CHECK(has(err, "populate"));
	CHECK(run_cli({ "serve", "--foreground" }, nullptr, &err)==2);
	CHECK(has(err, "--foreground is gone"));
	CHECK(run_cli({ "serve", "--nosuch" }, nullptr, &err)==2);
	CHECK(has(err, "unknown option --nosuch"));
	CHECK(run_cli({ "serve", "--ticks", "5" }, nullptr, &err)==2);
	CHECK(has(err, "serve does not take --ticks"));
	CHECK(run_cli({ "serve", "--port", "99999" }, nullptr, &err)==2);
	CHECK(run_cli({ "serve", "--port" }, nullptr, &err)==2);
	CHECK(has(err, "--port needs a value"));
	CHECK(run_cli({ "simulate" }, nullptr, &err)==2);
	CHECK(has(err, "needs --ticks and --seed"));
	CHECK(run_cli({ "reset-password" }, nullptr, &err)==2);
	CHECK(run_cli({ "help", "nosuch" }, nullptr, &err)==2);
	CHECK(run_cli({ "serve", "--allow-dirty", "--restore-if-dirty" }, nullptr, &err)==2);
	CHECK(has(err, "exclude each other"));
	CHECK(run_cli({ "--allow-dirty=yes", "serve" }, nullptr, &err)==2);
	CHECK(has(err, "takes no value"));
}

TEST_CASE("cli: the data directory: --data-dir, MERC_DATA_DIR, no world")
{
	TempDir empty;
	std::string err, out;

	CHECK(run_cli({ "--data-dir", "/nonexistent-dir", "status" }, nullptr, &err)==1);
	CHECK(has(err, "/nonexistent-dir"));
	CHECK(run_cli({ "--data-dir", empty.path.string(), "status" }, nullptr, &err)==1);
	CHECK(has(err, "no world here"));

	setenv("MERC_DATA_DIR", "/nonexistent-env-dir", 1);
	CHECK(run_cli({ "status" }, nullptr, &err)==1);
	CHECK(has(err, "(MERC_DATA_DIR)"));
	unsetenv("MERC_DATA_DIR");
}

TEST_CASE("cli: init, then status on the new world")
{
	TempDir d;
	fs::path w = d.path / "world";
	std::string out, err;

	REQUIRE(run_cli({ "init", w.string(), "--from", source_dir().string() }, &out, &err)==0);
	CHECK(fs::file_size(w / ".dat/char.dat")==CHARSIZE);
	CHECK(fs::exists(w / ".save"));
	CHECK(fs::exists(w / "badwords.txt"));
	CHECK(fs::exists(w / "server.conf"));
	CHECK((fs::status(w / "server.conf").permissions() & fs::perms::group_read)==fs::perms::none);

	CHECK(run_cli({ "init", w.string(), "--from", source_dir().string() }, nullptr, &err)==1);
	CHECK(has(err, "already holds a world"));
	CHECK(run_cli({ "init", (d.path / "x").string(), "--from", d.path.string() }, nullptr, &err)==1);
	CHECK(has(err, "no world snapshot"));

	CHECK(run_cli({ "--data-dir", w.string(), "status" }, &out)==3);   /* 3 = not running */
	CHECK(has(out, "No server is running"));
	CHECK(has(out, "shut down cleanly"));

	setenv("MERC_DATA_DIR", w.string().c_str(), 1);
	CHECK(run_cli({ "status" }, &out)==3);
	unsetenv("MERC_DATA_DIR");

	CHECK(run_cli({ "--data-dir", w.string(), "stop" }, nullptr, &err)==1);
	CHECK(has(err, "no server is running"));
	CHECK(run_cli({ "--data-dir", w.string(), "attach" }, nullptr, &err)==1);
	CHECK(run_cli({ "--data-dir", w.string(), "restore", "list" }, &out)==0);
	CHECK(has(out, "No checkpoints"));
}

TEST_CASE("cli: world-changing commands need a confirmation")
{
	TempDir d;
	std::string err;

	if (isatty(0))
	{
		MESSAGE("stdin is a terminal: skipped (make test runs the tests with stdin from /dev/null)");
		return;
	}
	copy_world(d.path);
	std::string before = read_file(d.path / ".dat/char.dat");
	for (const char *cmd : { "wipe", "remove", "populate", "load-chars", "restore" })
	{
		CHECK(run_cli({ "--data-dir", d.path.string(), cmd }, nullptr, &err)==2);
		CHECK(has(err, "confirm it with --yes"));
	}
	CHECK(read_file(d.path / ".dat/char.dat")==before);    /* nothing changed */
}

TEST_CASE("cli: reset-password and respawn on the files")
{
	TempDir d;
	std::string out, err;

	copy_world(d.path);
	CHECK(run_cli({ "--data-dir", d.path.string(), "reset-password", "Nosuchnamezz" }, nullptr, &err)==1);
	CHECK(has(err, "no player named"));
	CHECK(run_cli({ "--data-dir", d.path.string(), "respawn", "Gatekeeper" }, &out)==0);
	CHECK(has(out, "51: Gatekeeper"));
	CHECK(run_cli({ "--data-dir", d.path.string(), "respawn", "7" }, &out)==0);
	CHECK(has(out, "when the server next runs"));
}

TEST_CASE("cli: bash completion script")
{
	std::string out, err;

	CHECK(run_cli({ "completion", "bash" }, &out)==0);
	CHECK(has(out, "complete -F _merc_server merc-server"));
	CHECK(has(out, "serve) opts=\" --log-file --port --allow-dirty --restore-if-dirty\""));
	CHECK(has(out, "stop) opts=\" now cancel\""));
	CHECK(run_cli({ "completion", "zsh" }, nullptr, &err)==2);
}
