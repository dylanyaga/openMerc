/*
 * God commands (svr_god.cpp).
 */
#include "testutil.h"

#include "server.h"
#include "funcs.h"

TEST_CASE("#sprite: sets 0-31 except 14 (world graphics, not a character)")
{
	OpenWorld w;
	int npc = first_npc();
	REQUIRE(npc);
	int before = world.chars[npc].sprite;

	god_spritechange(1, npc, 14);
	CHECK(v(world.chars[npc].sprite)==before);
	god_spritechange(1, npc, 32);
	CHECK(v(world.chars[npc].sprite)==before);
	god_spritechange(1, npc, -1);
	CHECK(v(world.chars[npc].sprite)==before);

	god_spritechange(1, npc, 13);
	CHECK(v(world.chars[npc].sprite)==13 * 1024 + 2000);
	god_spritechange(1, npc, 31);
	CHECK(v(world.chars[npc].sprite)==31 * 1024 + 2000);
	god_spritechange(1, npc, 0);
	CHECK(v(world.chars[npc].sprite)==2000);
}
