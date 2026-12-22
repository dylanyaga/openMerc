/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include "app/text_file.h"

bool read_text_file(const std::string &name, std::string &text)
{
    FILE *f = fopen(name.c_str(), "rb");
    char buf[4096];
    size_t n;

    text.clear();
    if (!f) {
        return false;
    }
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        text.append(buf, n);
    }
    fclose(f);
    return true;
}

bool replace_text_file(const std::string &name, const std::function<void(FILE *)> &write)
{
    const std::string fresh = name + ".new";
    FILE *f = fopen(fresh.c_str(), "wb");

    if (!f) {
        return false;
    }
    write(f);
    const bool written = !ferror(f);

    if (fclose(f) != 0 || !written) {
        remove(fresh.c_str());
        return false;
    }
#ifdef _WIN32
    remove(name.c_str()); /* MSVCRT's rename() does not replace a file */
#endif
    return rename(fresh.c_str(), name.c_str()) == 0;
}
