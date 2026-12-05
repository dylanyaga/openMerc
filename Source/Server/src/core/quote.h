/*
 * Bytes as a quoted string (quote.cpp): " and \ escaped, control and high
 * bytes as \u00XX. Each format says how it writes the escape: JSON (web/)
 * in lowercase hex, TOML (storage/, content/) in uppercase.
 */
#ifndef OPENMERC_QUOTE_H
#define OPENMERC_QUOTE_H

#include <stddef.h>

#include <string>

class Quoter {
  public:
    /* the n bytes, in quotes */
    std::string quote(const unsigned char *bytes, size_t n) const;

  protected:
    ~Quoter() = default;
    /* the printf format of an escaped byte */
    virtual const char *escape_format() const = 0;
};

class JsonQuoter final : public Quoter {
  protected:
    const char *escape_format() const override
    {
        return "\\u%04x";
    }
};

class TomlQuoter final : public Quoter {
  protected:
    const char *escape_format() const override
    {
        return "\\u%04X";
    }
};

#endif
