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
 * The TOML subset (toml.h).
 */
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "Common/toml.h"
#include "Common/quote.h"

std::string toml_quote(const unsigned char *bytes, size_t n)
{
    return quote_bytes(bytes, n, TOML_ESCAPE);
}

std::string toml_quote(const std::string &text)
{
    return toml_quote((const unsigned char *)text.data(), text.size());
}

bool toml_is_text(const TomlValue &v)
{
    return v.type == TomlValue::Type::string;
}

bool toml_is_number(const TomlValue &v, int64_t from, int64_t to)
{
    return v.type == TomlValue::Type::integer && v.integer >= from && v.integer <= to;
}

namespace {

struct Parser {
    static constexpr int MAX_DEPTH = 32; /* the content needs 2 */

    const std::string &s;
    size_t p = 0;
    int line = 1;
    int depth = 0; /* of arrays inside arrays */
    std::string err;

    explicit Parser(const std::string &text) : s(text)
    {}

    bool fail(const std::string &what)
    {
        if (err.empty()) {
            err = "line " + std::to_string(line) + ": " + what;
        }
        return false;
    }

    /* spaces, tabs, comments; newlines too if <lines> */
    void skip(bool lines)
    {
        while (p < s.size()) {
            char c = s[p];

            if (c == ' ' || c == '\t' || c == '\r') {
                p++;
            } else if (c == '#') {
                while (p < s.size() && s[p] != '\n') {
                    p++;
                }
            } else if (c == '\n' && lines) {
                p++;
                line++;
            } else {
                break;
            }
        }
    }

    bool string(std::string &out)
    {
        p++; /* the opening quote */
        while (p < s.size() && s[p] != '"') {
            char c = s[p++];

            if (c == '\n') {
                return fail("a string ends at the end of the line");
            }
            if (c != '\\') {
                out += c;
                continue;
            }
            if (p >= s.size()) {
                break;
            }
            c = s[p++];
            switch (c) {
            case '"':
                out += '"';
                break;
            case '\\':
                out += '\\';
                break;
            case 'n':
                out += '\n';
                break;
            case 't':
                out += '\t';
                break;
            case 'r':
                out += '\r';
                break;
            case 'u': {
                if (p + 4 > s.size()) {
                    return fail("short \\u escape");
                }
                std::string hex = s.substr(p, 4);
                char *end;
                long v = strtol(hex.c_str(), &end, 16);

                if (*end || v < 0) {
                    return fail("bad \\u escape");
                }
                p += 4;
                if (v <= 0xff) {
                    out += (char)v; /* a byte */
                } else if (v < 0x800) {
                    out += (char)(0xc0 | (v >> 6));
                    out += (char)(0x80 | (v & 0x3f));
                } else {
                    out += (char)(0xe0 | (v >> 12));
                    out += (char)(0x80 | ((v >> 6) & 0x3f));
                    out += (char)(0x80 | (v & 0x3f));
                }
                break;
            }
            default:
                return fail(std::string("unknown escape \\") + c);
            }
        }
        if (p >= s.size()) {
            return fail("a string is not closed");
        }
        p++; /* the closing quote */
        return true;
    }

    bool value(TomlValue &v)
    {
        skip(false);
        if (p >= s.size()) {
            return fail("a value is missing");
        }
        v.line = line;
        if (s[p] == '"') {
            v.type = TomlValue::Type::string;
            return string(v.string);
        }
        if (s[p] == '[') {
            v.type = TomlValue::Type::array;
            p++;
            if (++depth > MAX_DEPTH) { /* value() calls itself per level: a damaged file must not end the stack */
                return fail("arrays are nested too deeply");
            }
            for (;;) {
                skip(true);
                if (p < s.size() && s[p] == ']') {
                    p++;
                    depth--;
                    return true;
                }
                TomlValue e;

                if (!value(e)) {
                    return false;
                }
                v.array.push_back(std::move(e));
                skip(true);
                if (p < s.size() && s[p] == ',') {
                    p++;
                } else if (p < s.size() && s[p] == ']') {
                    continue;
                } else {
                    return fail("expected , or ] in an array");
                }
            }
        }
        if (s[p] == '-' || s[p] == '+' || isdigit((unsigned char)s[p])) {
            size_t start = p;

            p++;
            while (p < s.size() && (isdigit((unsigned char)s[p]) || s[p] == '_')) {
                p++;
            }
            std::string num;
            for (size_t i = start; i < p; i++) {
                if (s[i] != '_') {
                    num += s[i];
                }
            }
            v.type = TomlValue::Type::integer;
            v.integer = strtoll(num.c_str(), nullptr, 10);
            return true;
        }
        return fail("expected a number, a string or an array");
    }

    bool document(TomlTable &out)
    {
        for (;;) {
            skip(true);
            if (p >= s.size()) {
                return true;
            }
            size_t start = p;

            const auto in_a_word = [this](size_t i) {
                return i < s.size() && (isalnum((unsigned char)s[i]) || s[i] == '_' || s[i] == '-');
            };

            while (in_a_word(p) || (p > start && s[p - 1] != '.' && s[p] == '.' && in_a_word(p + 1))) {
                p++;
            }
            if (p == start) {
                return fail("expected a key");
            }
            std::string key = s.substr(start, p - start);

            skip(false);
            if (p >= s.size() || s[p] != '=') {
                return fail("expected = after " + key);
            }
            p++;
            TomlValue v;

            if (!value(v)) {
                return false;
            }
            if (toml_find(out, key)) {
                return fail(key + " is set twice");
            }
            out.push_back({key, std::move(v)});
            skip(false);
            if (p < s.size() && s[p] != '\n') {
                return fail("unexpected text after the value of " + key);
            }
        }
    }
};

} // namespace

bool toml_parse(const std::string &text, TomlTable &out, std::string &err)
{
    Parser ps(text);

    out.clear();
    if (!ps.document(out)) {
        err = ps.err;
        return false;
    }
    return true;
}

const TomlValue *toml_find(const TomlTable &t, const std::string &key)
{
    for (const auto &kv : t) {
        if (kv.first == key) {
            return &kv.second;
        }
    }
    return nullptr;
}

void toml_set(TomlTable &t, const std::string &key, const TomlValue &value)
{
    for (auto &kv : t) {
        if (kv.first == key) {
            kv.second = value;
            return;
        }
    }
    t.emplace_back(key, value);
}
