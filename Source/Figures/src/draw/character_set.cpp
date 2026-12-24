/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "draw/character_set.h"

#include <atomic>
#include <filesystem>
#include <thread>
#include <algorithm>

#include "Common/char_motion.h"

namespace fs = std::filesystem;

double facing_yaw(int facing)
{
    /* the map's x goes to the lower right of the screen, its y to the upper right */
    switch (facing) {
    case DX_RIGHT:
        return -45;
    case DX_RIGHTDOWN:
        return 0;
    case DX_DOWN:
        return 45;
    case DX_LEFTDOWN:
        return 90;
    case DX_LEFT:
        return 135;
    case DX_LEFTUP:
        return 180;
    case DX_UP:
        return 225;
    default: /* DX_RIGHTUP */
        return 270;
    }
}

std::vector<SetPicture> set_pictures(const PoseSet &poses)
{
    using Kind = CharMotion::Kind;
    std::vector<SetPicture> out;

    for (const CharMotion &m : CHAR_MOTIONS) {
        const double yaw = facing_yaw(m.from), way = std::remainder(facing_yaw(m.to) - yaw, 360); /* a turn's */

        for (int i = 0; i < m.pictures; i++) {
            const size_t at = (size_t)i;

            if (m.kind == Kind::Stand) {
                out.push_back({m.picture + i, poses.stand, yaw});
            } else if (m.kind == Kind::Walk) {
                out.push_back({m.picture + i, poses.walk[at], yaw});
            } else if (m.kind == Kind::Turn) {
                out.push_back({m.picture + i, poses.stand, yaw + std::copysign(poses.turn[at], way)});
            } else {
                for (int a = 0; a < ACTIONS; a++) {
                    out.push_back({m.picture + i + a * ACT_PICTURES, poses.actions[(size_t)a][at], yaw});
                }
            }
        }
    }
    std::sort(out.begin(), out.end(), [](const SetPicture &a, const SetPicture &b) { return a.offset < b.offset; });
    return out;
}

std::map<int, Picture> draw_set(const Figure &figure, const PoseSet &poses, const View &view)
{
    const std::vector<SetPicture> wanted = set_pictures(poses);
    std::vector<Picture> drawn(wanted.size());
    std::atomic<size_t> next = 0;
    std::map<int, Picture> out;

    {
        std::vector<std::jthread> workers;

        for (unsigned i = 0; i < std::max(1u, std::thread::hardware_concurrency()); i++) {
            workers.emplace_back([&] {
                for (size_t k = next++; k < wanted.size(); k = next++) {
                    drawn[k] = draw_figure(figure, wanted[k].pose, wanted[k].yaw, view);
                }
            });
        }
    }
    for (size_t k = 0; k < wanted.size(); k++) {
        out[wanted[k].offset] = drawn[k];
    }
    return out;
}

bool save_set(const std::map<int, Picture> &pictures, const std::string &folder, bool replace, std::string &err)
{
    std::error_code ec;
    const auto file = [&folder](int offset) {
        char name[16];

        snprintf(name, sizeof(name), "%03d.png", offset);
        return fs::path(folder) / name;
    };

    for (const auto &[offset, picture] : pictures) {
        if (!replace && fs::exists(file(offset), ec)) {
            err = file(offset).string() + ": already exists";
            return false;
        }
    }
    fs::create_directories(folder, ec);
    for (const auto &[offset, picture] : pictures) {
        if (!save_png(picture, file(offset).string(), err)) {
            return false;
        }
    }
    return true;
}
