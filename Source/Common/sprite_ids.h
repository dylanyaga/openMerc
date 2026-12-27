/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The content files name their sprites (Server/content: sprite = "characters/templar_m"); the programs count them. This
   is the way from one to the other: for the records, and for the map, whose files hold numbers of their own with a
   legend that says what each stands for. */
#ifndef OPENMERC_COMMON_SPRITE_IDS_H
#define OPENMERC_COMMON_SPRITE_IDS_H

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "Common/content_text.h"
#include "Common/record_fields.h"
#include "Common/toml.h"

class NumberedSprites;

/* what a program calls its sprites */
struct SpriteIds {
    std::function<std::string(int)> name;           /* "": none has the number */
    std::function<int(const std::string &)> number; /* 0: there is no such sprite */
};
/* those of a folder, which must stay where it is while this is in use. A sprite has the one name its line in the file of
   numbers has: "things/torch.lit", not also "things/torch". */
SpriteIds ids_in(const NumberedSprites &sprites);

/* A record as its file has it, of one as the program has it: names for the numbers of its sprites, "" for 0. False, with
   the reason, if a number has no name: it stays a number then, and the others are done all the same. */
bool sprites_to_names(TomlTable &t, const RecordField *fs, size_t n, const SpriteIds &ids, std::string &err);
/* the other way; false with the line and the reason */
bool sprites_to_numbers(TomlTable &t, const RecordField *fs, size_t n, const SpriteIds &ids, std::string &err);

/* map/legend.toml: 551 = "ground/grass.1". The numbers are the map files' own; a program gives the sprites
   others. */
using MapLegend = std::map<int, std::string>;
inline constexpr const char *MAP_LEGEND_FILE = "legend.toml";
std::string legend_toml(const MapLegend &legend);
bool legend_from_toml(const TomlTable &t, MapLegend &legend, std::string &err);

/* the program's numbers for those of the map's files */
class MapReader {
  public:
    /* false: a line names no sprite */
    bool use(const MapLegend &legend, const SpriteIds &ids, std::string &err);
    /* the tiles of a file, in place; false if the legend lacks one of its numbers */
    bool translate(std::vector<ChunkTile> &tiles, std::string &err) const;

  private:
    std::vector<int> number_; /* by the files' */
};

/* the files' numbers for the program's, and the legend that goes with them */
class MapWriter {
  public:
    /* `used`: the program's numbers of all the sprites on the map. One that the files have a number for, by `was`, keeps
       it, so files that do not change stay right; a new one has the program's if that is free, else the lowest that is.
       False: one has no name. */
    bool use(const std::vector<int> &used, const MapLegend &was, const SpriteIds &ids, std::string &err);
    ChunkTile translate(ChunkTile tile) const;
    const MapLegend &legend() const
    {
        return legend_;
    }

  private:
    MapLegend legend_;
    std::map<int, int> number_; /* by the program's */
};

/* The text of a content file after a sprite got another name: `from` and its pictures (from.lit.2) are called `to`. A
   text in quotes that begins like a sprite's path is one, whatever file it stands in. */
std::string rename_in_text(const std::string &text, const std::string &from, const std::string &to);

#endif
