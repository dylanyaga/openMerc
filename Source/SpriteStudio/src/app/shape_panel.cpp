/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/shape_panel.h"

#include <algorithm>
#include <cmath>

#include "app/widgets.h"

namespace {

constexpr struct {
    const char *name;
    std::initializer_list<Shape> sliders;
} GROUPS[] = {
        {"Whole body", {Shape::Size, Shape::Build, Shape::Head}},
        {"Trunk", {Shape::Shoulders, Shape::Chest, Shape::Belly, Shape::Hips, Shape::Torso}},
        {"Arms and legs", {Shape::Arms, Shape::ArmWidth, Shape::Legs, Shape::LegWidth}},
        {"In the hand", {Shape::Weapon}},
        {"Its parts", {Shape::Body, Shape::Abdomen}},
};

/* its name, the slider, and a button that puts it back if it is not at 100 */
void slider_row(Document &document, Shape shape)
{
    const ShapeSlider &slider = SHAPE_SLIDERS[(size_t)shape];
    const float reset = ImGui::GetFrameHeight();
    const double value = document.shape(shape);
    /* the mark stands in the middle at 100, whatever the two ends are */
    float mark = (float)(value < 100 ? (value - 100) / (100 - slider.least) : (value - 100) / (slider.most - 100));
    char text[16];

    ImGui::PushID(slider.name);
    snprintf(text, sizeof(text), "%.0f%%%%", value);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(slider.name);
    help(slider.help);
    ImGui::SameLine(100);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - reset - 6);
    if (ImGui::SliderFloat(("##" + std::string(slider.name) + " slider").c_str(), &mark, -1, 1, text,
                           ImGuiSliderFlags_NoInput)) {
        document.set_shape(shape, std::round(100 + mark * (mark < 0 ? 100 - slider.least : slider.most - 100)));
    }
    help(slider.help);
    if (document.shape(shape) != 100) {
        ImGui::SameLine(0, 6);
        if (ImGui::Button("x", ImVec2(reset, 0))) {
            document.set_shape(shape, 100);
        }
        help("Back to how it was");
    }
    ImGui::PopID();
}

} // namespace

void shape_panel(Document &document)
{
    const bool spider = document.figure().kind == BodyKind::Spider;
    const auto has = [spider](Shape s) {
        return spider ? SHAPE_SLIDERS[(size_t)s].spider : SHAPE_SLIDERS[(size_t)s].person;
    };

    for (const auto &group : GROUPS) {
        if (std::ranges::none_of(group.sliders, has)) {
            continue;
        }
        ImGui::Spacing();
        ImGui::TextDisabled("%s", group.name);
        for (const Shape s : group.sliders) {
            if (has(s)) {
                slider_row(document, s);
            }
        }
    }
    ImGui::Spacing();
    if (ImGui::Button("All back to how they were")) {
        document.reset_shape();
    }
}
