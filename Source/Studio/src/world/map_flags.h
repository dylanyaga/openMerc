/* The map's built-in flag bits (Server/src/core/data.h MF_*): names for the editor. */
#ifndef STUDIO_MAP_FLAGS_H
#define STUDIO_MAP_FLAGS_H

#include <cstdint>
#include <string>
#include <vector>

struct FlagInfo {
    int bit;
    const char *name;
    const char *meaning;
};

/* the named bits in order */
const std::vector<FlagInfo> &map_flag_table();

/* "MOVEBLOCK, INDOORS, bit 12": the set bits of a tile's flags */
std::string flag_names(uint32_t flags);

#endif
