/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figures_test.h"

#include "Common/find_folder.h"

namespace fs = std::filesystem;

namespace {

/* started from another folder, until the case is over */
struct Elsewhere {
    fs::path before = fs::current_path();

    explicit Elsewhere(const fs::path &dir)
    {
        fs::current_path(dir);
    }
    ~Elsewhere()
    {
        fs::current_path(before);
    }
    Elsewhere(const Elsewhere &) = delete;
    Elsewhere &operator=(const Elsewhere &) = delete;
};

} // namespace

TEST_CASE("a folder beside the program is found from wherever it was started")
{
    const Scratch s;
    const std::string here = find_folder(".", "nowhere");

    CHECK(fs::path(here).is_absolute());
    CHECK(fs::exists(fs::path(here) / "run-tests"));
    const Elsewhere away(s.dir);

    CHECK(find_folder(".", "nowhere") == here);
}

TEST_CASE("else a folder where it was started, else the name of the one that is missing")
{
    const Scratch s;

    fs::create_directory(s.dir / "Resources");
    const Elsewhere away(s.dir);

    CHECK(fs::equivalent(find_folder("no such folder", "Resources"), s.dir / "Resources"));
    CHECK(fs::path(find_folder("no such folder", "Resources")).is_absolute());
    CHECK(find_folder("no such folder", "nowhere").ends_with("no such folder"));
}
