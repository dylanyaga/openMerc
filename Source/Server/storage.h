/*
 * Storage: where the game's state lives between runs (Phase 5, P5.1).
 *
 * The game always works on the World in memory (world.h); a Storage loads
 * it at start-up, makes it durable while the game runs and at shutdown,
 * and is told about the moments a player's state should be safe on disk.
 * Game code calls storage() and never assumes which one is behind it.
 *
 * Implementations:
 *   DatStorage    the original .dat files (mmapped, so every change is in
 *                 the files at once; sync() only asks the kernel to write
 *                 them out) plus the original rolling player backup in
 *                 .tmp/<cn>.chdat (pop_save_char). The default.
 *   (P5.2: SqliteStorage, players in world.db.)
 * server.conf `storage` picks one (only "dat" so far).
 *
 * The player hooks take character numbers. A hook may be called for a
 * character that isn't a player (e.g. a shopkeeper in transfer()); the
 * storage decides what to do with it.
 */
#ifndef OPENMERC_STORAGE_H
#define OPENMERC_STORAGE_H

class Storage
{
public:
	virtual ~Storage() = default;

	virtual const char *name() const = 0;

	/* the world: load at start-up (false: cannot run), write back (wait:
	   until it is on disk; periodic calls don't wait), and close at
	   shutdown */
	virtual bool open() = 0;
	virtual void sync(bool wait) = 0;
	virtual void close() = 0;

	/* a player entered the game (a new character too: its keys were
	   just made) / left it (after plr_logout cleared its position) */
	virtual void player_login(int cn) = 0;
	virtual void player_logout(int cn) = 0;

	/* the rolling save: the clock offers one character every 32 ticks */
	virtual void save_player(int cn) = 0;

	/* value moved between cn and co (give, shop, depot; co may be an NPC
	   or cn itself): what both own now belongs together */
	virtual void transfer(int cn, int co) = 0;
};

class DatStorage : public Storage
{
public:
	const char *name() const override { return("dat"); }
	bool open() override;
	void sync(bool wait) override;
	void close() override;
	void player_login(int) override {}
	void player_logout(int) override {}
	void save_player(int cn) override;
	void transfer(int, int) override {}
};

/* the storage the server uses (set by storage_select; DatStorage before) */
Storage &storage();

/* picks the storage named by server.conf's `storage` ("dat" if unset);
   false (logged) for an unknown name */
bool storage_select(void);

/* tests: use <s> instead (nullptr: back to the selected one) */
void storage_override(Storage *s);

#endif
