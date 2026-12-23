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
 * JSON text for the web API: an object built field by field, and a list of them.
 */
#ifndef OPENMERC_JSON_H
#define OPENMERC_JSON_H

#include <cstdint>
#include <string>
#include <vector>

class JsonObject {
  public:
    JsonObject &integer(const char *key, int64_t v)
    {
        return raw(key, std::to_string(v));
    }
    /* with four decimals */
    JsonObject &real(const char *key, double v);
    JsonObject &yes(const char *key, bool v)
    {
        return raw(key, v ? "true" : "false");
    }
    JsonObject &null(const char *key)
    {
        return raw(key, "null");
    }
    /* the game's single-byte text: bytes from 0x80 on are taken as Latin-1 */
    JsonObject &text(const char *key, const std::string &v);
    JsonObject &numbers(const char *key, const std::vector<int64_t> &v);
    JsonObject &objects(const char *key, const std::vector<std::string> &v);

    std::string str() const
    {
        return "{" + fields_ + "}";
    }

  private:
    JsonObject &raw(const char *key, const std::string &value);
    std::string fields_;
};

#endif
