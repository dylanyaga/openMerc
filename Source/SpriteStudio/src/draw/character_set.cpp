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

#include <algorithm>
#include <filesystem>
#include <iterator>

#include "Common/char_motion.h"
#include "draw/parallel.h"
#include "figure/clear_arms.h"
#include "figure/worn.h"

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
                out.push_back({m.picture + i, poses.stand, yaw, "stand", i});
            } else if (m.kind == Kind::Walk) {
                out.push_back({m.picture + i, poses.walk[at], yaw, "walk", i});
            } else if (m.kind == Kind::Turn) {
                out.push_back({m.picture + i, poses.stand, yaw + std::copysign(poses.turn[at], way), "turn", i});
            } else {
                for (int a = 0; a < ACTIONS; a++) {
                    out.push_back(
                            {m.picture + i + a * ACT_PICTURES, poses.actions[(size_t)a][at], yaw, ACTION_NAMES[a], i});
                }
            }
        }
    }
    std::sort(out.begin(), out.end(), [](const SetPicture &a, const SetPicture &b) { return a.offset < b.offset; });
    return out;
}

namespace {

/* a picture's figure: its pose, and where its arms start (clear_arms.h) */
struct Posed {
    Pose pose;
    ArmTurns arms;

    bool operator==(const Posed &) const = default;
};

/* of each motion among these pictures, where the arms start in each of its frames */
std::map<std::string, std::vector<ArmTurns>> arms_of(const Figure &figure, const PoseSet &poses,
                                                     const std::vector<const SetPicture *> &wanted, unsigned threads)
{
    std::map<std::string, std::vector<ArmTurns>> out;

    if (figure.kind == BodyKind::Spider) {
        return out;
    }
    for (const SetPicture *p : wanted) {
        if (frames_of(poses, p->motion)) {
            out[p->motion];
        }
    }
    const Figure seen = as_seen(figure);

    for_each_index(out.size(), threads, [&](size_t i) {
        auto &[motion, arms] = *std::next(out.begin(), (std::ptrdiff_t)i);
        const auto &frames = *frames_of(poses, motion);

        arms = arms_in_motion(seen, {frames.begin(), frames.end()}, motion == "walk");
    });
    return out;
}

} // namespace

std::vector<Picture> draw_pictures(const Figure &figure, const PoseSet &poses,
                                   const std::vector<const SetPicture *> &wanted, const View &view, unsigned threads)
{
    const std::map<std::string, std::vector<ArmTurns>> arms = arms_of(figure, poses, wanted, threads);
    std::vector<Posed> posed;     /* each once */
    std::vector<size_t> posed_of; /* a picture's among them */

    for (const SetPicture *p : wanted) {
        const auto motion = arms.find(p->motion);
        const Posed is = {p->pose, motion == arms.end() ? ArmTurns{} : motion->second[(size_t)p->frame]};
        const auto same = std::ranges::find(posed, is);

        posed_of.push_back((size_t)(same - posed.begin()));
        if (same == posed.end()) {
            posed.push_back(is);
        }
    }
    std::vector<Surface> surfaces(posed.size());
    std::vector<Picture> drawn(wanted.size());

    for_each_index(posed.size(), threads,
                   [&](size_t i) { surfaces[i] = figure_surface(figure, posed[i].pose, {}, posed[i].arms); });
    for_each_index(wanted.size(), threads,
                   [&](size_t i) { drawn[i] = draw_surface(surfaces[posed_of[i]], wanted[i]->yaw, view); });
    return drawn;
}

std::vector<SetPicture> chained_pictures(const PoseSet &poses)
{
    std::vector<SetPicture> out;

    for (const int facing : CHAINED_FACINGS) {
        if (poses.in_chains) {
            const int frame = (int)out.size();

            out.push_back({FIRST_CHAINED + frame, *poses.in_chains, facing_yaw(facing), IN_CHAINS, frame});
        }
    }
    return out;
}

namespace {

PictureSet draw_all(const Figure &figure, const PoseSet &poses, const std::vector<SetPicture> &all, const View &view)
{
    std::vector<const SetPicture *> wanted;
    PictureSet out;

    for (const SetPicture &p : all) {
        wanted.push_back(&p);
    }
    const std::vector<Picture> drawn = draw_pictures(figure, poses, wanted, view, cores());

    for (size_t i = 0; i < all.size(); i++) {
        out[all[i].offset] = drawn[i];
    }
    return out;
}

} // namespace

PictureSet draw_set(const Figure &figure, const PoseSet &poses, const View &view)
{
    return draw_all(figure, poses, set_pictures(poses), view);
}

PictureSet draw_chained(const Figure &figure, const PoseSet &poses)
{
    return draw_all(figure, poses, chained_pictures(poses), {});
}

bool save_set(const PictureSet &pictures, const std::string &folder, bool replace, std::string &err)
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
