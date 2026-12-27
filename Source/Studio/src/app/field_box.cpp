/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/field_box.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include "imgui.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/look_picker.h"
#include "Common/player_fields.h"
#include "Common/skill_table.h"
#include "world/field_groups.h"
#include "world/field_help.h"
#include "world/field_labels.h"
#include "world/npc_kinds.h"

const std::vector<PickEntry> &RefLists::of(RefKind k)
{
    if (k == RefKind::ItemTemplate) {
        if (!items_made) {
            items = item_entries(*map);
            items_made = true;
        }
        return items;
    }
    if (k == RefKind::CharTemplate) {
        if (!chars_made) {
            chars = char_entries(*map);
            chars_made = true;
        }
        return chars;
    }
    if (k == RefKind::Topic) {
        static const std::string EVERYTHING = "Every topic";

        if (topics.empty()) {
            for (const KnowledgeTopic &t : map->knowledge.topics) {
                if (t.number != KNOWN_BY_ALL) {
                    topics.push_back({t.number, &t.name});
                }
            }
            topics.push_back({KNOWS_EVERYTHING, &EVERYTHING});
        }
        return topics;
    }
    if (!skills_made) {
        for (int i = 0; i < MAXSKILL; i++) {
            skill_names.push_back(skill_table[i].name);
        }
        for (int i = 0; i < MAXSKILL; i++) {
            skills.push_back({i, &skill_names[(size_t)i]});
        }
        skills_made = true;
    }
    return skills;
}

namespace {

/* the item flags as named checkboxes in columns, and the number of the bits that have no name */
bool flag_checkboxes(TomlValue &v, const std::vector<NamedFlag> *table)
{
    bool changed = false;
    uint64_t bits = (uint64_t)v.integer;

    ImGui::Text("0x%llx", (unsigned long long)bits);
    const int columns = ImGui::GetContentRegionAvail().x < 280 ? 1 : 2; /* one, where two would not fit */
    const float x0 = ImGui::GetCursorPosX(), column = ImGui::GetContentRegionAvail().x / columns;
    int n = 0;

    for (const NamedFlag &f : *table) {
        bool on = bits >> f.bit & 1;

        if (n++ % columns) {
            /* not SameLine(x): inside the form's table it would add the cell's own offset again */
            ImGui::SameLine();
            ImGui::SetCursorPosX(x0 + column);
        }
        if (ImGui::Checkbox(f.name, &on)) {
            bits = on ? bits | (1ull << f.bit) : bits & ~(1ull << f.bit);
            changed = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Bit %d: %s", f.bit, f.meaning);
        }
    }
    if (unnamed_flags(*table, bits)) {
        ImGui::TextDisabled("Other bits: 0x%llx", (unsigned long long)unnamed_flags(*table, bits));
    }
    v.integer = (int64_t)bits;
    return changed;
}

/* a number that points to something: a combo that names it (and chooses another by name or number) */
bool ref_pick(RefLists &refs, RefKind k, const char *id, long long &n, const char *none)
{
    int v = (int)n;

    if (!pick_template(id, refs.of(k), v, none)) {
        return false;
    }
    n = v;
    return true;
}

/* an array of numbers that point to something: named slots are all shown (a worn item has its place), the others
   only the filled ones and a way to add one */
bool ref_array(RefLists &refs, RefKind k, TomlValue &arr, const std::vector<std::string> &names)
{
    bool changed = false;
    const bool named = std::any_of(names.begin(), names.end(), [](const std::string &s) { return !s.empty(); });

    for (size_t i = 0; i < arr.array.size(); i++) {
        long long n = (long long)arr.array[i].integer;

        if (!named && n == 0) {
            continue;
        }
        const float x0 = ImGui::GetCursorPosX();

        ImGui::PushID((int)i);
        ImGui::AlignTextToFramePadding();
        if (named) {
            ImGui::TextDisabled("%s", names[i].empty() ? ("[" + std::to_string(i) + "]").c_str() : names[i].c_str());
            ImGui::SameLine();
            ImGui::SetCursorPosX(x0 + 90);
        } else {
            ImGui::TextDisabled("[%zu]", i);
            ImGui::SameLine();
            ImGui::SetCursorPosX(x0 + 40);
        }
        if (ref_pick(refs, k, "##ref", n, "(None)")) {
            arr.array[i].integer = n;
            changed = true;
        }
        ImGui::PopID();
    }
    if (!named) {
        long long add = 0;

        ImGui::PushID("add");
        if (ref_pick(refs, k, "##ref", add, "Add...") && add > 0) {
            for (TomlValue &e : arr.array) {
                if (e.integer == 0) {
                    e.integer = add;
                    changed = true;
                    break;
                }
            }
        }
        ImGui::PopID();
    }
    return changed;
}

/* rows of numbers as a table: the row's name (when it has one), then one box a column under its heading. `rows` are
   arrays of `n` integers. True when a box was changed. */
bool int_table(RecordKind kind, const std::string &key, TomlValue *rows, size_t count, size_t n,
               const std::vector<std::string> *names)
{
    bool changed = false;
    const std::vector<std::string> heads = field_columns(kind, key, n);
    const int cols = (names ? 1 : 0) + (int)n;

    if (!ImGui::BeginTable("##rows", cols, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_NoSavedSettings)) {
        return false;
    }
    if (names) {
        ImGui::TableSetupColumn(" ", ImGuiTableColumnFlags_WidthStretch, 1.4f);
    }
    for (size_t c = 0; c < n; c++) {
        ImGui::TableSetupColumn(c < heads.size() ? heads[c].c_str() : "", ImGuiTableColumnFlags_WidthStretch);
    }
    if (!heads.empty()) {
        std::vector<const char *> helps;

        if (names) {
            helps.push_back(nullptr);
        }
        for (size_t c = 0; c < n; c++) {
            helps.push_back(c < heads.size() ? column_help(kind, heads[c]) : nullptr);
        }
        headers_row(helps.data(), (int)helps.size());
    }
    for (size_t r = 0; r < count; r++) {
        ImGui::PushID((int)r);
        ImGui::TableNextRow();
        if (names) {
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextWrapped("%s", (*names)[r].c_str());
        }
        for (size_t c = 0; c < n; c++) {
            long long x = (long long)rows[r].array[c].integer;

            ImGui::TableNextColumn();
            ImGui::PushID((int)c);
            ImGui::SetNextItemWidth(-1);
            if (ImGui::InputScalar("##e", ImGuiDataType_S64, &x)) {
                rows[r].array[c].integer = x;
                changed = true;
            }
            ImGui::PopID();
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
    return changed;
}

/* how opaque a sprite is drawn: 1..255, 0 = not set (opaque) */
bool opacity_box(TomlValue &v)
{
    bool changed = false;
    int a = (int)std::clamp<long long>((long long)v.integer, 0, 255);

    if (ImGui::SliderInt("##v", &a, 0, 255, a ? "%d" : "0 (opaque)")) {
        v.integer = a;
        changed = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("1 (nearly transparent) to 255 (opaque); 0 = not set, drawn opaque");
    }
    return changed;
}

/* what a sprite is multiplied by, or its light: 0xRRGGBB, 0 = none */
bool colour_box(const std::string &key, TomlValue &v)
{
    bool changed = false;
    const unsigned rgb = (unsigned)std::clamp<long long>((long long)v.integer, 0, 0xFFFFFF);
    float c[3] = {(float)(rgb >> 16 & 255) / 255.f, (float)(rgb >> 8 & 255) / 255.f, (float)(rgb & 255) / 255.f};

    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 60);
    if (ImGui::ColorEdit3("##v", c, ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_DisplayHex)) {
        unsigned out = (unsigned)(c[0] * 255.f + 0.5f) << 16 | (unsigned)(c[1] * 255.f + 0.5f) << 8 |
                       (unsigned)(c[2] * 255.f + 0.5f);

        v.integer = out ? out : 1; /* black is not a tint (0 = none): the nearest is 000001 */
        changed = true;
    }
    same_line_if_fits("None");
    if (ImGui::Button("None")) {
        v.integer = 0;
        changed = true;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", key == "tint"
                                        ? "Multiplies the sprite's colours by this colour (white or none = unchanged)"
                                        : "Without a colour the light is warm, like a flame");
    }
    return changed;
}

/* a number, by what it means */
bool number_box(const std::string &key, TomlValue &v, const std::vector<NamedFlag> *flags, const SpriteChoice *choice,
                RecordKind kind, RefKind ref, RefLists *refs)
{
    long long n = (long long)v.integer;
    int nr = (int)n;
    bool changed;

    if (key == "flags" && flags) {
        return flag_checkboxes(v, flags);
    }
    if (key == "kindred" && kind == RecordKind::Character) {
        return flag_checkboxes(v, &kindred_table());
    }
    if (ref == RefKind::None && key == "sprite" && kind == RecordKind::Character && choice && choice->chooser &&
        choice->map) {
        return look_field(*choice, v);
    }
    if (key == "sprite_override" && kind == RecordKind::Item && choice && choice->chooser && choice->map) {
        return look_field(*choice, v, "No other look");
    }
    if (ref == RefKind::None && key == "alpha") {
        return opacity_box(v);
    }
    if (ref == RefKind::None && (key == "tint" || key == "light_colour")) {
        return colour_box(key, v);
    }
    if (ref != RefKind::None) {
        changed = ref_pick(*refs, ref, "##ref", n, ref == RefKind::Topic ? "(Only what everyone knows)" : "(None)");
    } else if (key == "monster_class") {
        changed = pick_monster_class("##v", nr);
        n = nr;
    } else {
        changed = ImGui::InputScalar("##v", ImGuiDataType_S64, &n);
    }
    if (changed) {
        v.integer = n;
    }
    return changed;
}

bool line_box(TomlValue &v)
{
    bool changed = false;
    char buf[1024];

    snprintf(buf, sizeof(buf), "%s", v.string.c_str());
    if (ImGui::InputText("##v", buf, sizeof(buf))) {
        v.string = buf;
        changed = true;
    }
    return changed;
}

/* one line per slot; the slots nobody named are folded */
bool slot_table(TomlValue &v, const std::vector<std::string> &names)
{
    bool changed = false;

    ImGui::BeginGroup();
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1 && !ImGui::TreeNode("##other", "Other slots")) {
            break;
        }
        if (ImGui::BeginTable("##slots", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_NoSavedSettings)) {
            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed, 90);
            ImGui::TableSetupColumn("Slot", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableHeadersRow();
            for (size_t i = 0; i < v.array.size(); i++) {
                if (names[i].empty() != (pass == 1)) {
                    continue;
                }
                long long n = (long long)v.array[i].integer;

                ImGui::PushID((int)i);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1);
                if (ImGui::InputScalar("##e", ImGuiDataType_S64, &n)) {
                    v.array[i].integer = n;
                    changed = true;
                }
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                ImGui::TextWrapped("[%zu] %s", i, names[i].c_str());
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (pass == 1) {
            ImGui::TreePop();
        }
    }
    ImGui::EndGroup();
    return changed;
}

/* texts, such as an NPC's phrases */
bool text_rows(TomlValue &v, const std::vector<std::string> &names)
{
    bool changed = false;

    for (size_t r = 0; r < v.array.size(); r++) {
        char buf[512];

        snprintf(buf, sizeof(buf), "%s", v.array[r].string.c_str());
        ImGui::PushID((int)r);
        if (!names[r].empty()) {
            ImGui::TextDisabled("%s", names[r].c_str());
        }
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputText("##t", buf, sizeof(buf))) {
            v.array[r].string = buf;
            changed = true;
        }
        ImGui::PopID();
    }
    return changed;
}

bool all_are(const TomlValue &arr, TomlValue::Type type)
{
    return std::all_of(arr.array.begin(), arr.array.end(), [type](const TomlValue &e) { return e.type == type; });
}

bool all_empty(const std::vector<std::string> &names)
{
    return std::all_of(names.begin(), names.end(), [](const std::string &n) { return n.empty(); });
}

/* an array of numbers. No row of boxes without saying what each is: one with no names and no column headings is listed,
   one numbered line a box. */
bool numbers_box(const std::string &key, TomlValue &v, const SpriteChoice *choice, RecordKind kind,
                 std::vector<std::string> names)
{
    if (all_empty(names) && field_columns(kind, key, v.array.size()).empty()) {
        names.resize(v.array.size());
        for (size_t i = 0; i < names.size(); i++) {
            names[i] = slot_noun(key) + " " + std::to_string(i + 1);
        }
    }
    if (!all_empty(names)) {
        return slot_table(v, names);
    }
    return int_table(kind, key, &v, 1, v.array.size(), nullptr);
}

bool array_box(const std::string &key, TomlValue &v, const SpriteChoice *choice, RecordKind kind,
               const TomlTable &record, RefKind ref, RefLists *refs)
{
    const std::vector<std::string> names = field_labels(kind, key, record, v.array.size());

    if (key == "sprite" && choice) {
        return sprite_field(v, *choice, field_columns(kind, key, v.array.size()));
    }
    if (all_are(v, TomlValue::Type::integer)) {
        return ref != RefKind::None ? ref_array(*refs, ref, v, names) : numbers_box(key, v, choice, kind, names);
    }
    if (all_are(v, TomlValue::Type::array)) { /* rows of numbers: the attributes, the skills */
        const size_t n = v.array[0].array.size();

        if (n > 0 && std::all_of(v.array.begin(), v.array.end(), [n](const TomlValue &row) {
                return row.array.size() == n && all_are(row, TomlValue::Type::integer);
            })) {
            return int_table(kind, key, v.array.data(), v.array.size(), n, all_empty(names) ? nullptr : &names);
        }
        ImGui::TextDisabled("(Not editable here)");
        return false;
    }
    if (all_are(v, TomlValue::Type::string)) {
        return text_rows(v, names);
    }
    ImGui::TextDisabled("(%zu rows, not editable here)", v.array.size());
    return false;
}

} // namespace

bool field_box(const std::string &key, TomlValue &v, const std::vector<NamedFlag> *flags, const SpriteChoice *choice,
               RecordKind kind, const TomlTable &record, RefLists *refs)
{
    const RefKind ref = refs ? field_ref(kind, key) : RefKind::None;
    bool changed = false;

    ImGui::PushID(key.c_str());
    ImGui::SetNextItemWidth(-1);
    switch (v.type) {
    case TomlValue::Type::integer:
        changed = number_box(key, v, flags, choice, kind, ref, refs);
        break;
    case TomlValue::Type::string:
        changed = line_box(v);
        break;
    case TomlValue::Type::array:
        changed = array_box(key, v, choice, kind, record, ref, refs);
        break;
    }
    ImGui::PopID();
    return changed;
}
