/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The hover description of an item (game/items/item_info.h).
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <string>

#include "core/server.h"
#include "core/helper.h"
#include "app/game_net.h"
#include "Common/envelope.h"
#include "game/items/item_info.h"
#include "Common/proto_text.h"
#include "Common/skill_table.h"

namespace {

/* the stats a row can show, in the order Identify prints them */
enum Stat {
    S_ATTRIB = 0,
    S_HP = S_ATTRIB + MAXATTRIB,
    S_END,
    S_MANA,
    S_SKILL,
    S_WEAPON = S_SKILL + MAXSKILL,
    S_ARMOR,
    S_LIGHT,
    S_COUNT
};

int stat_value(Item it, int s, int part)
{
    if (s < S_HP) {
        return it->attrib[s - S_ATTRIB][part];
    }
    switch (s) {
    case S_HP:
        return it->hp[part];
    case S_END:
        return it->end[part];
    case S_MANA:
        return it->mana[part];
    case S_WEAPON:
        return part < 2 ? it->weapon[part] : 0;
    case S_ARMOR:
        return part < 2 ? it->armor[part] : 0;
    case S_LIGHT:
        return part < 2 ? it->light[part] : 0;
    default:
        return it->skill[s - S_SKILL][part];
    }
}

const char *stat_label(int s)
{
    if (s < S_HP) {
        return attrib_name[s - S_ATTRIB];
    }
    switch (s) {
    case S_HP:
        return "Hitpoints";
    case S_END:
        return "Endurance";
    case S_MANA:
        return "Mana";
    case S_WEAPON:
        return "Weapon";
    case S_ARMOR:
        return "Armor";
    case S_LIGHT:
        return "Light";
    default:
        return skill_table[s - S_SKILL].name;
    }
}

/* what the viewer has of a stat that an item may require (what swap_worn tests) */
int stat_have(Character c, int s)
{
    if (s < S_HP) {
        return c->attrib[s - S_ATTRIB][ST_BARE];
    }
    switch (s) {
    case S_HP:
        return c->hp[ST_BARE];
    case S_END:
        return c->end[ST_BARE];
    case S_MANA:
        return c->mana[ST_BARE];
    case S_WEAPON:
    case S_ARMOR:
    case S_LIGHT:
        return 0;
    default:
        return c->skill[s - S_SKILL][ST_BARE];
    }
}

/* what a hover calls it. A thing that stands in the world has a name for the builders, with a note in brackets where it
   leads or belongs, "barrel (portal)": that is not the players' to know */
std::string shown_name(Item it)
{
    std::string name = it->name;

    if (it->flags & IF_TAKE) {
        return name;
    }
    if (const size_t note = name.find('('); note != std::string::npos && note > 0) {
        name.erase(note);
        name.erase(name.find_last_not_of(' ') + 1);
    }
    if (!name.empty()) {
        name[0] = (char)toupper((unsigned char)name[0]);
    }
    return name;
}

/* the worn items one column stands for: one slot, or both hands for a two-handed weapon */
struct Column {
    Item worn[2];
};

} // namespace

const char *damage_text(int damage_state)
{
    switch (damage_state) {
    case 0:
        return "It's in perfect condition.";
    case 1:
        return "It's showing signs of age.";
    case 2:
        return "It's fairly old.";
    case 3:
        return "It is old.";
    case 4:
        return "It is very old and battered.";
    default:
        return "";
    }
}

ItemInfoData describe_item(Character viewer, Item it)
{
    ItemInfoData d;

    if (!it.sane()) {
        return d;
    }
    d.found = true;
    put_text(d.name, shown_name(it).c_str());
    put_text(d.description, it->description);
    if (it->max_age[it->active ? 1 : 0] || it->max_damage) {
        put_text(d.condition, damage_text(it->damage_state));
    }

    /* the slots it would take: what is worn there is what it is compared with */
    std::vector<Column> columns;
    bool worn_already = false;
    for (int n = 0; n < MAXWORN; n++) {
        if (viewer->worn[n] == (unsigned int)it.nr()) {
            worn_already = true;
        }
    }
    if (!worn_already) {
        if (it->placement & PL_TWOHAND) {
            columns.push_back({{Item(viewer->worn[WN_RHAND]), Item(viewer->worn[WN_LHAND])}});
        } else {
            for (int n = 0; n < MAXWORN && columns.size() < 2; n++) {
                if (it.fits_slot(n)) {
                    columns.push_back({{Item(viewer->worn[n]), Item()}});
                }
            }
        }
    }
    d.columns = (int)columns.size();
    for (int c = 0; c < d.columns; c++) {
        const Column &col = columns[c];
        if (col.worn[0].sane() && col.worn[1].sane()) {
            char both[100];
            snprintf(both, sizeof(both), "%.40s + %.40s", col.worn[0]->name, col.worn[1]->name);
            put_text(d.compare_with[c], both); /* cut to fit */
        } else if (col.worn[0].sane()) {
            put_text(d.compare_with[c], col.worn[0]->name);
        } else if (col.worn[1].sane()) {
            put_text(d.compare_with[c], col.worn[1]->name);
        }
    }

    for (int s = 0; s < S_COUNT; s++) {
        ItemInfoRow row;
        bool shown;

        row.required = stat_value(it, s, IB_REQUIRED);
        row.modifier = stat_value(it, s, IB_WORN);
        row.active = stat_value(it, s, IB_ACTIVE);
        row.unmet = row.required > stat_have(viewer, s);
        shown = row.required || row.modifier || row.active;
        for (int c = 0; c < d.columns; c++) {
            int worn_total = 0;
            for (Item w : columns[c].worn) {
                if (w.sane()) {
                    worn_total += stat_value(w, s, IB_WORN);
                }
            }
            row.diff[c] = row.modifier - worn_total;
            shown = shown || row.diff[c];
        }
        if (shown) {
            put_text(row.label, stat_label(s));
            d.rows.push_back(row);
        }
    }

    if (it->power) {
        ItemInfoRow row;
        put_text(row.label, "Power");
        row.modifier = (int)it->power;
        d.rows.push_back(row);
    }
    if (it->min_rank) {
        ItemInfoRow row;
        put_text(row.label, "Min. Rank");
        row.required = it->min_rank;
        row.unmet = it->min_rank > viewer.rank();
        d.rows.push_back(row);
    }
    return d;
}

void send_item_info(int nr, unsigned int request, const ItemInfoData &info)
{
    merc_Envelope e = merc_Envelope_init_zero;
    merc_ItemInfo &out = e.body.item_info;
    unsigned char frame[ENVELOPE_HEADER + ENVELOPE_MAX];

    e.which_body = merc_Envelope_item_info_tag;
    out.request = request;
    out.found = info.found;
    if (info.found) {
        int columns = info.columns < 2 ? info.columns : 2;

        put_text(out.name, info.name);
        put_text(out.description, info.description);
        put_text(out.condition, info.condition);
        out.compare_with_count = (pb_size_t)columns;
        for (int c = 0; c < columns; c++) {
            put_text(out.compare_with[c], info.compare_with[c]);
        }
        for (const ItemInfoRow &r : info.rows) {
            if (out.row_count >= sizeof(out.row) / sizeof(out.row[0])) {
                break;
            }
            merc_InfoRow &row = out.row[out.row_count++];

            put_text(row.label, r.label);
            row.required = r.required;
            row.modifier = r.modifier;
            row.active = r.active;
            row.unmet = r.unmet;
            row.diff_count = (pb_size_t)columns;
            for (int c = 0; c < columns; c++) {
                row.diff[c] = r.diff[c];
            }
        }
        /* a table that does not fit one message loses its last rows */
        while (out.row_count && !envelope_encode(e, SV_PROTO, frame, sizeof(frame))) {
            out.row_count--;
        }
    }
    xsend_message(nr, e);
}
