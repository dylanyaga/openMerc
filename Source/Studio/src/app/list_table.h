/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The side panels' lists as real tables: a header row names each column, a long name is cut at its own column's edge
   (not pushed over the next ones), and the columns can be dragged. The first cell of a row is the Selectable that spans
   the whole row, so a click anywhere on it picks the row. Style colours pushed before list_row colour the whole row.
   Use: if (begin_list("##x", {{"No.", 46}, {"Name", 0}}, true)) { for each row: list_row("12", sel) ... then
   list_cell("name") ...; } end_list(); (ask IsItemHovered / popups right after list_row: they belong to its row). */
#ifndef STUDIO_LIST_TABLE_H
#define STUDIO_LIST_TABLE_H

#include <cfloat>
#include <initializer_list>

#include "imgui.h"
#include "app/list_table.h"

struct ListColumn {
    const char *title;
    float width; /* > 0 fixed; 0 = takes what is left (shares it equally); -n = takes n shares of what is left */
};

/* `scroll`: the table scrolls by itself under a frozen header and fills the panel's remaining height; false = it is
   as tall as its rows (a section inside a scrolling child). Call end_list() only when this returned true. */
inline bool begin_list(const char *id, std::initializer_list<ListColumn> columns, bool scroll)
{
    ImGuiTableFlags flags = ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV |
                            ImGuiTableFlags_NoSavedSettings | ImGuiTableFlags_PadOuterX;

    if (scroll) {
        flags |= ImGuiTableFlags_ScrollY;
    }
    if (!ImGui::BeginTable(id, (int)columns.size(), flags)) {
        return false;
    }
    for (const ListColumn &c : columns) {
        ImGui::TableSetupColumn(c.title,
                                c.width > 0 ? ImGuiTableColumnFlags_WidthFixed : ImGuiTableColumnFlags_WidthStretch,
                                c.width > 0   ? c.width
                                : c.width < 0 ? -c.width
                                              : 1);
    }
    if (scroll) {
        ImGui::TableSetupScrollFreeze(0, 1);
    }
    ImGui::TableHeadersRow();
    return true;
}

/* A new row; `first` is the text of its first cell, which is also the row's Selectable. True when it was clicked. */
inline bool list_row(const char *first, bool selected)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    return ImGui::Selectable(first, selected, ImGuiSelectableFlags_SpanAllColumns);
}

/* the next cell of the row */
inline void list_cell(const char *text)
{
    ImGui::TableNextColumn();
    ImGui::TextUnformatted(text);
}

/* the next cell of a row of boxes (begin_list(.., false), ImGui::TableNextRow()): the box fills its cell */
inline void box_cell()
{
    ImGui::TableNextColumn();
    ImGui::SetNextItemWidth(-FLT_MIN);
}

/* Several settings of one thing (a name for each box): a table of the setting's name, wrapped in its column, and
   its value. begin_settings, then setting_row("name") before each box (the cell takes the box's width; hints go
   in the same cell), then end_list(). */
inline bool begin_settings(const char *id)
{
    return begin_list(id, {{"Setting", -1}, {"Value", -2}}, false);
}

inline void setting_row(const char *label)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextWrapped("%s", label);
    box_cell();
}

/* a grey hint under a box, wrapped to the cell */
inline void cell_hint(const char *text)
{
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", text);
    ImGui::PopTextWrapPos();
}

inline void end_list()
{
    ImGui::EndTable();
}

#endif
