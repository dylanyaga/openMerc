/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/stage_view.h"

#include <algorithm>
#include <cmath>

#include "app/widgets.h"

namespace {

/* what the character stands on: the game's floors, a few pictures each */
struct Floor {
    const char *name;
    std::vector<std::string> pictures;
};
std::vector<std::string> numbered(const std::string &sprite, const std::vector<int> &pictures)
{
    std::vector<std::string> out;

    for (const int n : pictures) {
        out.push_back(sprite + "." + std::to_string(n));
    }
    return out;
}
const std::vector<Floor> &floors()
{
    static const std::vector<Floor> all = {{"Grass", numbered("ground/grass", {1, 2, 4})},
                                           {"Cobblestones", numbered("ground/street", {1, 2, 3, 4, 5, 6, 7, 8})},
                                           {"Wood", numbered("ground/parquet_red", {1, 2, 3, 4, 5, 7, 8, 9})},
                                           {"Stone", {"ground/grey"}},
                                           {"None", {}}};
    return all;
}

/* the middle of a tile in a character's picture */
constexpr float FOOT_X = PICTURE_SIZE / 2.f, FOOT_Y = 57;

/* a character's picture, his feet at `centre`, with a name below it or nullptr */
void person(ImTextureID picture, ImVec2 centre, float zoom, const char *name)
{
    ImDrawList *d = ImGui::GetWindowDrawList();
    const ImVec2 at(centre.x - FOOT_X * zoom, centre.y - FOOT_Y * zoom);

    {
        const Sharp sharp(d);

        d->AddImage(picture, at, ImVec2(at.x + PICTURE_SIZE * zoom, at.y + PICTURE_SIZE * zoom));
    }
    if (name) {
        const ImVec2 size = ImGui::CalcTextSize(name);
        const ImVec2 text(centre.x - size.x / 2, centre.y + 9 * zoom);

        d->AddRectFilled(ImVec2(text.x - 6, text.y - 3), ImVec2(text.x + size.x + 6, text.y + size.y + 3),
                         IM_COL32(0, 0, 0, 170), 4);
        d->AddText(text, IM_COL32_WHITE, name);
    }
}

} // namespace

void StageView::floor_menu()
{
    for (size_t i = 0; i < floors().size(); i++) {
        if (ImGui::MenuItem(floors()[i].name, nullptr, floor == (int)i)) {
            floor = (int)i;
        }
    }
}

/* the floor all over the stage, a tile's middle at `centre` */
void StageView::ground(ImVec2 centre, float zoom, Textures &textures) const
{
    const std::vector<std::string> &tiles = floors()[(size_t)floor].pictures;
    ImDrawList *d = ImGui::GetWindowDrawList();
    const ImVec2 a = d->GetClipRectMin(), b = d->GetClipRectMax();
    const Sharp sharp(d);
    const int reach = tiles.empty() ? -1 : 2 + (int)(std::max(b.x - a.x, 2 * (b.y - a.y)) / (32 * zoom));

    for (int x = -reach; x <= reach; x++) {
        for (int y = -reach; y <= reach; y++) {
            const ImVec2 at(centre.x + ((float)(16 * (x + y)) - 16) * zoom,
                            centre.y + ((float)(8 * (x - y)) - 24) * zoom);
            const ImVec2 end(at.x + 32 * zoom, at.y + 32 * zoom);

            if (end.x < a.x || at.x > b.x || end.y < a.y || at.y > b.y) {
                continue;
            }
            const auto pick = (size_t)((unsigned)(x * 7 + y * 13 + 1000) % tiles.size());

            d->AddImage(textures.sprite(tiles[pick]).id, at, end);
        }
    }
}

/* him on the floor, as large as there is room for, and beside him the original */
void StageView::both(const std::string &name, const Picture *original, Textures &textures)
{
    const ImVec2 at = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
    const float zoom = std::max(1.f, std::floor(std::min(size.y / 78, size.x / (original ? 104.f : 64.f))));
    const float apart = original ? 24 * zoom : 0;
    const ImVec2 centre(std::floor(at.x + size.x / 2), std::floor(at.y + (size.y + 46 * zoom) / 2));
    const ImVec2 his(centre.x - apart, centre.y);

    ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), PICTURE_BACK);
    ground(his, zoom, textures);
    if (original) {
        person(textures.in_place("original", *original), ImVec2(centre.x + apart, centre.y), zoom, "Original");
    }
    person(textures.in_place("large", pictures.at(stage.picture())), his, zoom, original ? name.c_str() : nullptr);
}

/* him as large as in the game; `right`: the upper right corner of the box around him */
void StageView::small(ImVec2 right, Textures &textures)
{
    constexpr const char *TEXT = "Actual size";
    const float wide = ImGui::CalcTextSize(TEXT).x + 6;
    const ImVec2 corner(right.x - wide, right.y);
    ImDrawList *d = ImGui::GetWindowDrawList();

    d->AddRectFilled(corner, ImVec2(right.x, corner.y + 84), IM_COL32(0, 0, 0, 150), 4);
    person(textures.in_place("small", pictures.at(stage.picture())),
           ImVec2(std::floor(corner.x + wide / 2), corner.y + 59), 1, nullptr);
    d->AddText(ImVec2(corner.x + 3, corner.y + 68), IM_COL32(200, 200, 210, 255), TEXT);
}

/* says so if he reaches over the edge of one of these pictures */
void StageView::cut_off(const std::vector<int> &shown, ImVec2 at)
{
    int lost = 0;

    for (const int picture : shown) {
        lost = std::max(lost, pictures.at(picture).lost);
    }
    if (!lost) {
        return;
    }
    const std::string text = "Cut off at the edge: " + std::to_string(lost) + (lost == 1 ? " pixel" : " pixels");
    const ImVec2 size = ImGui::CalcTextSize(text.c_str());
    ImDrawList *d = ImGui::GetWindowDrawList();

    d->AddRectFilled(at, ImVec2(at.x + size.x + 12, at.y + size.y + 8), IM_COL32(0, 0, 0, 190), 4);
    d->AddText(ImVec2(at.x + 6, at.y + 4), ImGui::GetColorU32(BAD), text.c_str());
}

void StageView::motions(bool in_chains)
{
    for (int i = 0; i < STAGE_MOTION_COUNT; i++) {
        if (i == STAGE_IN_CHAINS && !in_chains) {
            continue;
        }
        if (i > 0) {
            ImGui::SameLine(0, 4);
        }
        if (choice(STAGE_MOTIONS[i].name, stage.motion == i)) {
            stage.motion = i;
        }
    }
    if (ImGui::Button(stage.playing ? "Pause" : "Play", ImVec2(60, 0))) {
        stage.playing = !stage.playing;
    }
    help("Space");
    ImGui::SameLine();
    if (ImGui::ArrowButton("##back", ImGuiDir_Left)) {
        stage.step(-1);
    }
    help("Previous frame (Left arrow)");
    ImGui::SameLine(0, 2);
    if (ImGui::ArrowButton("##on", ImGuiDir_Right)) {
        stage.step(1);
    }
    help("Next frame (Right arrow)");
    ImGui::SameLine();

    float speed = (float)(stage.speed * 100);

    ImGui::SetNextItemWidth(140);
    if (ImGui::SliderFloat("##speed", &speed, 10, 200, "Speed %.0f%%")) {
        stage.speed = speed / 100;
    }
}

/* the same motion seen from every side; a click shows that one large */
void StageView::ways(Textures &textures)
{
    const float room = ImGui::GetContentRegionAvail().x / (float)std::size(STAGE_FACINGS) - 6;
    const float zoom = room >= 88 ? 2 : 1;
    const ImVec2 size(44 * zoom, 62 * zoom);
    bool first = true;

    for (const int way : STAGE_FACINGS) {
        if (!has_facing(stage.motion, way)) {
            continue;
        }
        if (!first) {
            ImGui::SameLine(0, 6);
        }
        first = false;
        const std::string place = "way " + std::to_string(way);

        if (picture_button(place.c_str(), textures.in_place(place, pictures.at(stage.picture(way))), size,
                           motion_pictures(stage.motion, stage.facing) == motion_pictures(stage.motion, way),
                           cut_between(10, 2, 54, PICTURE_SIZE))) {
            stage.facing = way;
        }
    }
}

void StageView::show(const Document &document, const PictureSet &original, Textures &textures)
{
    const bool in_chains = document.poses().in_chains.has_value();
    const float below = 2 * ImGui::GetFrameHeightWithSpacing() + 124 + 12;
    std::vector<int> shown;

    if (stage.motion == STAGE_IN_CHAINS && !in_chains) { /* the one before was in chains */
        stage.motion = 0;
    }
    for (const int way : STAGE_FACINGS) {
        if (has_facing(stage.motion, way)) {
            shown.push_back(stage.picture(way));
        }
    }
    shown.push_back(stage.picture());
    pictures.follow(document);
    pictures.want(shown);

    if (ImGui::BeginChild("stage", ImVec2(0, -below))) {
        const ImVec2 at = ImGui::GetWindowPos();
        const auto beside = original.find(stage.picture());

        both(document.figure().name, beside == original.end() ? nullptr : &beside->second, textures);
        small(ImVec2(at.x + ImGui::GetWindowSize().x - 10, at.y + 10), textures);
        cut_off(shown, ImVec2(at.x + 10, at.y + 10));
    }
    ImGui::EndChild();
    motions(in_chains);
    ways(textures);
}
