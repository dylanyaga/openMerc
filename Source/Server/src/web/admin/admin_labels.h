/*
 * Labels for the admin app's editors (admin_labels.cpp).
 */
#ifndef OPENMERC_ADMIN_LABELS_H
#define OPENMERC_ADMIN_LABELS_H

struct BitName
{
	int bit;                /* -1 ends a list */
	const char *name, *note;
};

extern const char *const label_attrib[5];
extern const char *const label_worn[20];
extern const char *const label_npc_text[10];
extern const char *const label_player_text[10];
extern const char *const label_npc_data[100];
extern const char *const label_player_data[100];

extern const char *const label_generic_names[56];

extern const BitName bits_char_flags[];
extern const BitName bits_kindred[];
extern const BitName bits_item_flags[];

#endif
