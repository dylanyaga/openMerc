/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/form_widgets.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include "app/label_above.h"

namespace {

/* the text in a buffer ImGui can write to, with room for `most` characters */
std::vector<char> typed_in(const std::string &value, size_t most)
{
    std::vector<char> buf(most + 1);

    snprintf(buf.data(), buf.size(), "%s", value.c_str());
    return buf;
}

} // namespace

bool number_box(const char *id, int &value, int lowest, int highest)
{
    ImGui::InputInt(id, &value, 0);
    value = std::clamp(value, lowest, highest);
    return ImGui::IsItemDeactivatedAfterEdit();
}

bool text_box(const char *id, std::string &value, size_t most, const char *hint)
{
    std::vector<char> buf = typed_in(value, most);

    if (ImGui::InputTextWithHint(id, hint, buf.data(), buf.size())) {
        value = buf.data();
    }
    return ImGui::IsItemDeactivatedAfterEdit();
}

bool lines_box(const char *id, std::string &value, size_t most, float lines)
{
    std::vector<char> buf = typed_in(value, most);

    if (ImGui::InputTextMultiline(id, buf.data(), buf.size(), ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * lines + 8),
                                  ImGuiInputTextFlags_WordWrap)) {
        value = buf.data();
    }
    return ImGui::IsItemDeactivatedAfterEdit();
}

bool long_text_box(const char *label, const char *help, std::string &value, size_t most, float lines)
{
    label_above(label, 0, help);
    return lines_box((std::string("##") + label).c_str(), value, most, lines);
}

bool choice(const char *id, int &value, int count, const std::function<std::string(int)> &name)
{
    bool changed = false;

    if (ImGui::BeginCombo(id, name(value).c_str(), ImGuiComboFlags_HeightLarge)) {
        for (int i = 0; i < count; i++) {
            const std::string row = name(i);

            if (!row.empty() && ImGui::Selectable((row + "##" + std::to_string(i)).c_str(), i == value)) {
                changed = i != value;
                value = i;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}
