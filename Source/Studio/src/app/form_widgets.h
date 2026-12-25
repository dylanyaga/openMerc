/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The boxes of the forms that edit a copy (quests, what NPCs know): each says when its value is to be kept, which is when
   the box is left or another thing was chosen, so that typing is one undo step. */
#ifndef STUDIO_FORM_WIDGETS_H
#define STUDIO_FORM_WIDGETS_H

#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "imgui.h"

bool number_box(const char *id, int &value, int lowest, int highest);
bool text_box(const char *id, std::string &value, size_t most, const char *hint);
/* over several lines, its caption above it */
bool long_text_box(const char *label, const char *help, std::string &value, size_t most, float lines);
/* the box alone */
bool lines_box(const char *id, std::string &value, size_t most, float lines);
/* a combo of `count` names ("" is not offered); true when another was chosen */
bool choice(const char *id, int &value, int count, const std::function<std::string(int)> &name);

/* a list's row can be moved up and down and taken out; true when it was, and `rows` is another then */
template <class Row> bool row_buttons(std::vector<Row> &rows, size_t i)
{
    if (ImGui::SmallButton("up") && i > 0) {
        std::swap(rows[i], rows[i - 1]);
        return true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("down") && i + 1 < rows.size()) {
        std::swap(rows[i], rows[i + 1]);
        return true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("remove")) {
        rows.erase(rows.begin() + (long)i);
        return true;
    }
    return false;
}

/* the rows of a table whose list is edited in it: `fields(row)` fills the cells but the last one, which gets the buttons;
   true when something of it is to be kept. Once a row was moved the rest waits for the next frame. */
template <class Row, class Fields> bool edited_rows(std::vector<Row> &rows, Fields fields)
{
    bool keep = false;

    for (size_t i = 0; i < rows.size(); i++) {
        ImGui::PushID((int)i);
        ImGui::TableNextRow();
        keep |= fields(rows[i]);
        ImGui::TableNextColumn();
        const bool moved = row_buttons(rows, i);

        ImGui::PopID();
        if (moved) {
            return true;
        }
    }
    return keep;
}

#endif
