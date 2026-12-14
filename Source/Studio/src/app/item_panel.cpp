/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/item_panel.h"

#include <algorithm>
#include <cstring>
#include <cstdint>
#include "imgui.h"
#include "world/item_flags.h"
#include "world/record_file.h"

namespace {

std::string lower(const std::string &s)
{
    std::string r = s;

    std::transform(r.begin(), r.end(), r.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return r;
}

bool same_fields(const TomlTable &a, const TomlTable &b)
{
    RecordFile x, y;

    x.table = a;
    y.table = b;
    return record_text(x) == record_text(y);
}

/* the item flags as named checkboxes in columns, and the number of the bits that have no name */
bool flag_checkboxes(TomlValue &v)
{
    bool changed = false;
    uint64_t bits = (uint64_t)v.integer;

    ImGui::Text("0x%llx", (unsigned long long)bits);
    const int columns = 2;
    const float x0 = ImGui::GetCursorPosX(), column = ImGui::GetContentRegionAvail().x / columns;
    int n = 0;

    for (const ItemFlagInfo &f : item_flag_table()) {
        bool on = bits >> f.bit & 1;

        if (n++ % columns) {
            ImGui::SameLine(x0 + column);
        }
        if (ImGui::Checkbox(f.name, &on)) {
            bits = on ? bits | (1ull << f.bit) : bits & ~(1ull << f.bit);
            changed = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("bit %d: %s", f.bit, f.meaning);
        }
    }
    if (unnamed_item_flags(bits)) {
        ImGui::TextDisabled("other bits: 0x%llx", (unsigned long long)unnamed_item_flags(bits));
    }
    v.integer = (int64_t)bits;
    return changed;
}

/* one field's widget; true when the user changed it */
bool field_widget(const std::string &key, TomlValue &v)
{
    bool changed = false;
    const bool tail = key.size() > 5 && key.compare(key.size() - 5, 5, "_tail") == 0;

    ImGui::PushID(key.c_str());
    ImGui::SetNextItemWidth(-1);
    switch (v.type) {
    case TomlValue::Type::integer: {
        long long n = (long long)v.integer;

        if (key == "flags") {
            changed = flag_checkboxes(v);
            break;
        }

        if (ImGui::InputScalar("##v", ImGuiDataType_S64, &n)) {
            v.integer = n;
            changed = true;
        }
        break;
    }
    case TomlValue::Type::string: {
        if (tail) { /* the bytes after the end of the text: shown, not edited */
            ImGui::TextDisabled("(%zu bytes)", v.string.size());
            break;
        }
        char buf[1024];

        snprintf(buf, sizeof(buf), "%s", v.string.c_str());
        if (ImGui::InputText("##v", buf, sizeof(buf))) {
            v.string = buf;
            changed = true;
        }
        break;
    }
    case TomlValue::Type::array: {
        const bool numbers = std::all_of(v.array.begin(), v.array.end(),
                                         [](const TomlValue &e) { return e.type == TomlValue::Type::integer; });

        if (!numbers) {
            ImGui::TextDisabled("(%zu rows, not editable here)", v.array.size());
            break;
        }
        const float w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x * (float)v.array.size()) /
                        (float)std::max<size_t>(1, v.array.size());

        for (size_t i = 0; i < v.array.size(); i++) {
            long long n = (long long)v.array[i].integer;

            ImGui::PushID((int)i);
            ImGui::SetNextItemWidth(std::max(40.f, w));
            if (ImGui::InputScalar("##e", ImGuiDataType_S64, &n)) {
                v.array[i].integer = n;
                changed = true;
            }
            ImGui::PopID();
            if (i + 1 < v.array.size()) {
                ImGui::SameLine();
            }
        }
        break;
    }
    }
    ImGui::PopID();
    return changed;
}

} // namespace

ItemPanelResult item_panel(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui)
{
    ItemPanelResult out;

    if (ui.selected >= (int)map.items.size() || (ui.selected >= 0 && map.items[(size_t)ui.selected].deleted)) {
        ui.selected = -1;
    }
    if (ImGui::Button("New from template...")) {
        ui.picker_open = true;
    }
    if (ui.armed >= 0 && ui.armed < (int)map.item_templates.size()) {
        const ItemTemplate &t = map.item_templates[(size_t)ui.armed];

        ImGui::TextColored(ImVec4(0.5f, 1, 0.5f, 1), "Click the map to place: %s (%d)", t.name.c_str(), t.number);
        ImGui::SameLine();
        if (ImGui::SmallButton("Stop")) {
            ui.armed = -1;
        }
    }
    ImGui::Separator();
    if (ui.selected < 0) {
        ImGui::TextDisabled("Item tool: click an item to select it, drag it to move it.");
        return out;
    }
    PlacedItem &it = map.items[(size_t)ui.selected];

    /* the form follows the item, and is made again when the item changed under it (undo, a move) */
    if (ui.form_for != ui.selected || !same_fields(ui.base, it.table)) {
        ui.form = it.table;
        ui.base = it.table;
        ui.form_for = ui.selected;
    }
    ImGui::Text("Item %d at %d, %d", it.number, it.x, it.y);
    ImGui::TextDisabled("%s", it.file.empty() ? "(not saved yet)" : it.file.c_str());
    if (ImGui::Button("Delete")) {
        ed.delete_item(ui.selected);
    }
    ImGui::SameLine();
    if (ImGui::Button("Duplicate")) {
        const int copy = ed.duplicate_item(ui.selected, out.message);

        if (copy >= 0) {
            ui.selected = copy;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Go to")) {
        out.centre = true;
    }
    if (const Sprite *s = store.get(it.sprite)) {
        const float k = std::min({64.f / (float)s->w, 64.f / (float)s->h, 2.f});

        ImGui::Image((ImTextureID)(uintptr_t)s->texture, ImVec2((float)s->w * k, (float)s->h * k));
    }
    ImGui::Separator();

    const bool edited = !same_fields(ui.form, ui.base);

    ImGui::BeginDisabled(!edited);
    if (ImGui::Button("Apply")) {
        if (ed.replace_item(ui.selected, ui.form, out.message)) {
            ui.base = map.items[(size_t)ui.selected].table;
            ui.form = ui.base;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Revert")) {
        ui.form = ui.base;
    }
    ImGui::EndDisabled();
    if (edited) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "not applied");
    }
    /* a field the item does not have yet */
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##add", "add a field...")) {
        for (const std::string &key : map.item_schema.order) {
            if (!table_find(ui.form, key) && ImGui::Selectable(key.c_str())) {
                table_set(ui.form, key, map.item_schema.zero_for(key));
                map.item_schema.sort(ui.form);
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::BeginTable("##fields", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY, ImVec2(0, 0))) {
        ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthFixed, 120);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
        for (auto &kv : ui.form) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kv.first.c_str());
            ImGui::TableNextColumn();
            field_widget(kv.first, kv.second);
        }
        ImGui::EndTable();
    }
    return out;
}

void template_picker(const MapData &map, ItemUi &ui)
{
    if (!ui.picker_open) {
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(360, 480), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Item templates", &ui.picker_open)) {
        ImGui::End();
        return;
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", "filter by name or number", ui.filter, sizeof(ui.filter));
    const std::string want = lower(ui.filter);
    std::vector<int> shown;

    for (size_t i = 0; i < map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[i];

        if (want.empty() || lower(t.name).find(want) != std::string::npos || std::to_string(t.number) == want) {
            shown.push_back((int)i);
        }
    }
    ImGui::BeginChild("##list");
    ImGuiListClipper clip;

    clip.Begin((int)shown.size());
    while (clip.Step()) {
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
            const ItemTemplate &t = map.item_templates[(size_t)shown[(size_t)row]];
            char label[160];

            snprintf(label, sizeof(label), "%4d  %s", t.number, t.name.c_str());
            if (ImGui::Selectable(label, ui.armed == shown[(size_t)row])) {
                ui.armed = shown[(size_t)row];
            }
        }
    }
    ImGui::EndChild();
    ImGui::End();
}
