/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/check.h"

#include <sstream>

void Check::wrong(const std::string &what)
{
    if (good()) {
        err = what;
    }
}

double Check::number(const TomlValue &v, double least, double most, const std::string &what, int parts)
{
    const double n = (double)v.integer / parts;

    if (v.type != TomlValue::Type::integer || n < least || n > most) {
        std::ostringstream range;

        range << what << " must be a number from " << least * parts << " to " << most * parts;
        wrong(range.str());
        return 0;
    }
    return n;
}

int Check::whole(const TomlValue &v, int least, int most, const std::string &what)
{
    return (int)number(v, least, most, what, 1);
}

double Check::count(const TomlValue &v, int most, const std::string &what)
{
    return number(v, 0, most, what, 1);
}

std::string Check::text(const TomlValue &v, const std::string &what)
{
    if (v.type != TomlValue::Type::string || v.string.empty()) {
        wrong(what + " must be text");
    }
    return v.string;
}

const Values &Check::list(const TomlValue &v, size_t least, size_t most, const std::string &what)
{
    static const Values none;

    if (v.type != TomlValue::Type::array || v.array.size() < least || v.array.size() > most) {
        wrong(what + " must be a list of " + std::to_string(least) +
              (most > least ? " to " + std::to_string(most) : "") + " items");
        return none;
    }
    return v.array;
}

int Check::word(const TomlValue &v, const char *const *words, int count, const std::string &what)
{
    for (int i = 0; v.type == TomlValue::Type::string && i < count; i++) {
        if (v.string == words[i]) {
            return i;
        }
    }
    wrong(what + " is unknown: " + v.string);
    return 0;
}
