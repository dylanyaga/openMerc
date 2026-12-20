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
 * What lies over each weather zone, as the server told it (the ZoneWeather
 * message; server_packets.cpp writes it): a strength in percent per effect
 * kind (Common/zone_effects.h). A zone the server did not mention has none.
 */
#ifndef OPENMERC_CLIENT_ZONE_WEATHER_H
#define OPENMERC_CLIENT_ZONE_WEATHER_H

#include <array>
#include <map>

#include "Common/zone_effects.h"

class ZoneWeather {
  public:
    /* the server's word for this zone replaces what was known; strengths are percent (more is 100) */
    void set(int zone, const std::array<unsigned char, ZE_KINDS> &strengths, bool indoors = false)
    {
        zones_[zone] = strengths;
        indoors_[zone] = indoors;
    }
    void clear()
    {
        zones_.clear();
        indoors_.clear();
    }
    /* the strength of an effect over a zone, 0..100 (0 for a zone or kind not known) */
    int strength(int zone, int kind) const
    {
        auto it = zones_.find(zone);

        return it == zones_.end() || kind <= 0 || kind >= ZE_KINDS ? 0 : it->second[(size_t)kind];
    }
    /* whether the zone's weather also reaches roofed tiles */
    bool indoors(int zone) const
    {
        auto it = indoors_.find(zone);

        return it != indoors_.end() && it->second;
    }
    size_t size() const
    {
        return zones_.size();
    }

  private:
    std::map<int, std::array<unsigned char, ZE_KINDS>> zones_;
    std::map<int, bool> indoors_;
};

#endif
