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
 * JSON (json.h).
 */
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "web/json.h"
#include "Common/quote.h"

const Json *Json::get(const std::string &key) const
{
    auto it = object.find(key);

    return type == Type::object && it != object.end() ? &it->second : nullptr;
}

std::string Json::str(const std::string &key) const
{
    const Json *v = get(key);

    return v && v->type == Type::string ? v->string : "";
}

namespace {

struct Reader {
    const std::string &s;
    size_t p = 0;
    std::string err;
    int depth = 0;

    explicit Reader(const std::string &text) : s(text)
    {}

    bool fail(const char *what)
    {
        if (err.empty()) {
            err = std::string(what) + " at byte " + std::to_string(p);
        }
        return false;
    }

    void ws()
    {
        while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) {
            p++;
        }
    }

    static void utf8(std::string &out, unsigned long c)
    {
        if (c < 0x80) {
            out += (char)c;
        } else if (c < 0x800) {
            out += (char)(0xc0 | (c >> 6));
            out += (char)(0x80 | (c & 0x3f));
        } else if (c < 0x10000) {
            out += (char)(0xe0 | (c >> 12));
            out += (char)(0x80 | ((c >> 6) & 0x3f));
            out += (char)(0x80 | (c & 0x3f));
        } else {
            out += (char)(0xf0 | (c >> 18));
            out += (char)(0x80 | ((c >> 12) & 0x3f));
            out += (char)(0x80 | ((c >> 6) & 0x3f));
            out += (char)(0x80 | (c & 0x3f));
        }
    }

    bool hex4(unsigned long &v)
    {
        if (p + 4 > s.size()) {
            return fail("short \\u escape");
        }
        std::string h = s.substr(p, 4);
        char *end;

        v = strtoul(h.c_str(), &end, 16);
        if (*end) {
            return fail("bad \\u escape");
        }
        p += 4;
        return true;
    }

    bool string(std::string &out)
    {
        p++;
        while (p < s.size() && s[p] != '"') {
            unsigned char c = (unsigned char)s[p++];

            if (c < 0x20) {
                return fail("control character in a string");
            }
            if (c != '\\') {
                out += (char)c;
                continue;
            }
            if (p >= s.size()) {
                break;
            }
            switch (s[p++]) {
            case '"':
                out += '"';
                break;
            case '\\':
                out += '\\';
                break;
            case '/':
                out += '/';
                break;
            case 'b':
                out += '\b';
                break;
            case 'f':
                out += '\f';
                break;
            case 'n':
                out += '\n';
                break;
            case 'r':
                out += '\r';
                break;
            case 't':
                out += '\t';
                break;
            case 'u': {
                unsigned long v, lo;

                if (!hex4(v)) {
                    return false;
                }
                if (v >= 0xd800 && v < 0xdc00 && p + 6 <= s.size() && s[p] == '\\' && s[p + 1] == 'u') {
                    p += 2;
                    if (!hex4(lo)) {
                        return false;
                    }
                    v = 0x10000 + ((v - 0xd800) << 10) + (lo - 0xdc00);
                }
                utf8(out, v);
                break;
            }
            default:
                return fail("unknown escape");
            }
        }
        if (p >= s.size()) {
            return fail("unterminated string");
        }
        p++;
        return true;
    }

    bool value(Json &v)
    {
        ws();
        if (p >= s.size()) {
            return fail("value expected");
        }
        if (++depth > 64) {
            return fail("nested too deeply");
        }
        bool ok = true;
        char c = s[p];

        if (c == '{') {
            v.type = Json::Type::object;
            p++;
            ws();
            if (p < s.size() && s[p] == '}') {
                p++;
            } else {
                for (;;) {
                    std::string key;
                    Json member;

                    ws();
                    if (p >= s.size() || s[p] != '"') {
                        ok = fail("key expected");
                        break;
                    }
                    if (!string(key)) {
                        ok = false;
                        break;
                    }
                    ws();
                    if (p >= s.size() || s[p] != ':') {
                        ok = fail("':' expected");
                        break;
                    }
                    p++;
                    if (!value(member)) {
                        ok = false;
                        break;
                    }
                    v.object[key] = std::move(member);
                    ws();
                    if (p < s.size() && s[p] == ',') {
                        p++;
                        continue;
                    }
                    if (p < s.size() && s[p] == '}') {
                        p++;
                        break;
                    }
                    ok = fail("',' or '}' expected");
                    break;
                }
            }
        } else if (c == '[') {
            v.type = Json::Type::array;
            p++;
            ws();
            if (p < s.size() && s[p] == ']') {
                p++;
            } else {
                for (;;) {
                    Json e;

                    if (!value(e)) {
                        ok = false;
                        break;
                    }
                    v.array.push_back(std::move(e));
                    ws();
                    if (p < s.size() && s[p] == ',') {
                        p++;
                        continue;
                    }
                    if (p < s.size() && s[p] == ']') {
                        p++;
                        break;
                    }
                    ok = fail("',' or ']' expected");
                    break;
                }
            }
        } else if (c == '"') {
            v.type = Json::Type::string;
            ok = string(v.string);
        } else if (s.compare(p, 4, "true") == 0 || s.compare(p, 5, "false") == 0) {
            v.type = Json::Type::boolean;
            v.boolean = s[p] == 't';
            p += v.boolean ? 4 : 5;
        } else if (s.compare(p, 4, "null") == 0) {
            v.type = Json::Type::null;
            p += 4;
        } else if (c == '-' || isdigit((unsigned char)c)) {
            char *end;

            v.type = Json::Type::number;
            v.number = strtod(s.c_str() + p, &end);
            if (end == s.c_str() + p) {
                ok = fail("bad number");
            }
            p = (size_t)(end - s.c_str());
        } else {
            ok = fail("unexpected character");
        }
        depth--;
        return ok;
    }
};

} // namespace

bool json_parse(const std::string &text, Json &out, std::string &err)
{
    Reader r(text);

    out = Json();
    if (!r.value(out)) {
        err = r.err;
        return false;
    }
    r.ws();
    if (r.p != text.size()) {
        err = "trailing text at byte " + std::to_string(r.p);
        return false;
    }
    return true;
}

std::string json_quote(const std::string &bytes)
{
    return quote_bytes((const unsigned char *)bytes.data(), bytes.size(), JSON_ESCAPE);
}

bool json_to_latin1(const std::string &utf8, std::string &out)
{
    out.clear();
    for (size_t i = 0; i < utf8.size(); i++) {
        unsigned char c = (unsigned char)utf8[i];

        if (c < 0x80) {
            out += (char)c;
        } else if ((c & 0xe0) == 0xc0 && i + 1 < utf8.size()) {
            unsigned int cp = ((c & 0x1f) << 6) | ((unsigned char)utf8[++i] & 0x3f);

            if (cp > 0xff) {
                return false;
            }
            out += (char)cp;
        } else {
            return false;
        }
    }
    return true;
}
