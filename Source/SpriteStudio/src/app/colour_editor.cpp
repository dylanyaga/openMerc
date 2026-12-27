/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/colour_editor.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "app/widgets.h"

namespace {

/* how a surface takes the light, by what people call it */
struct Finish {
    const char *name;
    double ambient, diffuse, shine, sharpness;
};
constexpr Finish SKIN = {"Skin", 29, 86, 17, 9}, HAIR = {"Hair", 52, 36, 10, 9}, FUR = {"Fur", 26, 70, 10, 7},
                 METAL = {"Metal", 12, 65, 61, 12};
constexpr Finish FINISHES[] = {
        SKIN,  {"Cloth", 34, 62, 4, 6},          {"Leather", 32, 52, 12, 14}, {"Shiny leather", 8, 7, 108, 22},
        METAL, {"Bright metal", 25, 70, 40, 10}, {"Wood", 22, 62, 14, 6},     HAIR,
        FUR};

void finish(Material &m, const Finish &f)
{
    m = {m.name, m.colour, f.ambient, f.diffuse, f.shine, f.sharpness, m.grain, m.pattern, m.marked};
}

/* ready colours, a row for each kind of thing */
struct Paint {
    const char *name;
    Colour colour;
};
struct Paints {
    const char *kind;
    const Finish *finish; /* the surface that goes with them, or nullptr: it stays as it is */
    std::vector<Paint> colours;
};
const std::vector<Paints> &paints()
{
    static const std::vector<Paints> all = {{"Skin",
                                             &SKIN,
                                             {{"Pale skin", {236, 196, 176}},
                                              {"Light skin", {213, 157, 136}},
                                              {"Tanned skin", {188, 128, 96}},
                                              {"Brown skin", {146, 94, 66}},
                                              {"Dark skin", {96, 60, 44}},
                                              {"Green skin", {112, 148, 76}},
                                              {"Grey skin", {150, 156, 148}},
                                              {"Blue skin", {112, 142, 186}}}},
                                            {"Hair",
                                             &HAIR,
                                             {{"Black hair", {44, 38, 40}},
                                              {"Dark brown hair", {84, 54, 36}},
                                              {"Brown hair", {128, 80, 46}},
                                              {"Red hair", {158, 54, 26}},
                                              {"Ginger hair", {204, 98, 36}},
                                              {"Blond hair", {226, 184, 92}},
                                              {"Grey hair", {146, 146, 150}},
                                              {"White hair", {226, 226, 232}}}},
                                            {"Fur",
                                             &FUR,
                                             {{"Brown fur", {166, 136, 100}},
                                              {"Dark fur", {104, 78, 58}},
                                              {"Black fur", {58, 52, 54}},
                                              {"Grey fur", {150, 148, 146}},
                                              {"Red fur", {176, 98, 52}},
                                              {"White fur", {228, 226, 220}}}},
                                            {"Cloth",
                                             nullptr,
                                             {{"White", {224, 220, 210}},
                                              {"Black", {52, 50, 56}},
                                              {"Red", {176, 38, 40}},
                                              {"Orange", {222, 116, 40}},
                                              {"Yellow", {220, 190, 70}},
                                              {"Green", {58, 124, 62}},
                                              {"Blue", {54, 84, 170}},
                                              {"Purple", {110, 60, 150}},
                                              {"Brown", {116, 78, 48}}}},
                                            {"Metal",
                                             &METAL,
                                             {{"Steel", {150, 154, 170}},
                                              {"Dark iron", {92, 94, 106}},
                                              {"Bronze", {170, 116, 66}},
                                              {"Gold", {222, 178, 70}}}}};
    return all;
}

void surface(Material &m)
{
    static constexpr const char *PATTERN_LABELS[PATTERNS] = {"Plain", "Stripes", "Spots", "Scales", "Fur"};
    const auto is_like = [&](const Finish &s) {
        return m.ambient == s.ambient && m.diffuse == s.diffuse && m.shine == s.shine && m.sharpness == s.sharpness;
    };
    const auto now = std::ranges::find_if(FINISHES, is_like);
    const auto slider = [](const char *name, double &value, float least, float most, const char *tip) {
        float v = (float)value;

        ImGui::SetNextItemWidth(130);
        if (ImGui::SliderFloat(name, &v, least, most, "%.0f")) {
            value = std::round(v);
        }
        help(tip);
    };

    ImGui::SeparatorText("Surface");
    label("Material", 68);
    ImGui::SetNextItemWidth(130);
    if (ImGui::BeginCombo("##surface", now == std::end(FINISHES) ? "Custom" : now->name)) {
        for (const Finish &s : FINISHES) {
            if (ImGui::Selectable(s.name, is_like(s))) {
                finish(m, s);
            }
        }
        ImGui::EndCombo();
    }
    help("What it looks like it is made of. The colour stays the same.");
    label("Pattern", 68);
    ImGui::SetNextItemWidth(130);
    if (ImGui::BeginCombo("##pattern", PATTERN_LABELS[(size_t)m.pattern])) {
        for (int i = 0; i < PATTERNS; i++) {
            if (ImGui::Selectable(PATTERN_LABELS[i], (int)m.pattern == i)) {
                m.pattern = (Pattern)i;
                m.marked = m.marked ? m.marked : 35; /* so that it shows at once */
            }
        }
        ImGui::EndCombo();
    }
    help("Stripes, spots or scales, for skin or cloth. Fur adds tufts and a ragged edge.");
    if (m.pattern != Pattern::Plain) {
        slider("Strength", m.marked, 0, 80, "How dark the pattern is");
    }
    if (ImGui::TreeNode("Advanced")) {
        slider("Shade", m.ambient, 0, 100, "Brightness where no light falls");
        slider("Light", m.diffuse, 0, 120, "Added brightness where light falls");
        slider("Shine", m.shine, 0, 150, "Brightness of the highlight");
        slider("Sharpness", m.sharpness, 1, 60, "Low: a wide, soft highlight. High: a small, hard one.");
        slider("Grain", m.grain, 0, 50, "Speckles, as on worn or hammered metal");
        ImGui::TreePop();
    }
}

} // namespace

/* what a click on a colour shows: ready colours, a wheel for any other, and how it takes the light */
void colour_editor(Material &m)
{
    Colour &c = m.colour;

    ImGui::SeparatorText(m.name.c_str());
    for (const Paints &row : paints()) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", row.kind);
        ImGui::SameLine(50);
        for (const Paint &p : row.colours) {
            if (ImGui::ColorButton(p.name, shown(p.colour), ImGuiColorEditFlags_NoTooltip)) {
                c = p.colour;
                if (row.finish) {
                    finish(m, *row.finish);
                }
            }
            help(p.name);
            ImGui::SameLine(0, 3);
        }
        ImGui::NewLine();
    }
    float rgb[3] = {(float)c.r / 255, (float)c.g / 255, (float)c.b / 255};

    ImGui::Spacing();
    if (ImGui::ColorPicker3("##any", rgb, ImGuiColorEditFlags_PickerHueWheel | ImGuiColorEditFlags_NoSidePreview)) {
        c = {std::round(rgb[0] * 255.0), std::round(rgb[1] * 255.0), std::round(rgb[2] * 255.0)};
    }
    surface(m);
}
