/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The checks of whatever reads a figure's or a pose set's file. */
#ifndef FIGURES_CHECK_H
#define FIGURES_CHECK_H

#include <cstddef>
#include <string>
#include <vector>

#include "Common/toml.h"

using Values = std::vector<TomlValue>;

/* what a reader found wrong; every check goes through it, so the first mistake is the one that is told */
class Check {
  public:
    explicit Check(std::string &to) : err(to)
    {
        err.clear();
    }
    bool good() const
    {
        return err.empty();
    }
    void wrong(const std::string &what);
    /* a number from least to most, which the file gives in this many parts of one */
    double number(const TomlValue &v, double least, double most, const std::string &what, int parts = 10);
    int whole(const TomlValue &v, int least, int most, const std::string &what);
    /* a whole number up to `most`, as a value that can also lie between two while it is searched for */
    double count(const TomlValue &v, int most, const std::string &what);
    std::string text(const TomlValue &v, const std::string &what);
    /* a list of `least` or more, up to `most`; else an empty one */
    const Values &list(const TomlValue &v, size_t least, size_t most, const std::string &what);
    /* the word's place among `count` words */
    int word(const TomlValue &v, const char *const *words, int count, const std::string &what);

  private:
    std::string &err;
};

#endif
