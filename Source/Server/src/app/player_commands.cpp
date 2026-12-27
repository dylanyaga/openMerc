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
 * The player commands (player_commands.h).
 */
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <string>
#include <vector>

#include "Common/content_text.h"
#include "Common/player_fields.h"
#include "app/game_log.h"
#include "app/player_commands.h"
#include "core/helper.h"
#include "core/server.h"
#include "storage/db/record_fields.h"
#include "storage/record_toml.h"
#include "storage/storage.h"

namespace {

bool is_player_record(Character c)
{
    return c->used != USE_EMPTY && c.is_player();
}

/* the player with this number or this whole name (case ignored), or none */
Character find_player(const char *who)
{
    if (all_digits(who)) {
        const long nr = strlen(who) < 9 ? atol(who) : 0;

        return nr > 0 && nr < MAXCHARS && is_player_record(Character((int)nr)) ? Character((int)nr) : Character();
    }
    for (Character c : Character::all()) {
        if (is_player_record(c) && strcasecmp(c->name, who) == 0) {
            return c;
        }
    }
    return Character();
}

bool one_bit_at_most(unsigned v)
{
    return (v & (v - 1)) == 0;
}

/* what the fields' own ranges do not say, for what is changed: an odd value that was there already is no reason to refuse
   the rest */
bool acceptable(Character who, const struct character &c, std::string &err)
{
    const struct character &was = who.rec();
    const auto on_map = [](int x, int y) {
        return x > 0 && y > 0 && x < MAPX - 1 && y < MAPY - 1;
    };
    const auto several = [&](unsigned group) {
        return c.kindred != was.kindred && !one_bit_at_most(c.kindred & group);
    };
    const bool renamed = strcmp(c.name, was.name) != 0;
    const Character namesake = renamed ? find_player(c.name) : Character();

    if (renamed && !c.name[0]) {
        err = "a player needs a name";
    } else if (renamed && all_digits(c.name)) {
        err = "a name of digits alone is taken for a number";
    } else if (namesake && namesake != who) {
        err = std::string("another player is called ") + c.name;
    } else if (!(c.flags & CF_PLAYER)) {
        err = "flags: a player keeps the PLAYER flag";
    } else if ((c.temple_x != was.temple_x || c.temple_y != was.temple_y) && !on_map(c.temple_x, c.temple_y)) {
        err = "the temple must lie on the map";
    } else if ((c.tavern_x != was.tavern_x || c.tavern_y != was.tavern_y) && !on_map(c.tavern_x, c.tavern_y)) {
        err = "the tavern must lie on the map";
    } else if (several(KIN_MALE | KIN_FEMALE)) {
        err = "kindred: male or female, not both";
    } else if (several(KIN_MERCENARY | KIN_SEYAN_DU | KIN_TEMPLAR | KIN_ARCHTEMPLAR | KIN_HARAKIM | KIN_ARCHHARAKIM |
                       KIN_WARRIOR | KIN_SORCERER)) {
        err = "kindred: only one class at a time";
    } else {
        return true;
    }
    return false;
}

/* a line for every number or text that differs ("gold: 10 -> 20"), an array's by its place in it */
void differences(const std::string &where, const TomlValue &a, const TomlValue &b, std::vector<std::string> &out)
{
    if (a.type == TomlValue::Type::array) {
        for (size_t i = 0; i < a.array.size() && i < b.array.size(); i++) {
            differences(where + "[" + std::to_string(i) + "]", a.array[i], b.array[i], out);
        }
    } else if (const std::string was = toml_value_text(a), now = toml_value_text(b); was != now) {
        out.push_back(where + ": " + was + " -> " + now);
    }
}

/* every field, as people read it: a sprite by its name (one without a name by its number) */
TomlTable shown_record(const struct character &c)
{
    TomlTable t = record_table((const unsigned char *)&c, character_fields, character_content_field_count);
    std::string nameless;

    sprites_to_names(t, character_record, std::size(character_record), game().sprites.ids(), nameless);
    return t;
}

} // namespace

int players_list(const char *text, std::string &msg)
{
    msg.clear();
    for (Character c : Character::all()) {
        if (!is_player_record(c) || !strcasestr(c->name, text)) {
            continue;
        }
        msg += (msg.empty() ? "" : "\n") + std::to_string(c.nr()) + "\t" + c->name + "\t" +
               std::to_string(c->points_tot) + "\t" + (c->used == USE_ACTIVE ? "1" : "0") + "\t" +
               std::to_string(c->logout_date);
    }
    return 0;
}

int player_show(const char *who, std::string &msg)
{
    const Character c = find_player(who);

    if (!c) {
        msg = std::string("no player ") + who;
        return 1;
    }
    msg = record_toml("# player " + std::to_string(c.nr()), shown_record(c.rec()));
    msg.pop_back(); /* the last line's end: the caller adds it */
    return 0;
}

int player_set(const char *what, std::string &msg)
{
    const std::string line = what;
    const size_t space = line.find(' ');
    const Character c = find_player(line.substr(0, space).c_str());
    TomlTable wrapped, fields;

    if (!c) {
        msg = "no player " + line.substr(0, space);
        return 1;
    }
    if (space == std::string::npos || !toml_parse("fields = " + line.substr(space + 1), wrapped, msg) ||
        wrapped.size() != 1 || wrapped[0].second.type != TomlValue::Type::string) {
        msg = "expected: player-set <number> \"<field> = <value>\\n...\"";
        return 1;
    }
    if (!toml_parse(wrapped[0].second.string, fields, msg)) {
        return 1;
    }
    for (const auto &kv : fields) {
        if (!is_player_field(kv.first)) {
            msg = kv.first + " cannot be set: it is the running world's";
            return 1;
        }
    }
    struct character after = c.rec();

    if (!sprites_to_numbers(fields, character_record, std::size(character_record), game().sprites.ids(), msg)) {
        return 1;
    }
    if (!record_from_toml(fields, (unsigned char *)&after, character_fields, character_record,
                          character_content_field_count, msg) ||
        !acceptable(c, after, msg)) {
        return 1;
    }
    const TomlTable was = shown_record(c.rec()), now = shown_record(after);
    std::vector<std::string> log;
    std::string changed;

    for (size_t i = 0; i < now.size(); i++) { /* both have every field, in the same order */
        const size_t before = log.size();

        differences(now[i].first, was[i].second, now[i].second, log);
        if (log.size() > before) {
            changed += (changed.empty() ? "" : ", ") + now[i].first;
        }
    }
    if (changed.empty()) {
        msg = "nothing changed";
        return 0;
    }
    c.rec() = after;
    c.update(); /* the totals are worked out anew, and a player online sees it */
    storage().save_soon();
    msg = "changed " + changed + " of " + after.name + " (" + std::to_string(c.nr()) + ")";
    xlog("Player %s", msg.c_str());
    for (const std::string &entry : log) {
        xlog("    %s", entry.c_str());
    }
    return 0;
}
