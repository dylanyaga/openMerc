/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The rules of world_rules.h. They read the records as they are: a handle's own checks would hide what is broken. */
#include "testutil.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>

#include "core/server.h"
#include "core/entity.h"
#include "app/app.h"
#include "app/game.h"
#include "core/world.h"
#include "fixture.h"
#include "game/items/item_data.h"
#include "net/connection.h"
#include "storage/db/record_fields.h"
#include "world_rules.h"

namespace {

using Broken = std::vector<std::string>;

/* more of one kind says nothing new */
constexpr size_t ENOUGH = 20;

std::string str(long long n)
{
    return std::to_string(n);
}

std::string who(int cn)
{
    return std::string(world.chars[cn].name) + " (" + str(cn) + ")";
}

std::string what(int in)
{
    return std::string(world.items[in].name) + " (" + str(in) + ")";
}

std::string where(int m)
{
    return str(m % MAPX) + "," + str(m / MAPX);
}

bool on_map(int x, int y)
{
    return x > 0 && x < MAPX && y > 0 && y < MAPY;
}

/* what there is to look at: found once, for the tables are large and mostly empty */
struct Census {
    std::vector<int> characters, items, tiles; /* in use; tiles: with somebody or something on them, or awaited */

    explicit Census(bool whole_map = true)
    {
        const auto look_at = [this](int x, int y) {
            if (on_map(x, y)) {
                tiles.push_back(x + y * MAPX);
            }
        };

        for (int cn = 1; cn < MAXCHARS; cn++) {
            const struct character &c = world.chars[cn];
            if (c.used != USE_EMPTY) {
                characters.push_back(cn);
                look_at(c.x, c.y);
                look_at(c.tox, c.toy);
            }
        }
        for (int in = 1; in < MAXITEM; in++) {
            const struct item &it = world.items[in];
            if (it.used != USE_EMPTY) {
                items.push_back(in);
                look_at(it.x, it.y);
            }
        }
        if (whole_map) {
            tiles.clear();
            for (int m = 0; m < MAPX * MAPY; m++) {
                tiles.push_back(m);
            }
        }
        std::erase_if(tiles, [](int m) {
            const struct map &t = world.map[m];
            return !(t.ch | t.to_ch | t.it);
        });
        std::sort(tiles.begin(), tiles.end());
        tiles.erase(std::unique(tiles.begin(), tiles.end()), tiles.end());
    }
};

/* who has each item: a character's number, or -1 - tile */
class Holders {
  public:
    explicit Holders(Broken &out) : of_(MAXITEM), out_(out)
    {}
    void carried(int cn, unsigned int in, const char *slot, int n)
    {
        const std::string at = who(cn) + "'s " + slot + " " + str(n);

        if (!held(in, cn, at)) {
            return;
        }
        const struct item &it = world.items[in];
        if (it.carried != cn) {
            out_.push_back(at + ": " + what((int)in) + " says that " + str(it.carried) + " has it");
        }
        if (it.x || it.y) {
            out_.push_back(at + ": " + what((int)in) + " says that it lies at " + str(it.x) + "," + str(it.y));
        }
    }
    void lies(int m, unsigned int in)
    {
        const std::string at = "tile " + where(m);

        if (!held(in, -1 - m, at)) {
            return;
        }
        const struct item &it = world.items[in];
        if (it.x != m % MAPX || it.y != m / MAPX) {
            out_.push_back(at + ": " + what((int)in) + " says that it lies at " + str(it.x) + "," + str(it.y));
        }
        if (it.carried) {
            out_.push_back(at + ": " + what((int)in) + " says that " + str(it.carried) + " has it");
        }
    }
    bool has(int in) const
    {
        return of_[(size_t)in] != 0;
    }

  private:
    bool held(unsigned int in, int by, const std::string &at)
    {
        if (in >= MAXITEM) {
            out_.push_back(at + ": " + str(in) + " is no item's number");
            return false;
        }
        if (world.items[in].used == USE_EMPTY) {
            out_.push_back(at + ": " + what((int)in) + " is not in use");
            return false;
        }
        if (const int first = of_[in]) {
            out_.push_back(at + ": " + what((int)in) + " is also with " +
                           (first > 0 ? who(first) : "tile " + where(-1 - first)));
            return false;
        }
        of_[in] = by;
        return true;
    }

    std::vector<int> of_;
    Broken &out_;
};

/* the bodies that an effect takes care of: under the mist, or while the stone rises */
std::vector<int> bodies_on_their_way()
{
    std::vector<int> all;

    for (int n = 1; n < MAXEFFECT; n++) {
        const struct effect &fx = world.effects[n];
        if (fx.used && (fx.type == FX_DEATHMIST || fx.type == FX_TOMB)) {
            all.push_back((int)fx.data[FXD_CHAR]);
        }
    }
    return all;
}

std::vector<int> bodies_in_graves(const Census &all_there_is)
{
    std::vector<int> all;

    for (const int in : all_there_is.items) {
        if (world.items[in].driver == IDR_TOMB) {
            if (const int body = (int)TombData(Item(in)).body()) { /* the graves of the content are empty */
                all.push_back(body);
            }
        }
    }
    return all;
}

bool one_of(const std::vector<int> &all, int n)
{
    return std::find(all.begin(), all.end(), n) != all.end();
}

/* the names of the fields in which two characters differ */
std::string differing(const struct character &a, const struct character &b)
{
    std::string names;

    for (size_t n = 0; n < character_field_count; n++) {
        const Field &f = character_fields[n];
        if (memcmp((const char *)&a + f.offset, (const char *)&b + f.offset, f.size) != 0) {
            names += (names.empty() ? "" : ", ") + std::string(f.column);
            if (std::string(f.column) == "flags") {
                char bits[40];
                snprintf(bits, sizeof(bits), " (%llx)", (unsigned long long)(a.flags ^ b.flags));
                names += bits;
            }
        }
    }
    return names;
}

void append(Broken &all, const Broken &more)
{
    all.insert(all.end(), more.begin(), more.begin() + (long)std::min(more.size(), ENOUGH));
}

} // namespace

namespace {

Broken places(const Census &all)
{
    Broken out;
    Holders holders(out);

    for (const int cn : all.characters) {
        const struct character &c = world.chars[cn];
        const auto slots = [&](const unsigned int *slot, int count, const char *name) {
            for (int n = 0; n < count; n++) {
                if (slot[n]) {
                    holders.carried(cn, slot[n], name, n);
                }
            }
        };
        slots(c.item, MAXINV, "backpack");
        slots(c.worn, MAXWORN, "body");
        slots(c.spell, MAXSPELL, "spell");
        slots(c.depot, MAXDEPOT, "depot");
        if (const Item held = Character(cn).hand().item()) {
            holders.carried(cn, (unsigned)held.nr(), "hand", 0);
        }
    }
    for (const int m : all.tiles) {
        if (const unsigned int in = world.map[m].it) {
            holders.lies(m, in);
        }
    }
    for (const int in : all.items) {
        const struct item &it = world.items[in];
        if (!holders.has(in)) {
            out.push_back(what(in) + " is nowhere: it says that " + str(it.carried) + " has it, at " + str(it.x) + "," +
                          str(it.y));
        }
    }
    return out;
}

Broken tiles(const Census &all)
{
    Broken out;
    const std::vector<int> dying = bodies_on_their_way(), graves = bodies_in_graves(all);

    for (const int m : all.tiles) {
        const struct map &t = world.map[m];
        if (t.ch) {
            const struct character &c = world.chars[t.ch];
            if (c.used != USE_ACTIVE || c.x != m % MAPX || c.y != m / MAPX) {
                out.push_back("tile " + where(m) + " names " + who((int)t.ch) + ", who is at " + str(c.x) + "," +
                              str(c.y) + (c.used == USE_ACTIVE ? "" : " and not in the game"));
            }
        }
        if (t.to_ch) {
            const struct character &c = world.chars[t.to_ch];
            if (c.used != USE_ACTIVE || c.tox != m % MAPX || c.toy != m / MAPX) {
                out.push_back("tile " + where(m) + " waits for " + who((int)t.to_ch) + ", who goes to " + str(c.tox) +
                              "," + str(c.toy) + (c.used == USE_ACTIVE ? "" : " and is not in the game"));
            }
        }
    }
    for (const int cn : all.characters) {
        const struct character &c = world.chars[cn];
        if (c.used != USE_ACTIVE) {
            continue;
        }
        const bool here = on_map(c.x, c.y) && world.map[c.x + c.y * MAPX].ch == (unsigned)cn;
        const bool body = (c.flags & CF_BODY) != 0;

        if (body && !here && !one_of(dying, cn) && !one_of(graves, cn)) {
            out.push_back("the body of " + who(cn) + " is on no tile and in no grave");
        }
        if (!body && !here) {
            out.push_back(who(cn) + " says to be at " + str(c.x) + "," + str(c.y) + ", the tile does not");
        }
    }
    return out;
}

Broken values(const Census &all)
{
    Broken out;

    for (const int cn : all.characters) {
        struct character &c = world.chars[cn];
        if (c.used != USE_ACTIVE || (c.flags & (CF_BODY | CF_UPDATE))) {
            continue;
        }
        struct character before = c;

        Character(cn).recompute();
        if (c.temp == CT_GROLMY) { /* he runs and walks without being worked out again (stunrun_brain.cpp) */
            before.speed = c.speed;
        }
        if (const std::string names = differing(before, c); !names.empty()) {
            out.push_back(who(cn) + ": worked out again, these differ: " + names);
            if (before.light != c.light && Tile::at(c.x, c.y).character() == Character(cn)) {
                game().map.add_light(c.x, c.y, before.light - c.light);
            }
            c = before; /* looking changes nothing */
        }
    }
    return out;
}

Broken bounds(const Census &all)
{
    Broken out;

    for (const int cn : all.characters) {
        const struct character &c = world.chars[cn];
        const auto need = [&](bool holds, const std::string &wrong) {
            if (!holds) {
                out.push_back(who(cn) + ": " + wrong);
            }
        };
        const auto pool = [&](int now, const unsigned short *most, const char *name) {
            need(now <= most[ST_TOTAL] * 1000, str(now) + " " + name + ", of at most " + str(most[ST_TOTAL] * 1000));
        };
        const bool player = (c.flags & CF_PLAYER) != 0;

        need(c.gold >= 0, str(c.gold) + " gold");
        need(Character(cn).hand().money() >= 0, "less than no money in the hand");
        need(!player || c.player.bank >= 0, str(c.player.bank) + " in the bank");
        need(c.points >= 0 && c.points_tot >= 0, str(c.points) + " points of " + str(c.points_tot));
        if (!(c.flags & (CF_UPDATE | CF_BODY)) && c.used == USE_ACTIVE) {
            pool(c.a_hp, c.hp, "hitpoints");
            pool(c.a_end, c.end, "endurance");
            pool(c.a_mana, c.mana, "mana");
        }
        if (!player) {
            continue; /* an NPC is made wearing what it wears */
        }
        for (int a = 0; a < MAXATTRIB; a++) {
            need(!c.attrib[a][ST_MAX] || c.attrib[a][ST_BARE] <= c.attrib[a][ST_MAX],
                 "attribute " + str(a) + " above its maximum");
        }
        for (int k = 0; k < MAXSKILL; k++) {
            need(!c.skill[k][ST_MAX] || c.skill[k][ST_BARE] <= c.skill[k][ST_MAX],
                 "skill " + str(k) + " above its maximum");
        }
        for (int n = 0; n < MAXWORN; n++) {
            if (const unsigned int in = c.worn[n]; in && in < MAXITEM) {
                need(Item((int)in).fits_slot(n), what((int)in) + " worn in slot " + str(n));
            }
        }
        if (const unsigned int right = c.worn[WN_RHAND]; right && right < MAXITEM && c.worn[WN_LHAND]) {
            need(!(world.items[right].placement & PL_TWOHAND), "a two-handed weapon and something in the other hand");
        }
    }
    return out;
}

Broken links(const Census &all)
{
    Broken out;

    for (const int cn : all.characters) {
        const struct character &c = world.chars[cn];
        if (c.flags & CF_BODY) {
            continue;
        }
        if (const int ghost = c.player.companion; (c.flags & CF_PLAYER) && ghost) {
            const struct character &g = world.chars[ghost];
            if (g.used != USE_ACTIVE || g.npc_state.master != cn) {
                out.push_back(who(cn) + "'s companion is " + who(ghost) + ", whose master is " +
                              str(g.npc_state.master));
            }
        }
        /* who plays an NPC for a while (#usurp) keeps the number of the connection for the way back */
        if (const int nr = c.connection; nr && c.used == USE_ACTIVE && (c.flags & CF_PLAYER) && !(c.flags & CF_CCP)) {
            const Connection &line = game().net.connection(nr);
            if (line.sock && (int)line.usnr != cn) {
                out.push_back(who(cn) + " is played by connection " + str(nr) + ", which plays " + str(line.usnr));
            }
        }
        if (c.attack_cn >= MAXCHARS) { /* (somebody who is gone is let go of when cn acts next) */
            out.push_back(who(cn) + " attacks " + str(c.attack_cn) + ", who is not there");
        }
    }
    for (int nr = 1; nr < MAXPLAYER; nr++) {
        const Connection &line = game().net.connection(nr);
        if (line.sock && line.state == LoginState::normal &&
            (world.chars[line.usnr].used != USE_ACTIVE || world.chars[line.usnr].connection != nr)) {
            out.push_back("connection " + str(nr) + " plays " + who((int)line.usnr) + ", who is with connection " +
                          str(world.chars[line.usnr].connection));
        }
    }
    std::vector<int> graves = bodies_in_graves(all);
    std::sort(graves.begin(), graves.end());
    for (size_t n = 0; n < graves.size(); n++) {
        const int body = graves[n];
        if (world.chars[body].used == USE_EMPTY || !(world.chars[body].flags & CF_BODY)) {
            out.push_back("a grave holds " + who(body) + ", who is no body");
        }
        if (n && graves[n - 1] == body) {
            out.push_back("two graves hold " + who(body));
        }
    }
    return out;
}

} // namespace

std::vector<std::string> broken_places()
{
    return places(Census());
}
std::vector<std::string> broken_tiles()
{
    return tiles(Census());
}
std::vector<std::string> broken_values()
{
    return values(Census());
}
std::vector<std::string> broken_bounds()
{
    return bounds(Census());
}
std::vector<std::string> broken_links()
{
    return links(Census());
}

std::vector<std::string> broken_rules(bool whole_map)
{
    const Census there_is(whole_map);
    Broken all;

    for (const auto rule : {places, tiles, links, bounds, values}) {
        append(all, rule(there_is));
    }
    return all;
}

std::vector<std::string> broken_light()
{
    Broken out;
    std::vector<std::pair<short, unsigned short>> before(MAPX * MAPY);

    for (int m = 0; m < MAPX * MAPY; m++) {
        before[(size_t)m] = {world.map[m].light, world.map[m].dlight};
    }
    game().populator.init_lights();
    for (int m = 0; m < MAPX * MAPY; m++) {
        struct map &t = world.map[m];
        const auto [lamps, sun] = before[(size_t)m];
        if ((t.light != lamps || t.dlight != sun) && out.size() < ENOUGH) {
            out.push_back("tile " + where(m) + " has light " + str(lamps) + " and daylight " + str(sun) +
                          ", its lamps give " + str(t.light) + " and " + str(t.dlight));
        }
        t.light = lamps;
        t.dlight = sun;
    }
    return out;
}

namespace {

/* parts of the lines the server writes when something in its world was wrong (ItemTicker, Character::check_sanity, ...) */
constexpr std::array REPAIRS = {"reset from",
                                "Garbage: Item",
                                "Not on map (",
                                "Reset item ",
                                "Reset depot item",
                                "Reset worn item",
                                "Reset spell item",
                                "for invalid data",
                                "oops, stoned",
                                "lost guard:",
                                "removing lost body",
                                "panic",
                                "PANIC",
                                "illegal value",
                                "bad coordinates",
                                "all char slots full"};

std::vector<std::string> log_lines;

} // namespace

LogWatch::LogWatch()
{
    log_lines.clear();
    app().log.set_listener([](const char *line, bool, LogEcho) { log_lines.push_back(line); });
}

LogWatch::~LogWatch()
{
    app().log.set_listener(nullptr);
}

std::vector<std::string> LogWatch::lines()
{
    return std::exchange(log_lines, {});
}

std::vector<std::string> repairs(std::vector<std::string> lines)
{
    std::erase_if(lines, [](const std::string &line) {
        return std::none_of(REPAIRS.begin(), REPAIRS.end(), [&](const char *part) { return has(line, part); });
    });
    return lines;
}
