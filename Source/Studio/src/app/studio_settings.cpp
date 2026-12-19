/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/studio_settings.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "Common/toml.h"

namespace fs = std::filesystem;

namespace {

float panel_value(const TomlTable &t, const char *key, float fallback, float lo)
{
    const TomlValue *v = toml_find(t, key);

    if (!v || v->type != TomlValue::Type::integer) {
        return fallback;
    }
    return std::clamp((float)v->integer, lo, MAX_PANEL);
}

} // namespace

StudioSettings load_settings(const std::string &path)
{
    StudioSettings s;
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;
    TomlTable table;
    std::string err;

    if (path.empty() || !in) {
        return s;
    }
    text << in.rdbuf();
    if (!toml_parse(text.str(), table, err)) {
        return s;
    }
    s.left_panel = panel_value(table, "left_panel", s.left_panel, MIN_LEFT_PANEL);
    s.right_panel = panel_value(table, "right_panel", s.right_panel, MIN_RIGHT_PANEL);
    return s;
}

bool save_settings(const std::string &path, const StudioSettings &s)
{
    if (path.empty()) {
        return false;
    }
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);

        out << "# Studio's own settings (the widths of the side panels, in pixels)\n"
            << "left_panel = " << (long long)(s.left_panel + 0.5f) << "\n"
            << "right_panel = " << (long long)(s.right_panel + 0.5f) << "\n";
        if (!out.good()) {
            std::error_code ignore;

            fs::remove(tmp, ignore);
            return false;
        }
    }
    std::error_code ec;

    fs::rename(tmp, path, ec);
    if (ec) {
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}
