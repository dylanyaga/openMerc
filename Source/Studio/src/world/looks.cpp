/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/looks.h"

#include <algorithm>
#include <map>
#include "world/text_search.h"

std::vector<Look> looks(const MapData &map, const ArtLibrary &art)
{
    std::map<int, Look> found;

    for (const Art &a : art.entries) {
        if (a.kind == ArtKind::Character) {
            found[a.first()].name = a.name;
        }
    }
    for (const Npc &n : map.npcs) {
        const auto worn = n.deleted ? found.end() : found.find(n.sprite);

        if (worn == found.end()) {
            continue;
        }
        Look &look = worn->second;

        look.worn++;
        if (std::find(look.wearers.begin(), look.wearers.end(), n.name) == look.wearers.end()) {
            look.wearers.push_back(n.name);
        }
    }
    std::vector<Look> out;

    for (auto &[sprite, look] : found) {
        look.sprite = sprite;
        out.push_back(std::move(look));
    }
    std::stable_sort(out.begin(), out.end(),
                     [](const Look &a, const Look &b) { return lower_text(a.name) < lower_text(b.name); });
    return out;
}

bool is_look(const ArtLibrary &art, int sprite)
{
    return std::ranges::any_of(art.entries,
                               [sprite](const Art &a) { return a.kind == ArtKind::Character && a.first() == sprite; });
}

bool look_matches(const Look &look, const std::string &text)
{
    const std::string want = lower_text(text);

    return want.empty() || has_text(look.name, want) || std::to_string(look.sprite) == want ||
           std::any_of(look.wearers.begin(), look.wearers.end(),
                       [&want](const std::string &who) { return has_text(who, want); });
}

std::string look_wearers(const Look &look)
{
    constexpr size_t SHOWN = 6;
    std::string out = look.worn ? "Worn by " + std::to_string(look.worn) + ": " : "Worn by nobody yet";

    for (size_t i = 0; i < look.wearers.size() && i < SHOWN; i++) {
        out += (i ? ", " : "") + look.wearers[i];
    }
    return look.wearers.size() > SHOWN ? out + "..." : out;
}
