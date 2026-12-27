/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A folder of sprites that a test makes itself (Common/sprite_numbers.h): in Studio's tests, Sprite Studio's and the
   server's. */
#pragma once

#include <filesystem>
#include <fstream>
#include <string>

/* Another sprite of the folder, "things/s700" if it is not named: its line in numbers.toml is there then, the file whose
   path comes back is still to be written. */
inline std::string new_sprite(const std::filesystem::path &folder, int number, std::string name = "")
{
    if (name.empty()) {
        name = "things/s" + std::to_string(number);
    }
    const std::filesystem::path file = folder / (name + ".png");

    std::filesystem::create_directories(file.parent_path());
    std::ofstream(folder / "numbers.toml", std::ios::app)
            << number << " = \"" << name.substr(0, name.find("/stand/")) << "\"\n";
    return file.string();
}
