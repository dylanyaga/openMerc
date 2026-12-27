/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/colours_panel.h"

#include <algorithm>

#include "app/colour_editor.h"
#include "app/widgets.h"

namespace {

std::string listed(const std::vector<std::string> &names)
{
    std::string all;

    for (const std::string &name : names) {
        all += (all.empty() ? "" : ", ") + name;
    }
    return all;
}

/* a row for one colour: what it looks like, its name, and what is made of it */
void colour_row(Document &document, size_t which, const std::vector<std::string> &made_of)
{
    const Material was = document.figure().materials[which];
    const std::string all = listed(made_of);
    Material m = was;

    ImGui::PushID((int)which);
    const bool square = ImGui::ColorButton("##colour", shown(m.colour), ImGuiColorEditFlags_NoTooltip);

    ImGui::SameLine();
    const float after_name = ImGui::GetCursorPosX() + ImGui::CalcTextSize(m.name.c_str()).x + 8;
    const bool row = ImGui::Selectable(m.name.c_str(), ImGui::IsPopupOpen("colours"));

    help(("Click to change the colour of: " + all).c_str());
    ImGui::SameLine(std::max(128.f, after_name));
    if (ImGui::CalcTextSize(all.c_str()).x <= ImGui::GetContentRegionAvail().x) {
        ImGui::TextDisabled("%s", all.c_str());
    } else {
        ImGui::TextDisabled("%s +%zu", made_of[0].c_str(), made_of.size() - 1);
    }
    if (square || row) {
        ImGui::OpenPopup("colours");
    }
    if (ImGui::BeginPopup("colours")) {
        colour_editor(m);
        ImGui::EndPopup();
    }
    ImGui::PopID();
    if (!(m == was)) {
        document.set_material(which, m);
    }
}

} // namespace

void ColoursPanel::show(Document &document)
{
    ImGui::SeparatorText("Colours");
    if (revision != document.revision()) {
        made_of = seen_on(document.figure());
        revision = document.revision();
    }
    for (size_t i = 0; i < made_of.size(); i++) {
        if (!made_of[i].empty()) {
            colour_row(document, i, made_of[i]);
        }
    }
}
