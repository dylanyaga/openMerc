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
 * A small JSON reader/writer for the admin API's request bodies (the
 * public API writes its JSON by hand in web_api.cpp).
 */
#ifndef OPENMERC_JSON_H
#define OPENMERC_JSON_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct Json {
    enum class Type {
        null,
        boolean,
        number,
        string,
        array,
        object
    };

    Type type = Type::null;
    bool boolean = false;
    double number = 0;
    std::string string;
    std::vector<Json> array;
    std::map<std::string, Json> object;

    const Json *get(const std::string &key) const; /* an object's member, or nullptr */
    std::string str(const std::string &key) const; /* a string member, or "" */
};

/* parses <text>; false with a message on error (trailing garbage too) */
bool json_parse(const std::string &text, Json &out, std::string &err);

/* "..." with JSON escapes; bytes from 0x80 are taken as Latin-1 (\u00XX),
   as the game's text is single bytes */
std::string json_quote(const std::string &bytes);

/* a string from JSON back to the game's bytes: code points up to 0xff
   become that byte; false if there is a character beyond Latin-1 */
bool json_to_latin1(const std::string &utf8, std::string &out);

#endif
