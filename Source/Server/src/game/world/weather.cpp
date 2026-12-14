/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <algorithm>
#include <cstdlib>

#include "game/world/weather.h"

unsigned Weather::roll(uint64_t salt, unsigned n)
{
    uint64_t z = (salt << 16) + 0x9e3779b97f4a7c15ULL * ++draws_;

    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    z ^= z >> 31;
    return (unsigned)(z % n);
}

bool Weather::pick(const std::vector<WeatherSpell> &list, State &st, uint64_t salt)
{
    int total = 0;

    for (const WeatherSpell &w : list) {
        total += w.weight;
    }
    if (total <= 0) {
        return false;
    }
    int at = (int)roll(salt, (unsigned)total);

    for (const WeatherSpell &w : list) {
        if (at >= w.weight) {
            at -= w.weight;
            continue;
        }
        st.target.clear();
        for (const SpellEffect &e : w.effects) {
            st.target[e.kind] = e.lo + (int)roll(salt, (unsigned)(e.hi - e.lo + 1));
        }
        st.remaining = (w.hours_lo + (int)roll(salt, (unsigned)(w.hours_hi - w.hours_lo + 1))) * SECONDS_PER_HOUR;
        return true;
    }
    return false;
}

void Weather::start(int zone, const std::vector<std::pair<int, int>> &targets, int seconds)
{
    State &st = state_[zone];

    st.target.clear();
    for (const auto &t : targets) {
        st.target[t.first] = t.second;
    }
    st.remaining = seconds;
    version_++;
}

void Weather::advance(const std::vector<Zone> &zones, Season season, uint64_t salt)
{
    advance_wind(zones, salt);
    for (const Zone &z : zones) {
        const std::vector<WeatherSpell> &list = z.climate[(size_t)season];
        auto it = state_.find(z.id);

        if (it == state_.end()) {
            if (list.empty()) {
                continue; /* a zone with no weather of its own and none left over */
            }
            it = state_.emplace(z.id, State()).first;
        }
        State &st = it->second;

        if (st.remaining > 0) {
            st.remaining--;
        } else if (!pick(list, st, salt)) {
            st.target.clear(); /* nothing to pick from in this season: what there was fades away */
        }
        /* every effect a step toward its target (or to nothing when it is no longer one) */
        for (const auto &t : st.target) {
            st.milli.try_emplace(t.first, 0);
        }
        for (auto m = st.milli.begin(); m != st.milli.end();) {
            auto t = st.target.find(m->first);
            const int goal = t == st.target.end() ? 0 : t->second * 1000;
            const int before = m->second / 1000;

            m->second += m->second < goal ? (goal - m->second < FADE ? goal - m->second : FADE)
                                          : -(m->second - goal < FADE ? m->second - goal : FADE);
            version_ += m->second / 1000 != before;
            m = m->second == 0 && t == st.target.end() ? st.milli.erase(m) : std::next(m);
        }
        if (st.milli.empty() && st.target.empty() && st.remaining <= 0 && list.empty()) {
            state_.erase(it);
        }
    }
}

/* the wind moves with the weather: calmer when it is clear, harder under clouds, rain and snow */
void Weather::advance_wind(const std::vector<Zone> &zones, uint64_t salt)
{
    if (wind_dir_ < 0) { /* the first second: a direction from the salt */
        wind_dir_ = goal_dir_ = (int)roll(salt, 3600);
        told_ = {-100, -100}; /* so the first state is told */
    }
    if (--wind_wait_ <= 0) {
        int storm = 0; /* the strongest of cloud, rain and snow anywhere */

        for (const Zone &z : zones) {
            for (int kind : {ZE_CLOUDS, ZE_RAIN, ZE_SNOW}) {
                storm = std::max(storm, strength(z.id, kind));
            }
        }
        goal_dir_ = ((wind_dir_ + (int)roll(salt, 1201) - 600) % 3600 + 3600) % 3600; /* up to 60 degrees either way */
        goal_force_ = 100 + 4 * storm + (int)roll(salt, 300);
        wind_wait_ = 30 + (int)roll(salt, 60);
    }
    int turn = (goal_dir_ - wind_dir_ + 5400) % 3600 - 1800; /* the short way round: -1800 .. 1799 */

    turn = turn > TURN ? TURN : turn < -TURN ? -TURN : turn;
    wind_dir_ = (wind_dir_ + turn + 3600) % 3600;
    wind_force_ += goal_force_ > wind_force_ ? std::min(BUILD, goal_force_ - wind_force_)
                                             : -std::min(BUILD, wind_force_ - goal_force_);

    const Wind now = wind();
    const int angle = std::abs((now.direction - told_.direction + 540) % 360 - 180); /* between the two, 0..180 */

    if (angle >= 5 || std::abs(now.strength - told_.strength) >= 5) {
        told_ = now;
        wind_version_++;
    }
}
