/*
 * Entity handles: Character and Item are a typed index into the World's
 * records (struct character / struct item, data.h). They own nothing and
 * are as cheap as the int they wrap; the records stay byte-identical on
 * disk. Methods replace the IS_* macros and, step by step, the free
 * helper functions that take a cn or in.
 *
 * CharId / ItemId are distinct types, so a character number can't be
 * passed where an item number is expected. Converting from a plain int is
 * explicit; .nr() gives the int back for code that isn't converted yet.
 *
 * The handles reach the records through the World (world.chars,
 * world.items: world.h).
 */
#ifndef OPENMERC_ENTITY_H
#define OPENMERC_ENTITY_H

/* one header per kind, in core/entity/ */
#include "core/entity/ids.h"
#include "core/entity/character.h"
#include "core/entity/item.h"

#endif
