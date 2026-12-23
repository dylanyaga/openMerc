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
 * JSON text (json.h).
 */
#include <cmath>
#include <cstdio>

#include "Common/quote.h"
#include "web/json.h"

namespace {

template <class T, class F> std::string array_of(const std::vector<T> &v, F text)
{
    std::string out;

    for (const T &x : v) {
        out += (out.empty() ? "" : ",") + text(x);
    }
    return "[" + out + "]";
}

} // namespace

JsonObject &JsonObject::raw(const char *key, const std::string &value)
{
    fields_ += (fields_.empty() ? "\"" : ",\"") + std::string(key) + "\":" + value;
    return *this;
}

JsonObject &JsonObject::real(const char *key, double v)
{
    char buf[64];

    snprintf(buf, sizeof(buf), "%.4f", std::isfinite(v) ? v : 0.0);
    return raw(key, buf);
}

JsonObject &JsonObject::text(const char *key, const std::string &v)
{
    return raw(key, quote_bytes((const unsigned char *)v.data(), v.size(), JSON_ESCAPE));
}

JsonObject &JsonObject::numbers(const char *key, const std::vector<int64_t> &v)
{
    return raw(key, array_of(v, [](int64_t n) { return std::to_string(n); }));
}

JsonObject &JsonObject::objects(const char *key, const std::vector<std::string> &v)
{
    return raw(key, array_of(v, [](const std::string &s) { return s; }));
}
