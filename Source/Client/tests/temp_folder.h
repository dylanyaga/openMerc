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
 * The current folder is a fresh one, made under TMPDIR, while a TempFolder
 * lives: for what is written to the current folder (merc.toml, layout.toml).
 */
#ifndef OPENMERC_TEMP_FOLDER_H
#define OPENMERC_TEMP_FOLDER_H

#include <cstdlib>
#include <filesystem>
#include <string>

#include "doctest.h"

class TempFolder {
  public:
    TempFolder() : back_(std::filesystem::current_path())
    {
        std::string name = (std::filesystem::temp_directory_path() / "merc-client-test-XXXXXX").string();

        REQUIRE(mkdtemp(name.data()));
        folder_ = name;
        std::filesystem::current_path(folder_);
    }
    ~TempFolder()
    {
        std::error_code ec;

        std::filesystem::current_path(back_, ec);
        std::filesystem::remove_all(folder_, ec);
    }
    TempFolder(const TempFolder &) = delete;
    TempFolder &operator=(const TempFolder &) = delete;

  private:
    std::filesystem::path back_, folder_;
};

#endif
