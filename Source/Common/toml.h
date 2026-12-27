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
 * A small TOML subset for the content files (content.h): what dump-content
 * writes and load-content reads, nothing more.
 *
 * A document is "key = value" lines (a key is a bare word, or several with
 * dots between them, kept as one text: open.light) and comments (# to the
 * end of the line). Values: integers, basic strings ("..." with the
 * escapes \" \\ \n \t \uXXXX) and arrays of values (nested, over several
 * lines, a trailing comma allowed).
 *
 * Strings are byte strings: the game's text is single bytes, not UTF-8. The
 * writer escapes every byte below 0x20, 0x7f and every byte from 0x80 as
 * \u00XX, and the reader turns \u0000..ÿ back into that one byte (any
 * other UTF-8 in a string is kept as its bytes).
 */
#ifndef OPENMERC_TOML_H
#define OPENMERC_TOML_H

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

struct TomlValue {
    enum class Type {
        integer,
        string,
        array
    };

    Type type = Type::integer;
    int line = 0; /* where it begins in the text it was read from; 0: in none */
    int64_t integer = 0;
    std::string string;
    std::vector<TomlValue> array;
};

/* key, value in file order */
using TomlTable = std::vector<std::pair<std::string, TomlValue>>;

/* parses <text>; false with a message naming the line on error */
bool toml_parse(const std::string &text, TomlTable &out, std::string &err);

/* the value of <key>, or nullptr */
const TomlValue *toml_find(const TomlTable &t, const std::string &key);
/* puts it in the place of the old one, or at the end */
void toml_set(TomlTable &t, const std::string &key, const TomlValue &value);

/* "..." with the escapes above */
std::string toml_quote(const unsigned char *bytes, size_t n);
std::string toml_quote(const std::string &text);

/* what a reader of a row asks of its values */
bool toml_is_text(const TomlValue &v);
bool toml_is_number(const TomlValue &v, int64_t from, int64_t to);

#endif
