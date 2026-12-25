/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What a figure wears: put on, taken off, and what is seen of it. */
#include "app/colour_editor.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <vector>

#include "app/help.h"

namespace {

/* how a surface takes the light, by what people call it */
struct Finish {
    const char *name;
    double ambient, diffuse, shine, sharpness;
};
constexpr Finish FINISHES[] = {
        {"Skin", 29, 86, 17, 9},          {"Cloth", 34, 62, 4, 6},   {"Leather", 32, 52, 12, 14},
        {"Shiny leather", 8, 7, 108, 22}, {"Metal", 12, 65, 61, 12}, {"Bright metal", 25, 70, 40, 10},
        {"Wood", 22, 62, 14, 6},          {"Hair", 52, 36, 10, 9},   {"Fur", 26, 70, 10, 7}};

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
    const char *finish; /* the surface that goes with them, or nullptr: it stays as it is */
    std::vector<Paint> colours;
};
const std::vector<Paints> &paints()
{
    static const std::vector<Paints> all = {{"Skin",
                                             "Skin",
                                             {{"pale skin", {236, 196, 176}},
                                              {"light skin", {213, 157, 136}},
                                              {"tanned skin", {188, 128, 96}},
                                              {"brown skin", {146, 94, 66}},
                                              {"dark skin", {96, 60, 44}},
                                              {"green skin", {112, 148, 76}},
                                              {"grey skin", {150, 156, 148}},
                                              {"blue skin", {112, 142, 186}}}},
                                            {"Hair",
                                             "Hair",
                                             {{"black hair", {44, 38, 40}},
                                              {"dark brown hair", {84, 54, 36}},
                                              {"brown hair", {128, 80, 46}},
                                              {"red hair", {158, 54, 26}},
                                              {"ginger hair", {204, 98, 36}},
                                              {"blond hair", {226, 184, 92}},
                                              {"grey hair", {146, 146, 150}},
                                              {"white hair", {226, 226, 232}}}},
                                            {"Fur",
                                             "Fur",
                                             {{"brown fur", {166, 136, 100}},
                                              {"dark fur", {104, 78, 58}},
                                              {"black fur", {58, 52, 54}},
                                              {"grey fur", {150, 148, 146}},
                                              {"red fur", {176, 98, 52}},
                                              {"white fur", {228, 226, 220}}}},
                                            {"Cloth",
                                             nullptr,
                                             {{"white", {224, 220, 210}},
                                              {"black", {52, 50, 56}},
                                              {"red", {176, 38, 40}},
                                              {"orange", {222, 116, 40}},
                                              {"yellow", {220, 190, 70}},
                                              {"green", {58, 124, 62}},
                                              {"blue", {54, 84, 170}},
                                              {"purple", {110, 60, 150}},
                                              {"brown", {116, 78, 48}}}},
                                            {"Metal",
                                             "Metal",
                                             {{"steel", {150, 154, 170}},
                                              {"dark iron", {92, 94, 106}},
                                              {"bronze", {170, 116, 66}},
                                              {"gold", {222, 178, 70}}}}};
    return all;
}

void surface(Material &m)
{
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

    ImGui::SeparatorText("How it shines");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("like");
    ImGui::SameLine(50);
    ImGui::SetNextItemWidth(130);
    if (ImGui::BeginCombo("##surface", now == std::end(FINISHES) ? "Custom" : now->name)) {
        for (const Finish &s : FINISHES) {
            if (ImGui::Selectable(s.name, is_like(s))) {
                finish(m, s);
            }
        }
        ImGui::EndCombo();
    }
    help("Leather, metal, hair...: what it looks like it is made of. The colour stays");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("marks");
    ImGui::SameLine(50);
    ImGui::SetNextItemWidth(130);
    if (ImGui::BeginCombo("##pattern", PATTERN_NAMES[(size_t)m.pattern])) {
        for (int i = 0; i < PATTERNS; i++) {
            if (ImGui::Selectable(PATTERN_NAMES[i], (int)m.pattern == i)) {
                m.pattern = (Pattern)i;
                m.marked = m.marked ? m.marked : 35; /* so that it shows at once */
            }
        }
        ImGui::EndCombo();
    }
    help("Stripes, spots or scales, for a creature's skin or a cloth");
    if (m.pattern != Pattern::Plain) {
        slider("how strong", m.marked, 0, 80, "How much darker the marks are");
    }
    if (ImGui::TreeNode("By hand")) {
        slider("in shade", m.ambient, 0, 100, "How bright it is where no light falls");
        slider("in light", m.diffuse, 0, 120, "How much brighter it is where light falls");
        slider("shine", m.shine, 0, 150, "The bright spot where it faces the light");
        slider("shine's edge", m.sharpness, 1, 60, "Low: a wide soft shine. High: a small hard one");
        slider("grain", m.grain, 0, 50, "Uneven, speckled: worn or hammered. 0: smooth");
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
                    finish(m, *std::ranges::find(FINISHES, std::string_view(row.finish), &Finish::name));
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
