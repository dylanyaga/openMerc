/*
 * Templates in world.db (template_db.h).
 */
#include <cstddef>
#include <string>

#include "db.h"
#include "record_db.h"
#include "record_fields.h"
#include "template_db.h"
#include "server.h"

static RecordTable &char_table(void)
{
	static RecordTable t("char_templates", character_fields, character_field_count,
	                     sizeof(struct character), MAXTCHARS);
	return(t);
}

static RecordTable &item_table(void)
{
	static RecordTable t("item_templates", item_record_fields, item_record_field_count,
	                     sizeof(struct item), MAXTITEM);
	return(t);
}

bool templates_db_save_all(Db &db)
{
	return(char_table().save_all(db, world.char_templates.data()) &&
	       item_table().save_all(db, world.item_templates.data()));
}

bool templates_db_load_all(Db &db, size_t *rows)
{
	size_t c = 0, i = 0;

	if (char_table().rows_in(db)==0 && item_table().rows_in(db)==0)
	{
		return(false);
	}
	if (!char_table().load_all(db, world.char_templates.data(), &c) ||
	    !item_table().load_all(db, world.item_templates.data(), &i))
	{
		return(false);
	}
	if (rows)
	{
		*rows = c + i;
	}
	return(true);
}

bool templates_db_save_changed(Db &db, size_t *written)
{
	size_t c = 0, i = 0;
	bool ok = char_table().save_changed(db, world.char_templates.data(), &c) &&
	          item_table().save_changed(db, world.item_templates.data(), &i);

	if (written)
	{
		*written = c + i;
	}
	return(ok);
}

void templates_db_committed(void)
{
	char_table().committed();
	item_table().committed();
}

void templates_db_rolled_back(void)
{
	char_table().rolled_back();
	item_table().rolled_back();
}
