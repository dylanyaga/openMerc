/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/colours.h"
#include "app/item_panel.h"
#include "world/text_search.h"

#include <algorithm>
#include <map>
#include <cstring>
#include <cstdint>
#include "imgui.h"
#include "app/help_marker.h"
#include "app/label_above.h"
#include "app/item_form.h"
#include "app/item_list.h"
#include "app/list_table.h"
#include "app/look_picker.h"
#include "app/sprite_label.h"
#include "app/template_picker.h"
#include "Common/placed_item.h"
#include "Common/placed_npc.h"
#include "Common/player_fields.h"
#include "Common/skill_table.h"
#include "world/field_groups.h"
#include "world/field_help.h"
#include "world/field_labels.h"
#include "world/field_refs.h"
#include "world/list_order.h"
#include "world/loot.h"
#include "world/mine_walls.h"
#include "world/npc_draft.h"
#include "world/npc_kinds.h"
#include "world/named_flags.h"
#include "world/portals.h"
#include "world/template_filter.h"
#include "world/record_file.h"
#include "world/spawners.h"

namespace {

bool same_fields(const TomlTable &a, const TomlTable &b)
{
    RecordFile x, y;

    x.table = a;
    y.table = b;
    return record_text(x) == record_text(y);
}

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
            ImGui::SetTooltip("bit %d: %s", f.bit, f.meaning);
        }
    }
    if (unnamed_flags(*table, bits)) {
        ImGui::TextDisabled("other bits: 0x%llx", (unsigned long long)unnamed_flags(*table, bits));
    }
    v.integer = (int64_t)bits;
    return changed;
}

} // namespace

namespace {

/* the lists a number that points to a template, or a skill, is chosen from; each made when a form first needs it */
struct RefLists {
    const MapData *map = nullptr;
    std::vector<PickEntry> items, chars, skills, topics;
    std::vector<std::string> skill_names;
    bool items_made = false, chars_made = false, skills_made = false;

    const std::vector<PickEntry> &of(RefKind k)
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
};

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
        if (ref_pick(refs, k, "##ref", n, "(none)")) {
            arr.array[i].integer = n;
            changed = true;
        }
        ImGui::PopID();
    }
    if (!named) {
        long long add = 0;

        ImGui::PushID("add");
        if (ref_pick(refs, k, "##ref", add, "add one...") && add > 0) {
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

/* one field's widget; true when the user changed it */
bool field_widget(const std::string &key, TomlValue &v, const std::vector<NamedFlag> *flags, const SpriteChoice *choice,
                  RecordKind kind, const TomlTable &record, RefLists *refs = nullptr)
{
    bool changed = false;
    const RefKind ref = refs ? field_ref(kind, key) : RefKind::None;

    ImGui::PushID(key.c_str());
    ImGui::SetNextItemWidth(-1);
    switch (v.type) {
    case TomlValue::Type::integer: {
        long long n = (long long)v.integer;

        if (key == "flags" && flags) {
            changed = flag_checkboxes(v, flags);
            break;
        }
        if (key == "kindred" && kind == RecordKind::Character) {
            changed = flag_checkboxes(v, &kindred_table());
            break;
        }
        if (ref != RefKind::None) {
            changed = ref_pick(*refs, ref, "##ref", n, ref == RefKind::Topic ? "(only what everyone knows)" : "(none)");
            if (changed) {
                v.integer = n;
            }
            break;
        }

        if (key == "sprite" && kind == RecordKind::Character && choice && choice->chooser && choice->map) {
            changed = look_field(*choice, v);
            break;
        }
        if (key == "alpha") { /* how opaque the sprite is drawn: 1..255, 0 = not set (opaque) */
            int a = (int)std::clamp<long long>(n, 0, 255);

            if (ImGui::SliderInt("##v", &a, 0, 255, a ? "%d" : "0 (opaque)")) {
                v.integer = a;
                changed = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("1 (nearly clear) to 255 (solid); 0 = not set, drawn solid");
            }
            break;
        }
        if (key == "tint" ||
            key == "light_colour") { /* what the sprite is multiplied by, or its light: 0xRRGGBB, 0 = none */
            const unsigned rgb = (unsigned)std::clamp<long long>(n, 0, 0xFFFFFF);
            float c[3] = {(float)(rgb >> 16 & 255) / 255.f, (float)(rgb >> 8 & 255) / 255.f,
                          (float)(rgb & 255) / 255.f};

            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 60);
            if (ImGui::ColorEdit3("##v", c, ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_DisplayHex)) {
                unsigned out = (unsigned)(c[0] * 255.f + 0.5f) << 16 | (unsigned)(c[1] * 255.f + 0.5f) << 8 |
                               (unsigned)(c[2] * 255.f + 0.5f);

                v.integer = out ? out : 1; /* black is not a tint (0 = none): the nearest is 000001 */
                changed = true;
            }
            same_line_if_fits("none");
            if (ImGui::Button("none")) {
                v.integer = 0;
                changed = true;
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip(
                        "%s", key == "tint"
                                      ? "the sprite's colours are multiplied by this colour: white or none = unchanged"
                                      : "without a colour its light is warm, as a flame's");
            }
            break;
        }
        if (key == "monster_class") {
            int nr = (int)n;

            if (pick_monster_class("##v", nr)) {
                v.integer = nr;
                changed = true;
            }
            break;
        }
        if (ImGui::InputScalar("##v", ImGuiDataType_S64, &n)) {
            v.integer = n;
            changed = true;
        }
        break;
    }
    case TomlValue::Type::string: {
        char buf[1024];

        snprintf(buf, sizeof(buf), "%s", v.string.c_str());
        if (ImGui::InputText("##v", buf, sizeof(buf))) {
            v.string = buf;
            changed = true;
        }
        break;
    }
    case TomlValue::Type::array: {
        const auto all_of = [](const TomlValue &arr, TomlValue::Type type) {
            return std::all_of(arr.array.begin(), arr.array.end(), [&](const TomlValue &e) { return e.type == type; });
        };

        std::vector<std::string> names = field_labels(kind, key, record, v.array.size());

        /* no row of boxes without saying what each is: one with no names and no column headings is listed, one
           numbered line a box */
        if (ref == RefKind::None && all_of(v, TomlValue::Type::integer) &&
            field_columns(kind, key, v.array.size()).empty() &&
            std::all_of(names.begin(), names.end(), [](const std::string &n) { return n.empty(); })) {
            names.resize(v.array.size());
            for (size_t i = 0; i < names.size(); i++) {
                names[i] = slot_noun(key) + " " + std::to_string(i + 1);
            }
        }
        const bool named = std::any_of(names.begin(), names.end(), [](const std::string &n) { return !n.empty(); });

        if (ref != RefKind::None && all_of(v, TomlValue::Type::integer)) { /* each number named by what it points to */
            changed = ref_array(*refs, ref, v, names);
        } else if (all_of(v, TomlValue::Type::integer) &&
                   named) { /* one line per slot; the slots nobody named are folded */
            ImGui::BeginGroup();
            for (int pass = 0; pass < 2; pass++) {
                if (pass == 1 && !ImGui::TreeNode("##other", "other slots")) {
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
        } else if (all_of(v, TomlValue::Type::integer)) {
            changed = int_table(kind, key, &v, 1, v.array.size(), nullptr);
            if (key == "sprite" && choice) {
                changed |= sprite_field(v, *choice);
            }
        } else if (all_of(v, TomlValue::Type::array)) { /* rows of numbers: the attributes, the skills */
            const size_t n = v.array.empty() ? 0 : v.array[0].array.size();
            const bool plain =
                    !v.array.empty() && n > 0 && std::all_of(v.array.begin(), v.array.end(), [&](const TomlValue &row) {
                        return row.array.size() == n && all_of(row, TomlValue::Type::integer);
                    });

            if (!plain) {
                ImGui::TextDisabled("(not editable here)");
            } else {
                changed = int_table(kind, key, v.array.data(), v.array.size(), n, named ? &names : nullptr);
            }
        } else if (all_of(v, TomlValue::Type::string) && !v.array.empty()) { /* texts, such as an NPC's phrases */
            for (size_t r = 0; r < v.array.size(); r++) {
                char buf[512];

                snprintf(buf, sizeof(buf), "%s", v.array[r].string.c_str());
                ImGui::PushID((int)r);
                if (named && !names[r].empty()) {
                    ImGui::TextDisabled("%s", names[r].c_str());
                }
                ImGui::SetNextItemWidth(-1);
                if (ImGui::InputText("##t", buf, sizeof(buf))) {
                    v.array[r].string = buf;
                    changed = true;
                }
                ImGui::PopID();
            }
        } else {
            ImGui::TextDisabled("(%zu rows, not editable here)", v.array.size());
        }
        break;
    }
    }
    ImGui::PopID();
    return changed;
}

} // namespace

namespace {

/* Apply (true when pressed: the caller stores the form) and Revert. `form` is what is edited, `base` what it was made
   from. */
bool apply_or_revert(TomlTable &form, const TomlTable &base)
{
    bool apply = false;
    const bool edited = !same_fields(form, base);

    ImGui::BeginDisabled(!edited);
    if (ImGui::Button("Apply")) {
        apply = true;
    }
    same_line_if_fits("Revert");
    if (ImGui::Button("Revert")) {
        form = base;
    }
    ImGui::EndDisabled();
    if (edited) {
        ImGui::SameLine();
        ImGui::TextColored(NOTE, "not applied");
    }
    return apply;
}

/* what a form does with single fields: which it shows (none: all), and what comes after a field's box */
struct FormFields {
    std::function<bool(const std::string &key)> shows;
    std::function<void(const std::string &key)> after;
};

/* The fields in groups, each folded under its heading (the id is the title alone: the count in the label changes, the
   open or closed heading stays as it is from one record to the next). Without `writable` they can only be read. */
void grouped_fields(TomlTable &form, RefLists &refs, const std::vector<NamedFlag> *flags, const SpriteChoice *choice,
                    RecordKind kind, bool writable, const FormFields &fields = {})
{
    const std::vector<FieldGroup> &order = group_order(kind);

    for (FieldGroup g : order) {
        std::vector<TomlTable::iterator> mine;

        for (auto it = form.begin(); it != form.end(); ++it) {
            FieldGroup of = field_group(kind, it->first);

            if (fields.shows && !fields.shows(it->first)) {
                continue;
            }
            if (std::find(order.begin(), order.end(), of) == order.end()) {
                of = FieldGroup::Other;
            }
            if (of == g) {
                mine.push_back(it);
            }
        }
        if (mine.empty()) {
            continue;
        }
        const std::string label =
                std::string(group_title(g)) + " (" + std::to_string(mine.size()) + ")###" + group_title(g);

        if (!ImGui::CollapsingHeader(label.c_str())) {
            continue;
        }
        ImGui::PushID(group_title(g));
        for (auto it : mine) { /* the name above its box: a narrow panel keeps the box whole */
            caption_with_help(field_title(kind, it->first).c_str(), field_tooltip(kind, it->first).c_str());
            ImGui::BeginDisabled(!writable);
            field_widget(it->first, it->second, flags, choice, kind, form, &refs);
            ImGui::EndDisabled();
            if (fields.after) {
                ImGui::PushID(it->first.c_str());
                fields.after(it->first);
                ImGui::PopID();
            }
        }
        ImGui::PopID();
    }
}

/* Apply and Revert, a field to add, the field table. Returns true when Apply was pressed. */
bool record_form(TomlTable &form, const TomlTable &base, const Schema &schema, const MapData &map,
                 const std::vector<NamedFlag> *flags, const SpriteChoice *choice, RecordKind kind,
                 const FormFields &fields = {})
{
    RefLists refs;
    const auto missing = [&](const std::string &key) {
        return !table_find(form, key) && (!fields.shows || fields.shows(key));
    };

    refs.map = &map;
    const bool apply = apply_or_revert(form, base);
    /* a field the record does not have yet */
    ImGui::SetNextItemWidth(-1);
    if (std::any_of(schema.order.begin(), schema.order.end(), missing) &&
        ImGui::BeginCombo("##add", "add a field...")) {
        for (const std::string &key : schema.order) {
            if (missing(key) && ImGui::Selectable(key.c_str())) {
                table_set(form, key, schema.zero_for(key));
                schema.sort(form);
            }
        }
        ImGui::EndCombo();
    }
    grouped_fields(form, refs, flags, choice, kind, true, fields);
    return apply;
}

void record_caption(const char *key)
{
    caption_with_help(field_title(RecordKind::Item, key).c_str(), field_tooltip(RecordKind::Item, key).c_str());
}

/* what is said of a value that is the item's own, with the way back to the kind's; true when that was pressed */
bool own_mark(const std::string &what, bool edited)
{
    ImGui::TextColored(NOTE, "%s", what.c_str());
    same_line_if_fits("Use the kind's");
    ImGui::BeginDisabled(edited); /* it would lose what is not applied */
    const bool back = ImGui::SmallButton("Use the kind's");

    ImGui::EndDisabled();
    return back;
}

/* The form of an item that has a kind: the kind, the values that may be the item's own, and the kind's to read. True
   when Apply was pressed. */
bool placed_form(Editor &ed, const MapData &map, ItemUi &ui, const ItemTemplate &kind, std::string &message)
{
    const PlacedItem &it = map.items[(size_t)ui.selected];
    const int others = (int)map.placed_of(kind.number).size() - 1;
    const bool edited = !same_fields(ui.form, ui.base);
    uint32_t back = 0;

    ImGui::TextWrapped("Kind: %s (%d)", kind.name.c_str(), kind.number);
    ImGui::TextDisabled(others == 1 ? "%d other is placed" : "%d others are placed", others);
    if (ImGui::Button("Edit the kind")) {
        ui.edit_template = (int)(&kind - map.item_templates.data());
        ui.edit_selected_seen = ui.selected;
    }
    same_line_if_fits("Make it a kind of its own");
    ImGui::BeginDisabled(others == 0 || edited);
    if (ImGui::Button("Make it a kind of its own")) {
        if (const int made = ed.make_own_kind(ui.selected, message); made >= 0) {
            ui.edit_template = made;
            ui.edit_selected_seen = ui.selected;
            message = "made kind " + std::to_string(map.item_templates[(size_t)made].number) + " of it";
        }
        ImGui::EndDisabled();
        return false; /* the kind is another one now */
    }
    ImGui::EndDisabled();
    ImGui::Separator();
    const bool apply = apply_or_revert(ui.form, ui.base);

    record_caption("temp");
    record_field(map, RecordKind::Item, "temp", ui.form, &ui.choice);
    for (const OwnField &f : OWN_FIELDS) {
        ImGui::PushID(f.column);
        record_caption(f.column);
        record_field(map, RecordKind::Item, f.column, ui.form, &ui.choice);
        if ((it.own & f.bit) && own_mark("its own", edited)) {
            back = f.bit;
        }
        ImGui::PopID();
    }
    /* the slots mean something to the behaviour: folded for a thing that has none */
    if (table_int(it.table, "driver") || (it.own & ~(own_slot(0) - 1)) ||
        ImGui::CollapsingHeader(field_title(RecordKind::Item, "data").c_str())) {
        record_caption("data");
        record_field(map, RecordKind::Item, "data", ui.form, &ui.choice);
    }
    const std::vector<std::string> names = field_labels(RecordKind::Item, "data", ui.form, DATA_SLOTS);

    for (size_t s = 0; s < DATA_SLOTS; s++) {
        if (!(it.own & own_slot(s))) {
            continue;
        }
        const std::string name = s < names.size() && !names[s].empty() ? names[s] : "slot " + std::to_string(s);

        ImGui::PushID((int)s);
        if (own_mark("its own: " + name, edited)) {
            back = own_slot(s);
        }
        ImGui::PopID();
    }
    if (ImGui::CollapsingHeader("From the kind (to read)")) {
        TomlTable rest = it.table;
        RefLists refs;

        refs.map = &map;
        std::erase_if(rest, [](const auto &kv) {
            return kv.first == "temp" || kv.first == "x" || kv.first == "y" || kv.first == "used" ||
                   kv.first == "data" ||
                   std::any_of(std::begin(OWN_FIELDS), std::end(OWN_FIELDS),
                               [&kv](const OwnField &o) { return kv.first == o.column; });
        });
        ImGui::Indent(8);
        grouped_fields(rest, refs, &item_flag_table(), nullptr, RecordKind::Item, false);
        ImGui::Unindent(8);
    }
    if (back) {
        ed.use_kinds_values(ui.selected, back, message);
    }
    return apply;
}

} // namespace

bool record_field(const MapData &map, RecordKind kind, const std::string &key, TomlTable &fields,
                  const SpriteChoice *choice)
{
    const Schema &schema = kind == RecordKind::Item ? map.item_schema : map.npc_schema;
    RefLists refs;

    refs.map = &map;
    if (!table_find(fields, key)) {
        table_set(fields, key, schema.zero_for(key));
        schema.sort(fields);
    }
    for (auto &[name, value] : fields) {
        if (name == key) {
            return field_widget(key, value, kind == RecordKind::Item ? &item_flag_table() : &char_flag_table(), choice,
                                kind, fields, &refs);
        }
    }
    return false;
}

void follow_item(ItemUi &ui, const PlacedItem &it)
{
    if (ui.form_for != ui.selected) {
        ui.pick = {};
    }
    if (ui.form_for != ui.selected || !same_fields(ui.base, it.table)) {
        ui.form = it.table;
        ui.base = it.table;
        ui.form_for = ui.selected;
    }
}

bool finish_pick(Editor &ed, const MapData &map, ItemUi &ui, int x, int y, std::string &err)
{
    const MapPick pick = ui.pick;

    ui.pick = {};
    if (ui.selected < 0 || ui.selected >= (int)map.items.size() || map.items[(size_t)ui.selected].deleted) {
        return true; /* the item is gone: there is nothing to set */
    }
    const PlacedItem &it = map.items[(size_t)ui.selected];
    TomlTable fields = it.table;

    if (pick.what == MapPick::What::Destination) {
        set_destination(fields, it.x, it.y, x, y);
    } else if (pick.what == MapPick::What::MineWall) {
        std::vector<std::pair<int, int>> walls = mine_walls(fields);

        if (pick.wall >= (int)walls.size()) {
            return true;
        }
        walls[(size_t)pick.wall] = {x, y};
        set_mine_walls(fields, walls);
    }
    return ed.replace_item(ui.selected, fields, err);
}

bool item_fields(Editor &ed, MapData &map, ItemUi &ui, std::string &message)
{
    if (const ItemTemplate *kind = item_template_of(map, (int)table_int(ui.base, "temp"))) {
        return placed_form(ed, map, ui, *kind, message);
    }
    return record_form(ui.form, ui.base, map.item_schema, map, &item_flag_table(), &ui.choice, RecordKind::Item);
}

ItemPanelResult item_panel(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui)
{
    ItemForm form(ed, map, store, ui);

    if (armed_template(map, ui)) {
        const ItemTemplate &t = map.item_templates[(size_t)ui.armed];

        form_preview(store, t.table, form_sprite(t.table));
        if (ImGui::Button("Edit the kind")) {
            ui.edit_template = ui.armed;
            ui.edit_selected_seen = ui.selected;
        }
    }
    if (ui.selected < 0) {
        return form.out;
    }
    if (ui.armed >= 0) {
        ImGui::Separator();
        ImGui::TextColored(NOTE, "Below: one item on the map, not the kind");
    }
    const PlacedItem &it = form.item();

    ImGui::Text("Item %d at %d, %d", it.number, it.x, it.y);
    ImGui::TextDisabled("%s", it.file.empty() ? "(not saved yet)" : it.file.c_str());
    if (ImGui::Button("Delete")) {
        ed.delete_item(ui.selected);
    }
    same_line_if_fits("Duplicate");
    if (ImGui::Button("Duplicate")) {
        const int copy = ed.duplicate_item(ui.selected, form.out.message);

        if (copy >= 0) {
            ui.selected = copy;
        }
    }
    same_line_if_fits("Go to");
    if (ImGui::Button("Go to")) {
        form.out.centre = true;
    }
    form_preview(store, ui.form, form_sprite(ui.form));
    if (const std::string driver = driver_title((int)table_int(ui.form, "driver")); !driver.empty()) {
        ImGui::TextWrapped("driver %s", driver.c_str());
    }
    ImGui::Separator();
    if (item_fields(ed, map, ui, form.out.message)) {
        form.apply();
    }
    return form.out;
}

bool player_fields(const MapData &map, TomlTable &form, const TomlTable &base, const SpriteChoice &choice)
{
    Schema schema = map.npc_schema;

    std::erase_if(schema.order, [](const std::string &key) { return !is_player_field(key); });
    return record_form(form, base, schema, map, &char_flag_table(), &choice, RecordKind::Character);
}

namespace {

/* what a kind's form offers: true when another character is shown now */
bool kind_buttons(Editor &ed, const MapData &map, NpcUi &ui, const std::vector<int> &placed, ItemPanelResult &out)
{
    if (placed.empty()) {
        ImGui::TextWrapped("None is placed on the map.");
    } else {
        ImGui::TextColored(NOTE, "%zu placed", placed.size());
        ImGui::TextWrapped("%s", kind_areas(map, map.npcs[(size_t)ui.selected].number).c_str());
        ImGui::TextWrapped("What you change here changes on all of them, except for the values that are an NPC's own.");
        if (ImGui::Button("Go to one")) {
            const auto after = std::upper_bound(placed.begin(), placed.end(), ui.came_from);

            ui.selected = ui.came_from = after == placed.end() ? placed.front() : *after;
            out.centre = true;
            return true;
        }
        same_line_if_fits("Place one");
    }
    if (ImGui::Button("Place one")) {
        ui.arm(ui.selected);
    }
    same_line_if_fits("Duplicate as a new kind");
    if (ImGui::Button("Duplicate as a new kind")) {
        const int copy = ed.add_char_template(map.npcs[(size_t)ui.selected].table, out.message);

        if (copy >= 0) {
            ui.selected = copy;
            out.message = "kind " + std::to_string(map.npcs[(size_t)copy].number) + " made";
        }
        return true;
    }
    return false;
}

/* the kind of a placed NPC and the ways from it: true when the form has to start afresh */
bool kind_of_npc(Editor &ed, const MapData &map, NpcUi &ui, const Npc &kind, const std::vector<int> &placed,
                 std::string &message)
{
    const size_t others = placed.size() - 1;
    bool changed = false;

    ImGui::TextWrapped("Kind: %s (%d), level %d", kind.name.c_str(), kind.number, npc_level(kind.table));
    if (others == 0) {
        ImGui::TextWrapped("It is the only one: what you change here changes in the kind too.");
        return false;
    }
    ImGui::TextDisabled(others == 1 ? "%zu other is placed" : "%zu others are placed", others);
    if (ImGui::Button("Edit the kind")) {
        ui.came_from = ui.selected;
        ui.selected = (int)(&kind - map.npcs.data());
        return true;
    }
    same_line_if_fits("Make it a kind of its own");
    ImGui::BeginDisabled(!same_fields(ui.form, ui.base)); /* it would lose what is not applied */
    if (ImGui::Button("Make it a kind of its own")) {
        if (const int made = ed.make_own_npc_kind(ui.selected, message); made >= 0) {
            message = "made kind " + std::to_string(map.npcs[(size_t)made].number) + " of it";
            changed = true;
        }
    }
    ImGui::EndDisabled();
    return changed;
}

/* the marks at the values that are the NPC's own, with the way back to the kind's */
FormFields own_marks(const Npc &n, bool edited, uint32_t &back)
{
    FormFields f;

    f.after = [&n, edited, &back](const std::string &key) {
        if (const uint32_t bit = npc_own_bit(key); (n.own & bit) && own_mark("its own", edited)) {
            back = bit;
        }
    };
    return f;
}

/* The form of an NPC whose kind others have too: its place, what may be its own, and the kind's to read. True when Apply
   was pressed. */
bool placed_npc_form(Editor &ed, const MapData &map, NpcUi &ui, const SpriteChoice &choice, std::string &message)
{
    const Npc &n = map.npcs[(size_t)ui.selected];
    uint32_t back = 0;
    FormFields mine = own_marks(n, !same_fields(ui.form, ui.base), back), rest;
    TomlTable read = n.table;
    RefLists refs;

    mine.shows = npc_own_or_place;
    const bool apply = record_form(ui.form, ui.base, map.npc_schema, map, &char_flag_table(), &choice,
                                   RecordKind::Character, mine);

    ImGui::Spacing();
    if (ImGui::CollapsingHeader("From the kind (to read)")) {
        refs.map = &map;
        rest.shows = [](const std::string &key) {
            return !npc_own_or_place(key) && !npc_field_hidden(key);
        };
        ImGui::PushID("from the kind");
        ImGui::Indent(8);
        grouped_fields(read, refs, &char_flag_table(), nullptr, RecordKind::Character, false, rest);
        ImGui::Unindent(8);
        ImGui::PopID();
    }
    if (back) {
        ed.use_npc_kinds_values(ui.selected, back, message);
    }
    return apply;
}

/* The form of a kind, or of an NPC that is the only one of its kind: every field, but a kind that has NPCs has no place.
   True when Apply was pressed. */
bool whole_npc_form(Editor &ed, const MapData &map, NpcUi &ui, const SpriteChoice &choice, bool placed,
                    std::string &message)
{
    const Npc &n = map.npcs[(size_t)ui.selected];
    const bool placeless = placed && !n.kind();
    uint32_t back = 0;
    FormFields all = own_marks(n, !same_fields(ui.form, ui.base), back);

    all.shows = [placeless](const std::string &key) {
        return !npc_field_hidden(key) && !(placeless && npc_place_field(key));
    };
    const bool apply =
            record_form(ui.form, ui.base, map.npc_schema, map, &char_flag_table(), &choice, RecordKind::Character, all);

    if (back) {
        ed.use_npc_kinds_values(ui.selected, back, message);
    }
    return apply;
}

} // namespace

std::string armed_npc_name(const MapData &map, const NpcUi &ui)
{
    const Npc &kind = map.npcs[(size_t)ui.armed];

    return (ui.armed_own.empty() ? kind.name : table_string(ui.armed_own, "name")) + " (" +
           std::to_string(kind.number) + ")";
}

ItemPanelResult npc_panel(Editor &ed, MapData &map, SpriteStore &store, NpcUi &ui, const SpriteChoice &choice)
{
    ItemPanelResult out;

    if (ui.selected >= (int)map.npcs.size()) {
        ui.selected = -1;
    }
    if (ui.selected < 0) {
        return out;
    }
    const Npc &n = map.npcs[(size_t)ui.selected];

    if (n.deleted) {
        ui.selected = -1;
        return out;
    }
    if (ui.form_for != ui.selected || !same_fields(ui.base, n.table)) {
        if (ui.form_for != ui.selected) {
            ui.users = character_users(map, n.number);
        }
        ui.form = n.table;
        ui.base = n.table;
        ui.form_for = ui.selected;
    }
    const int of = n.kind() ? map.npc_index(n.kind()) : -1;
    const std::vector<int> placed = map.placed_npcs_of(n.kind() ? n.kind() : n.number);

    ImGui::Text("%s %d: %s", n.on_map() ? "NPC" : "Kind", n.number, n.name.c_str());
    if (ui.armed >= 0 && ui.armed < (int)map.npcs.size()) {
        ImGui::TextColored(GOOD, "Click the map to add: %s", armed_npc_name(map, ui).c_str());
    }
    if (n.on_map()) {
        ImGui::TextDisabled("at %d, %d - %s", n.x, n.y, n.file.c_str());
    } else {
        ImGui::TextDisabled("level %d - %s", npc_level(n.table), n.file.c_str());
    }
    if (n.on_map()) {
        if (ImGui::Button("Go to")) {
            out.centre = true;
        }
        same_line_if_fits("Duplicate");
        if (ImGui::Button("Duplicate")) {
            const int copy = ed.duplicate_npc(ui.selected, out.message);

            if (copy >= 0) {
                ui.selected = copy;
            }
        }
        same_line_if_fits("Take off the map");
        if (ImGui::Button("Take off the map")) {
            out.message = missed_note(map, {ui.selected});
            ed.move_npc(ui.selected, 0, 0, out.message);
            return out;
        }
    } else if (kind_buttons(ed, map, ui, placed, out)) {
        return out;
    }
    for (const std::string &user : ui.users) {
        ImGui::PushStyleColor(ImGuiCol_Text, NOTE);
        ImGui::TextWrapped("Needed by %s", user.c_str());
        ImGui::PopStyleColor();
    }
    if (of >= 0 && kind_of_npc(ed, map, ui, map.npcs[(size_t)of], placed, out.message)) {
        return out;
    }
    form_preview(store, ui.form, form_sprite(ui.form), form_sprite(ui.form));
    ImGui::Separator();
    if (of >= 0 && placed.size() > 1 ? placed_npc_form(ed, map, ui, choice, out.message)
                                     : whole_npc_form(ed, map, ui, choice, !placed.empty(), out.message)) {
        if (ed.replace_npc(ui.selected, ui.form, out.message)) {
            ui.base = map.npcs[(size_t)ui.selected].table;
            ui.form = ui.base;
        }
    }
    return out;
}

ItemPanelResult npc_bulk_panel(Editor &ed, MapData &map, NpcUi &ui, const std::vector<int> &npcs,
                               const SpriteChoice &choice)
{
    ItemPanelResult out;

    if (npcs != ui.bulk_for) { /* another set of NPCs: start the form again */
        ui.bulk_for = npcs;
        ui.bulk_form.clear();
        ui.bulk_touched.clear();
    }
    ImGui::Text("%zu NPCs selected", npcs.size());
    ImGui::TextWrapped("A field they all share shows its value; \"different\" ones keep each NPC's own value unless "
                       "you change them. Whatever you change here is set on all of them. What comes from their kinds "
                       "is changed there.");
    /* every key any of them has, in schema order, and whether its value is the same in all */
    auto value_text = [](const TomlValue &v) {
        TomlTable t;

        t.emplace_back("k", v);
        RecordFile r;

        r.table = t;
        return record_text(r);
    };
    std::vector<std::string> keys;
    std::map<std::string, std::pair<int, bool>> info; /* key -> (how many have it, all the same) */
    std::map<std::string, std::string> first_text;

    for (int index : npcs) {
        for (const auto &kv : map.npcs[(size_t)index].table) {
            if (!npc_own_or_place(kv.first)) {
                continue;
            }
            auto it = info.find(kv.first);
            const std::string text = value_text(kv.second);

            if (it == info.end()) {
                info[kv.first] = {1, true};
                first_text[kv.first] = text;
                keys.push_back(kv.first);
            } else {
                it->second.first++;
                it->second.second = it->second.second && first_text[kv.first] == text;
            }
        }
    }
    std::stable_sort(keys.begin(), keys.end(), [&](const std::string &a, const std::string &b) {
        const auto &o = map.npc_schema.order;

        return std::find(o.begin(), o.end(), a) < std::find(o.begin(), o.end(), b);
    });
    const bool edited = !ui.bulk_touched.empty();

    ImGui::BeginDisabled(!edited);
    if (ImGui::Button("Apply to all")) {
        TomlTable set;

        for (const auto &kv : ui.bulk_form) {
            if (ui.bulk_touched.count(kv.first)) {
                set.push_back(kv);
            }
        }
        if (ed.set_npc_fields(npcs, set, out.message)) {
            out.message =
                    "changed " + std::to_string(set.size()) + " fields on " + std::to_string(npcs.size()) + " NPCs";
            ui.bulk_form.clear();
            ui.bulk_touched.clear();
        }
    }
    same_line_if_fits("Revert");
    if (ImGui::Button("Revert")) {
        ui.bulk_form.clear();
        ui.bulk_touched.clear();
    }
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##bulkadd", "add a field to all...")) {
        for (const std::string &key : map.npc_schema.order) {
            if (npc_own_or_place(key) && !table_find(ui.bulk_form, key) &&
                (!info.count(key) || info[key].first < (int)npcs.size()) && ImGui::Selectable(key.c_str())) {
                table_set(ui.bulk_form, key, map.npc_schema.zero_for(key));
                ui.bulk_touched.insert(key);
            }
        }
        ImGui::EndCombo();
    }
    if (ImGui::BeginTable("##bulkfields", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY,
                          ImVec2(0, std::max(240.f, ImGui::GetContentRegionAvail().y)))) {
        ImGui::TableSetupColumn("key", ImGuiTableColumnFlags_WidthFixed, 110);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
        for (const std::string &key : keys) {
            const auto &[count, same] = info[key];

            if (key == "x" || key == "y") {
                continue; /* where each stands is not set for all at once */
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(key.c_str());
            ImGui::TableNextColumn();
            TomlValue *shown = nullptr;

            for (auto &kv : ui.bulk_form) {
                if (kv.first == key) {
                    shown = &kv.second;
                }
            }
            if (!shown && same && count == (int)npcs.size()) { /* shared: show the value, edit it in place */
                table_set(ui.bulk_form, key, *table_find(map.npcs[(size_t)npcs[0]].table, key));
                for (auto &kv : ui.bulk_form) {
                    if (kv.first == key) {
                        shown = &kv.second;
                    }
                }
            }
            if (shown) {
                if (field_widget(key, *shown, &char_flag_table(), &choice, RecordKind::Character, ui.bulk_form)) {
                    ui.bulk_touched.insert(key);
                }
            } else { /* they differ (or only some have it) */
                ImGui::PushID(key.c_str());
                ImGui::TextColored(NOTE, count < (int)npcs.size() ? "only %d have it" : "different", count);
                same_line_if_fits("set for all");
                if (ImGui::SmallButton("set for all")) {
                    table_set(ui.bulk_form, key, *table_find(map.npcs[(size_t)npcs[0]].table, key));
                    ui.bulk_touched.insert(key);
                }
                ImGui::PopID();
            }
        }
        for (auto &kv : ui.bulk_form) { /* fields added to all, not among the NPCs' own */
            if (info.count(kv.first)) {
                continue;
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kv.first.c_str());
            ImGui::TableNextColumn();
            if (field_widget(kv.first, kv.second, &char_flag_table(), &choice, RecordKind::Character, ui.bulk_form)) {
                ui.bulk_touched.insert(kv.first);
            }
        }
        ImGui::EndTable();
    }
    return out;
}

ItemPanelResult template_panel(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui)
{
    ItemPanelResult out;

    if (ui.selected != ui.edit_selected_seen || ui.edit_template >= (int)map.item_templates.size() ||
        (ui.edit_template >= 0 && map.item_templates[(size_t)ui.edit_template].deleted)) {
        ui.edit_template = -1; /* the user picked something else, or the template went (undo) */
    }
    if (ui.edit_template < 0) {
        return out;
    }
    ItemTemplate &t = map.item_templates[(size_t)ui.edit_template];

    if (ui.template_form_for != ui.edit_template || !same_fields(ui.template_base, t.table)) {
        ui.template_form = t.table;
        ui.template_base = t.table;
        ui.template_form_for = ui.edit_template;
    }
    const std::vector<int> placed = map.placed_of(t.number);

    ImGui::Text("Kind %d", t.number);
    ImGui::TextDisabled("%s", t.file.empty() ? "(not saved yet)" : t.file.c_str());
    if (placed.empty()) {
        ImGui::TextWrapped("None is placed on the map.");
    } else {
        ImGui::TextColored(NOTE, "%zu placed", placed.size());
        ImGui::TextWrapped(
                "What you change here changes on all of them, except for the values that are an item's own.");
        if (ImGui::Button("Go to the next one")) {
            const auto after = std::upper_bound(placed.begin(), placed.end(), ui.selected);

            ui.selected = ui.edit_selected_seen = after == placed.end() ? placed.front() : *after;
            out.centre = true;
        }
    }
    if (ImGui::Button("Duplicate as a new kind")) {
        const int copy = ed.add_item_template(t.table, out.message);

        if (copy >= 0) {
            ui.edit_template = copy;
            out.message = "kind " + std::to_string(map.item_templates[(size_t)copy].number) + " made";
        }
        return out;
    }
    same_line_if_fits("Close");
    if (ImGui::Button("Close")) {
        ui.edit_template = -1;
        return out;
    }
    form_preview(store, ui.template_form, form_sprite(ui.template_form));
    ImGui::Separator();
    if (record_form(ui.template_form, ui.template_base, map.item_schema, map, &item_flag_table(), &ui.choice,
                    RecordKind::Item) &&
        ed.replace_item_template(ui.edit_template, ui.template_form, out.message)) {
        ui.template_base = map.item_templates[(size_t)ui.edit_template].table;
        ui.template_form = ui.template_base;
    }
    return out;
}

void placed_item_list(const MapData &map, ItemUi &ui)
{
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##placedfilter", "filter by name, number, x,y or text", ui.filter, sizeof(ui.filter));
    const std::string want = lower_text(ui.filter);
    std::vector<int> shown;

    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &it = map.items[i];

        if (it.deleted || it.family != ui.family) {
            continue;
        }
        if (!want.empty() &&
            !filter_passes(want, it, {it.name, table_string(it.table, "description")}, {std::to_string(it.number)})) {
            continue;
        }
        shown.push_back((int)i);
    }
    sort_rows_by_number(map.items, shown);
    ImGui::TextDisabled("%zu items", shown.size());
    item_rows("##placed", {{"No.", 52}, {"Name", 0}, {"At", 78}}, true, map, ui, shown.size(), [&](size_t n) {
        const PlacedItem &it = map.items[(size_t)shown[n]];

        return ItemRow{shown[n],
                       {std::to_string(it.number), it.name, place_text(it)},
                       table_string(it.table, "description"),
                       {}};
    });
}

void template_list(const MapData &map, ItemUi &ui)
{
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", "filter by name or number", ui.filter, sizeof(ui.filter));
    const std::string want = lower_text(ui.filter);
    std::vector<int> shown;

    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##driver", ui.driver < 0 ? "any driver" : driver_title(ui.driver).c_str())) {
        if (ImGui::Selectable("any driver", ui.driver < 0)) {
            ui.driver = -1;
        }
        for (int d : drivers_in_use(map.item_templates)) {
            if (family_of_driver(d) != ui.family) {
                continue;
            }
            const std::string title = std::to_string(d) + "  " + driver_title(d);

            if (ImGui::Selectable(title.c_str(), ui.driver == d)) {
                ui.driver = d;
            }
        }
        ImGui::EndCombo();
    }
    for (size_t i = 0; i < map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[i];

        if (t.deleted || family_of(t.table) != ui.family ||
            (ui.driver >= 0 && table_int(t.table, "driver") != ui.driver)) {
            continue;
        }
        if (want.empty() || has_text(t.name, want) || std::to_string(t.number) == want) {
            shown.push_back((int)i);
        }
    }
    sort_rows_by_number(map.item_templates, shown);
    ImGui::BeginDisabled(ui.armed < 0 || ui.armed >= (int)map.item_templates.size());
    if (ImGui::Button("Edit the selected kind")) {
        ui.edit_template = ui.armed;
        ui.edit_selected_seen = ui.selected;
    }
    ImGui::EndDisabled();
    if (!begin_list("##templates", {{"No.", 46}, {"Name", 0}}, true)) {
        return;
    }
    ImGuiListClipper clip;

    clip.Begin((int)shown.size());
    while (clip.Step()) {
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
            const ItemTemplate &t = map.item_templates[(size_t)shown[(size_t)row]];
            char label[160];

            snprintf(label, sizeof(label), "%s", t.name.c_str());
            if (table_int(t.table, "driver") == IDR_GREENBALL) { /* all named alike: say which greenling */
                const std::vector<int> made = spawned_templates(t.table);
                const Npc *n = made.empty() ? nullptr : char_template(map, made[0]);

                if (n) {
                    snprintf(label, sizeof(label), "%s: %s", t.name.c_str(), n->name.c_str());
                }
            }
            ImGui::PushID(t.number); /* a popup per row: its id must differ from the other rows' */
            if (list_row(std::to_string(t.number).c_str(), ui.armed == shown[(size_t)row])) {
                ui.arm(shown[(size_t)row]);
                ui.selected = -1; /* the map item's form would look like the picked template's */
            }
            if (ImGui::BeginPopupContextItem("##templatemenu")) {
                ImGui::TextDisabled("Kind %d: %s", t.number, t.name.c_str());
                if (ImGui::MenuItem("Place it (then click a free tile)")) {
                    ui.arm(shown[(size_t)row]);
                }
                if (ImGui::MenuItem("Edit the kind")) {
                    ui.edit_template = shown[(size_t)row];
                    ui.edit_selected_seen = ui.selected;
                }
                if (ImGui::MenuItem("Copy the number")) {
                    ImGui::SetClipboardText(std::to_string(t.number).c_str());
                }
                ImGui::EndPopup();
            }
            list_cell(label);
            ImGui::PopID();
        }
    }
    end_list();
}

int npc_list(const MapData &map, NpcUi &ui)
{
    int picked = -1;

    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##npcfilter", "filter by name or number", ui.filter, sizeof(ui.filter));
    const std::string want = lower_text(ui.filter);
    std::vector<int> shown;

    if (ImGui::RadioButton("On the map", !ui.templates)) {
        ui.templates = false;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Kinds", ui.templates)) {
        ui.templates = true;
    }
    if (ui.templates) {
        ImGui::TextDisabled("pick one, then click the map to place it");
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##cgroup", char_group_name(ui.group))) {
            for (int g = 0; g < CHAR_GROUPS; g++) {
                if (ImGui::Selectable(char_group_name((CharGroup)g), ui.group == (CharGroup)g)) {
                    ui.group = (CharGroup)g;
                }
            }
            ImGui::EndCombo();
        }
    }
    const std::map<int, int> counts = placed_counts(map);
    const auto count = [&counts](const Npc &n) {
        const auto at = counts.find(n.number);

        return at == counts.end() ? 0 : at->second;
    };

    for (size_t i = 0; i < map.npcs.size(); i++) {
        const Npc &n = map.npcs[i];

        if (n.deleted || n.on_map() == ui.templates || (ui.templates && !in_char_group(n, ui.group, count(n) > 0))) {
            continue;
        }
        if (want.empty() || has_text(n.name, want) || std::to_string(n.number) == want) {
            shown.push_back((int)i);
        }
    }
    sort_rows_by_number(map.npcs, shown);
    if (!(ui.templates ? begin_list("##npckinds", {{"No.", 46}, {"Name", 0}, {"Level", 44}, {"Placed", 50}}, true)
                       : begin_list("##npcs", {{"No.", 46}, {"Name", 0}}, true))) {
        return picked;
    }
    ImGuiListClipper clip;

    clip.Begin((int)shown.size());
    while (clip.Step()) {
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
            const Npc &n = map.npcs[(size_t)shown[(size_t)row]];
            ImGui::PushID(n.number); /* a popup per row: its id must differ from the other rows' */
            if (list_row(std::to_string(n.number).c_str(),
                         ui.templates ? ui.armed == shown[(size_t)row] : ui.selected == shown[(size_t)row])) {
                if (ui.templates) {
                    ui.arm(shown[(size_t)row]); /* its form shows, and a click on the map places one */
                }
                picked = shown[(size_t)row];
            }
            if (ui.templates && count(n) && ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s", kind_areas(map, n.number).c_str());
            }
            if (ImGui::BeginPopupContextItem("##npcmenu")) {
                ImGui::TextDisabled("%s %d: %s", ui.templates ? "Kind" : "NPC", n.number, n.name.c_str());
                if (ImGui::MenuItem(ui.templates ? "Place it (then click a tile)" : "Select it and go to it")) {
                    if (ui.templates) {
                        ui.arm(shown[(size_t)row]);
                    }
                    picked = shown[(size_t)row];
                }
                if (ImGui::MenuItem("Copy the number")) {
                    ImGui::SetClipboardText(std::to_string(n.number).c_str());
                }
                ImGui::EndPopup();
            }
            list_cell(n.name.c_str());
            if (ui.templates) {
                list_cell(std::to_string(npc_level(n.table)).c_str());
                list_cell(std::to_string(count(n)).c_str());
            }
            ImGui::PopID();
        }
    }
    end_list();
    return picked;
}
