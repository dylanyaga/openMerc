#include "world/map_flags.h"

const std::vector<FlagInfo> &map_flag_table()
{
    static const std::vector<FlagInfo> table = {
            {0, "MOVEBLOCK", "nobody can walk here"},
            {1, "SIGHTBLOCK", "blocks the line of sight"},
            {2, "INDOORS", "indoors (no weather, no daylight)"},
            {3, "UWATER", "under water"},
            {4, "NOLAG", "no lag compensation here"},
            {5, "NOMONST", "monsters do not come here"},
            {6, "BANK", "bank: depot access"},
            {7, "TAVERN", "tavern: players may log out here"},
            {8, "NOMAGIC", "no magic"},
            {9, "DEATHTRAP", "death trap"},
            {11, "ARENA", "arena"},
            {13, "NOEXPIRE", "items lying here do not expire"},
            {14, "NOFIGHT", "no fighting"},
    };
    return table;
}

std::string flag_names(uint32_t flags)
{
    std::string s;

    for (int bit = 0; bit < 32; bit++) {
        if (!(flags & (1u << bit))) {
            continue;
        }
        const char *name = nullptr;

        for (const FlagInfo &f : map_flag_table()) {
            if (f.bit == bit) {
                name = f.name;
            }
        }
        if (!s.empty()) {
            s += ", ";
        }
        s += name ? std::string(name) : "bit " + std::to_string(bit);
    }
    return s;
}
