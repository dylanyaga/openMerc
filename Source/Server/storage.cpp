/*
 * The storage back-ends (storage.h).
 */
#include <cstring>

#include "server.h"
#include "config.h"
#include "storage.h"

bool DatStorage::open()
{
	return(world.open());
}

void DatStorage::sync(bool wait)
{
	world.sync(wait);
}

void DatStorage::close()
{
	world.close();
}

/* the original backup: a changed player (CF_SAVEME) with inventory, worn
   items and depot to .tmp/<cn>.chdat; merc-server load-chars reads them */
void DatStorage::save_player(int cn)
{
	pop_save_char(cn);
}

static DatStorage dat_storage;
static Storage *selected = &dat_storage;
static Storage *override_storage = nullptr;

Storage &storage()
{
	return(override_storage ? *override_storage : *selected);
}

bool storage_select(void)
{
	const char *name = config_get("storage", "dat");

	if (strcmp(name, "dat")==0)
	{
		selected = &dat_storage;
		return(true);
	}
	xlog("ERROR: server.conf: unknown storage \"%s\" (known: dat)", name);
	return(false);
}

void storage_override(Storage *s)
{
	override_storage = s;
}
