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
 * The weather that comes and goes over the zones. A zone's file lists the
 * weather it may have in each season (Zone::climate, game/world/zones.h);
 * Weather picks one by its weight, lets it fade in over a few minutes, keeps
 * it for the hours it was given and picks the next. What a zone has is its
 * always-there effects and what Weather lays over them, the stronger of the
 * two per kind (Game::zone_strength).
 *
 * One Weather belongs to the Game (game().weather); advance() runs once a
 * second. The state is stored in world.db (storage/db/zones_db.h) so a restart
 * goes on with the weather it had.
 */
#ifndef OPENMERC_WEATHER_H
#define OPENMERC_WEATHER_H

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "game/world/calendar.h"
#include "game/world/zones.h"

class Weather {
  public:
    /* real seconds in a game hour (MD_HOUR ticks at 18 a second) */
    static constexpr int SECONDS_PER_HOUR = MD_HOUR / 18;
    /* thousandths of a percent a second an effect fades in or out (0 to 80 in under three minutes) */
    static constexpr int FADE = 500;
    /* the wind turns this many tenths of a degree and builds this many tenths of a percent a second at most */
    static constexpr int TURN = 3, BUILD = 5;

    /* what one zone has: the strengths it is heading for, how long this weather lasts, where each effect is now */
    struct State {
        std::map<int, int> target; /* kind -> percent */
        std::map<int, int> milli;  /* kind -> thousandths of a percent */
        int remaining = 0;         /* seconds left of this weather */
        bool operator==(const State &) const = default;
    };

    /* once a second: new weather where the last one ended, every effect a step nearer its target. salt varies
       the picks (the server's tick count: the game's own random() is left alone, so weather changes nothing
       else) */
    void advance(const std::vector<Zone> &zones, Season season, uint64_t salt = 0);

    /* the strength (percent) the weather lays over a zone for a kind, 0 for none */
    int strength(int zone, int kind) const
    {
        auto z = state_.find(zone);

        if (z == state_.end()) {
            return 0;
        }
        auto k = z->second.milli.find(kind);

        return k == z->second.milli.end() ? 0 : k->second / 1000;
    }

    /* weather now for a zone (a god's): these kinds go to these percents for this many seconds, none = clear */
    void start(int zone, const std::vector<std::pair<int, int>> &targets, int seconds);

    /* a zone's state, or nullptr: what a god is shown */
    const State *find(int zone) const
    {
        auto z = state_.find(zone);

        return z == state_.end() ? nullptr : &z->second;
    }

    const std::map<int, State> &state() const /* as stored */
    {
        return state_;
    }
    void restore(std::map<int, State> state)
    {
        state_ = std::move(state);
        version_++;
    }
    void clear()
    {
        state_.clear();
        version_++;
    }

    /* the zones are others now: the clients are told them again */
    void told_anew()
    {
        version_++;
    }

    /* moves with each whole percent an effect changes: a client is told the zones again */
    unsigned version() const
    {
        return version_;
    }

    /* The wind, one for the whole world: the direction it blows toward in degrees (0 = toward +x of the map, 90 =
       toward +y) and how hard, 0..100. It turns slowly and gusts; the stormier the zones' weather, the harder it
       blows. wind_version() moves when either has changed by 5 since the clients were told. */
    struct Wind {
        int direction = 0;
        int strength = 0;
        bool operator==(const Wind &) const = default;
    };
    Wind wind() const
    {
        return {(wind_dir_ + 5) / 10 % 360, (wind_force_ + 5) / 10};
    }
    unsigned wind_version() const
    {
        return wind_version_;
    }

  private:
    /* a spell of the zone's season by weight: false when it has none */
    bool pick(const std::vector<WeatherSpell> &list, State &st, uint64_t salt);
    /* a number 0..n-1 from its own sequence (splitmix64 of the salt and a counter) */
    unsigned roll(uint64_t salt, unsigned n);

    void advance_wind(const std::vector<Zone> &zones, uint64_t salt);

    std::map<int, State> state_;
    unsigned version_ = 0;
    uint64_t draws_ = 0;
    /* the wind in tenths (of a degree, of a percent), what it is turning and building toward, seconds to the next
       change of mind, and what the clients were told */
    int wind_dir_ = -1, wind_force_ = 150, goal_dir_ = 0, goal_force_ = 150, wind_wait_ = 0;
    Wind told_;
    unsigned wind_version_ = 0;
};

#endif
