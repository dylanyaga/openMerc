/*
 * Entity handles: Character, Item, CharTemplate, ItemTemplate and Effect
 * are a typed index into the World's records (data.h); Tile is a map
 * index; Player, Npc and Corpse are the kinds of Character. They own nothing and are as cheap as the int they wrap; the
 * records stay byte-identical on disk. Methods replace the IS_* macros and, step by step, the free
 * helper functions that take a cn or in.
 *
 * CharId / ItemId are distinct types, so a character number can't be
 * passed where an item number is expected. Converting from a plain int is
 * explicit; .nr() gives the int back for code that isn't converted yet.
 *
 * The handles reach the records through the World (game().world.chars,
 * game().world.items, game().world.char_templates, game().world.item_templates, game().world.effects,
 * game().world.map: world.h).
 */
#ifndef OPENMERC_ENTITY_H
#define OPENMERC_ENTITY_H

/* one header per kind, in core/entity/ */
#include "core/entity/ids.h"
#include "core/entity/char_template/char_template.h"
#include "core/entity/item_template/item_template.h"
#include "core/entity/character/character.h"
#include "core/entity/character/player/player.h"
#include "core/entity/character/played/played.h"
#include "core/entity/character/npc/npc.h"
#include "core/entity/character/corpse/corpse.h"
#include "core/entity/item/item.h"
#include "core/entity/character/hand/hand.h"
#include "core/entity/effect/effect.h"
#include "core/entity/tile.h"

#endif
