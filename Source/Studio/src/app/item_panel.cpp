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
#include <map>
#include <mutex>
#include <cstring>
#include <cstdint>
#include "imgui.h"
#include "app/help_marker.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/pack_import.h"
#include "app/sprite_cell.h"
#include "app/sprite_label.h"
#include "app/template_picker.h"
#include "Common/skill_table.h"
#include "world/field_groups.h"
#include "world/field_help.h"
#include "world/field_labels.h"
#include "world/field_refs.h"
#include "world/list_order.h"
#include "world/named_flags.h"
#include "world/template_filter.h"
#include "world/record_file.h"
#include "world/spawners.h"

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

/* the file the native dialog chose, handed over from its thread */
struct PickedFile {
    std::mutex lock;
    std::string path;
    bool fresh = false;
};
PickedFile picked_file;

void SDLCALL file_dialog_done(void *, const char *const *list, int)
{
    if (list && list[0]) {
        std::lock_guard<std::mutex> guard(picked_file.lock);

        picked_file.path = list[0];
        picked_file.fresh = true;
    }
}

/* "Import a new sprite": a PNG file becomes the next free sprite number (kept for sprites made later) and is chosen.
   Returns the number, or 0 while nothing was imported. */
int import_sprite(const SpriteChoice &choice)
{
    static char path[512];
    static int number = 0;
    static std::string note;
    int made = 0;

    if (!choice.files) {
        return 0;
    }
    {
        std::lock_guard<std::mutex> guard(picked_file.lock);

        if (picked_file.fresh) {
            snprintf(path, sizeof(path), "%s", picked_file.path.c_str());
            picked_file.fresh = false;
        }
    }
    if (number <= 0 || choice.files->has_file(number)) {
        number = choice.files->next_free();
    }
    ImGui::TextUnformatted("Import a new sprite from a PNG file");
    ImGui::SetNextItemWidth(-110);
    ImGui::InputTextWithHint("##importpath", "path of the PNG file", path, sizeof(path));
    same_line_if_fits("Browse...");
    if (ImGui::Button("Browse...")) {
        static const SDL_DialogFileFilter filters[] = {{"PNG pictures", "png"}};

        SDL_ShowOpenFileDialog(file_dialog_done, nullptr, choice.window, filters, 1, nullptr, false);
    }
    ImGui::SetNextItemWidth(110);
    ImGui::InputInt("##importnr", &number, 0);
    ImGui::SameLine();
    ImGui::TextDisabled("the number (next free: %d)", choice.files->next_free());
    ImGui::TextDisabled("%d to %d are kept for new sprites; an item holds no more than %d", FIRST_NEW_SPRITE,
                        ITEM_SPRITE_MAX, ITEM_SPRITE_MAX);
    ImGui::BeginDisabled(!path[0]);
    if (ImGui::Button("Import and use it")) {
        if (choice.files->import_png(path, number, true, note)) {
            made = number;
            note.clear();
            path[0] = 0;
            number = 0;
            if (choice.imported) {
                choice.imported(made);
            }
        }
    }
    ImGui::EndDisabled();
    static int sheet_cols = 4, sheet_rows = 1;

    ImGui::TextDisabled("or cut that picture into a sheet of equal cells (empty cells are skipped):");
    if (begin_list("##sheet", {{"columns", 0}, {"rows", 0}}, false)) {
        ImGui::TableNextRow();
        box_cell();
        ImGui::InputInt("##cols", &sheet_cols, 0);
        box_cell();
        ImGui::InputInt("##rows", &sheet_rows, 0);
        end_list();
    }
    ImGui::BeginDisabled(!path[0]);
    if (ImGui::Button("Cut into sprites")) {
        std::vector<int> cut;

        if (choice.files->import_sheet(path, sheet_cols, sheet_rows, number, cut, note)) {
            note = "made sprites " + std::to_string(cut.front()) + " to " + std::to_string(cut.back());
            made = cut.front();
            path[0] = 0;
            number = 0;
            for (int nr : cut) {
                if (choice.imported) {
                    choice.imported(nr);
                }
            }
        }
    }
    ImGui::EndDisabled();
    if (!note.empty()) {
        ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", note.c_str());
    }
    ImGui::Separator();
    if (const int from_pack = pack_import(choice); from_pack > 0 && made == 0) {
        made = from_pack;
    }
    return made;
}

/* a button for each sprite of the item that opens the grid of sprites to choose from */
bool sprite_buttons(TomlValue &arr, const SpriteChoice &choice)
{
    static int open_for = -1; /* the element being chosen */
    static char filter[16];
    bool changed = false;

    for (size_t i = 0; i < arr.array.size(); i++) {
        const Sprite *s = choice.store->get((int)arr.array[i].integer);
        char label[32];

        snprintf(label, sizeof(label), "sprite %zu...", i);
        (void)s;
        sprite_chip(*choice.store, (int)arr.array[i].integer, "unnamed sprite", 48);
        if (ImGui::Button(label)) {
            open_for = (int)i;
            ImGui::OpenPopup("Choose a sprite");
        }
    }
    ImGui::SetNextWindowSize(ImVec2(520, 520), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Choose a sprite", nullptr)) {
        if (const int made = import_sprite(choice); made > 0 && open_for >= 0 && (size_t)open_for < arr.array.size()) {
            arr.array[(size_t)open_for].integer = made;
            changed = true;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetNextItemWidth(120);
        ImGui::InputTextWithHint("##sf", "number", filter, sizeof(filter));
        same_line_if_fits("None (0)");
        if (ImGui::Button("None (0)") && open_for >= 0 && (size_t)open_for < arr.array.size()) {
            arr.array[(size_t)open_for].integer = 0;
            changed = true;
            ImGui::CloseCurrentPopup();
        }
        same_line_if_fits("Cancel");
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        static bool unused_too = false;

        if (choice.everything) {
            ImGui::Checkbox("also the sprites nothing uses yet (interface pictures too)", &unused_too);
        }
        const std::vector<int> &list = unused_too && choice.everything ? *choice.everything : *choice.sprites;
        const std::string want = filter;
        std::vector<int> shown;

        for (int nr : list) {
            if (want.empty() || std::to_string(nr).find(want) != std::string::npos) {
                shown.push_back(nr);
            }
        }
        sprite_zoom_slider();
        const int columns = sprite_cell_columns();
        ImGuiListClipper clip;

        ImGui::BeginChild("##sprites");
        clip.Begin(((int)shown.size() + columns - 1) / columns, sprite_cell_height() + ImGui::GetStyle().ItemSpacing.y);
        while (clip.Step()) {
            for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
                for (int col = 0; col < columns && row * columns + col < (int)shown.size(); col++) {
                    const int nr = shown[(size_t)(row * columns + col)];
                    const Sprite *s = choice.store->get(nr);

                    if (col) {
                        ImGui::SameLine();
                    }
                    ImGui::PushID(nr);
                    const bool hit = sprite_cell(s, open_for >= 0 && (size_t)open_for < arr.array.size() &&
                                                            arr.array[(size_t)open_for].integer == nr);

                    if (ImGui::IsItemHovered()) {
                        sprite_cell_tooltip(nr, s);
                    }
                    if (ImGui::BeginPopupContextItem("##cellmenu")) {
                        ImGui::TextDisabled("Sprite %d", nr);
                        if (ImGui::MenuItem("Copy the number")) {
                            ImGui::SetClipboardText(std::to_string(nr).c_str());
                        }
                        ImGui::EndPopup();
                    }
                    if (hit && open_for >= 0 && (size_t)open_for < arr.array.size()) {
                        arr.array[(size_t)open_for].integer = nr;
                        changed = true;
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::PopID();
                }
            }
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }
    return changed;
}

} // namespace

bool sprite_field(TomlValue &arr, const SpriteChoice &choice)
{
    return choice.store && choice.sprites && sprite_buttons(arr, choice);
}

namespace {

/* the lists a number that points to a template, or a skill, is chosen from; each made when a form first needs it */
struct RefLists {
    const MapData *map = nullptr;
    std::vector<PickEntry> items, chars, skills;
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
        if (ref != RefKind::None) {
            changed = ref_pick(*refs, ref, "##ref", n, ref == RefKind::Skill ? "(no skill)" : "(none)");
            if (changed) {
                v.integer = n;
            }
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
        if (key == "tint") { /* the colour the sprite is multiplied by: 0xRRGGBB, 0 = none (GPU renderer) */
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
                ImGui::SetTooltip("the sprite's colours are multiplied by this colour: white or none = unchanged");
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
            if (key == "sprite" && choice && choice->store && choice->sprites) {
                changed |= sprite_buttons(v, *choice);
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

/* Apply and Revert, a field to add, the field table. Returns true when Apply was pressed (the caller stores the form).
   `form` is what is edited, `base` what it was made from. */
bool record_form(TomlTable &form, const TomlTable &base, Schema &schema, const MapData &map,
                 const std::vector<NamedFlag> *flags, const SpriteChoice *choice, RecordKind kind)
{
    RefLists refs;

    refs.map = &map;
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
        ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), "not applied");
    }
    /* a field the record does not have yet */
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##add", "add a field...")) {
        for (const std::string &key : schema.order) {
            if (!table_find(form, key) && ImGui::Selectable(key.c_str())) {
                table_set(form, key, schema.zero_for(key));
                schema.sort(form);
            }
        }
        ImGui::EndCombo();
    }
    /* the fields in groups, each folded under its heading (the id is the title alone: the count in the label
       changes, the open or closed heading stays as it is from one record to the next) */
    const std::vector<FieldGroup> &order = group_order(kind);

    for (FieldGroup g : order) {
        std::vector<TomlTable::iterator> mine;

        for (auto it = form.begin(); it != form.end(); ++it) {
            FieldGroup of = field_group(kind, it->first);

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
            field_widget(it->first, it->second, flags, choice, kind, form, &refs);
        }
        ImGui::PopID();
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

int import_window(const SpriteChoice &choice, bool &open)
{
    int made = 0;

    if (!open) {
        return 0;
    }
    ImGui::SetNextWindowSize(ImVec2(520, 520), ImGuiCond_Appearing);
    if (ImGui::Begin("Import sprites", &open)) {
        static int last = 0;

        if (const int now = import_sprite(choice); now > 0) {
            made = last = now;
        }
        if (last > 0) {
            ImGui::TextColored(ImVec4(0.5f, 1, 0.5f, 1), "Imported as sprite %d", last);
        }
        ImGui::TextWrapped("A new sprite gets the next free number from %d up. Pick it in an item's sprite chooser.",
                           FIRST_NEW_SPRITE);
    }
    ImGui::End();
    return made;
}

void follow_item(ItemUi &ui, const PlacedItem &it)
{
    if (ui.form_for != ui.selected || !same_fields(ui.base, it.table)) {
        ui.form = it.table;
        ui.base = it.table;
        ui.form_for = ui.selected;
    }
}

bool item_fields(MapData &map, ItemUi &ui)
{
    return record_form(ui.form, ui.base, map.item_schema, map, &item_flag_table(), &ui.choice, RecordKind::Item);
}

ItemPanelResult item_panel(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui)
{
    ItemPanelResult out;

    if (ui.selected >= (int)map.items.size() || (ui.selected >= 0 && map.items[(size_t)ui.selected].deleted)) {
        ui.selected = -1;
    }
    if (ui.armed >= 0 && ui.armed < (int)map.item_templates.size()) {
        const ItemTemplate &t = map.item_templates[(size_t)ui.armed];

        ImGui::TextColored(ImVec4(0.5f, 1, 0.5f, 1), "Click the map to place: %s (%d)", t.name.c_str(), t.number);
        same_line_if_fits("Stop");
        if (ImGui::SmallButton("Stop")) {
            ui.armed = -1;
        }
        form_preview(store, t.table, form_sprite(t.table));
        if (ImGui::Button("Edit this template")) {
            ui.edit_template = ui.armed;
            ui.edit_selected_seen = ui.selected;
        }
    }
    if (ui.selected < 0) {
        return out;
    }
    if (ui.armed >= 0) {
        ImGui::Separator();
        ImGui::TextColored(ImVec4(1, 0.8f, 0.4f, 1), "Below: one item on the map, not the template");
    }
    PlacedItem &it = map.items[(size_t)ui.selected];

    follow_item(ui, it);
    ImGui::Text("Item %d at %d, %d", it.number, it.x, it.y);
    ImGui::TextDisabled("%s", it.file.empty() ? "(not saved yet)" : it.file.c_str());
    if (ImGui::Button("Delete")) {
        ed.delete_item(ui.selected);
    }
    same_line_if_fits("Duplicate");
    if (ImGui::Button("Duplicate")) {
        const int copy = ed.duplicate_item(ui.selected, out.message);

        if (copy >= 0) {
            ui.selected = copy;
        }
    }
    same_line_if_fits("Go to");
    if (ImGui::Button("Go to")) {
        out.centre = true;
    }
    form_preview(store, ui.form, form_sprite(ui.form));
    if (const std::string driver = driver_title((int)table_int(ui.form, "driver")); !driver.empty()) {
        ImGui::TextWrapped("driver %s", driver.c_str());
    }
    ImGui::Separator();
    if (item_fields(map, ui) && ed.replace_item(ui.selected, ui.form, out.message)) {
        ui.base = map.items[(size_t)ui.selected].table;
        ui.form = ui.base;
    }
    return out;
}

ItemPanelResult npc_panel(Editor &ed, MapData &map, SpriteStore &store, NpcUi &ui)
{
    ItemPanelResult out;

    if (ui.selected >= (int)map.npcs.size()) {
        ui.selected = -1;
    }
    if (ui.selected < 0) {
        return out;
    }
    Npc &n = map.npcs[(size_t)ui.selected];

    if (ui.form_for != ui.selected || !same_fields(ui.base, n.table)) {
        ui.form = n.table;
        ui.base = n.table;
        ui.form_for = ui.selected;
    }
    ImGui::Text("%s %d: %s", n.on_map() ? "NPC" : "Template", n.number, n.name.c_str());
    if (ui.armed >= 0 && ui.armed < (int)map.npcs.size()) {
        ImGui::TextColored(ImVec4(0.5f, 1, 0.5f, 1), "Click the map to add: %s (%d)",
                           map.npcs[(size_t)ui.armed].name.c_str(), map.npcs[(size_t)ui.armed].number);
    }
    if (n.on_map()) {
        ImGui::TextDisabled("at %d, %d - %s", n.x, n.y, n.file.c_str());
    } else {
        ImGui::TextDisabled("not on the map - %s", n.file.c_str());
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
            ed.move_npc(ui.selected, 0, 0, out.message);
        }
    }
    form_preview(store, ui.form, form_sprite(ui.form) + idle_sprite_offset(n.dir), form_sprite(ui.form));
    ImGui::Separator();
    if (record_form(ui.form, ui.base, map.npc_schema, map, &char_flag_table(), nullptr, RecordKind::Character) &&
        ed.replace_npc(ui.selected, ui.form, out.message)) {
        ui.base = map.npcs[(size_t)ui.selected].table;
        ui.form = ui.base;
    }
    return out;
}

ItemPanelResult npc_bulk_panel(Editor &ed, MapData &map, NpcUi &ui, const std::vector<int> &npcs)
{
    ItemPanelResult out;

    if (npcs != ui.bulk_for) { /* another set of NPCs: start the form again */
        ui.bulk_for = npcs;
        ui.bulk_form.clear();
        ui.bulk_touched.clear();
    }
    ImGui::Text("%zu NPCs selected", npcs.size());
    ImGui::TextWrapped("A field they all share shows its value; \"different\" ones keep each NPC's own value unless "
                       "you change them. Whatever you change here is set on all of them.");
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
            if (!table_find(ui.bulk_form, key) && (!info.count(key) || info[key].first < (int)npcs.size()) &&
                ImGui::Selectable(key.c_str())) {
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
                if (field_widget(key, *shown, &char_flag_table(), nullptr, RecordKind::Character, ui.bulk_form)) {
                    ui.bulk_touched.insert(key);
                }
            } else { /* they differ (or only some have it) */
                ImGui::PushID(key.c_str());
                ImGui::TextColored(ImVec4(1, 0.8f, 0.3f, 1), count < (int)npcs.size() ? "only %d have it" : "different",
                                   count);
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
            if (field_widget(kv.first, kv.second, &char_flag_table(), nullptr, RecordKind::Character, ui.bulk_form)) {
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
    ImGui::Text("Template %d", t.number);
    ImGui::TextDisabled("%s", t.file.empty() ? "(not saved yet)" : t.file.c_str());
    ImGui::TextWrapped("Items already placed keep their own copy: only items placed from now on get these fields.");
    if (ImGui::Button("Duplicate as a new template")) {
        const int copy = ed.add_item_template(t.table, out.message);

        if (copy >= 0) {
            ui.edit_template = copy;
            out.message = "template " + std::to_string(map.item_templates[(size_t)copy].number) + " made";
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
    const std::string want = lower(ui.filter);
    std::vector<int> shown;

    for (size_t i = 0; i < map.items.size(); i++) {
        const PlacedItem &it = map.items[i];

        if (it.deleted || family_of(it.table) != ui.family) {
            continue;
        }
        if (!want.empty() && std::to_string(it.number) != want && lower(it.name).find(want) == std::string::npos &&
            (std::to_string(it.x) + "," + std::to_string(it.y)) != want &&
            lower(table_string(it.table, "description")).find(want) == std::string::npos) {
            continue;
        }
        shown.push_back((int)i);
    }
    sort_rows_by_number(map.items, shown);
    ImGui::TextDisabled("%zu items", shown.size());
    if (!begin_list("##placed", {{"No.", 52}, {"Name", 0}, {"At", 78}}, true)) {
        return;
    }
    ImGuiListClipper clip;

    clip.Begin((int)shown.size());
    while (clip.Step()) {
        for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
            const PlacedItem &it = map.items[(size_t)shown[(size_t)row]];
            char at[32];

            snprintf(at, sizeof(at), "(%d,%d)", it.x, it.y);
            ImGui::PushID(it.number);
            if (list_row(std::to_string(it.number).c_str(), ui.selected == shown[(size_t)row])) {
                ui.selected = shown[(size_t)row];
                ui.armed = -1;
                ui.go_to = true;
            }
            if (ImGui::IsItemHovered()) {
                const std::string text = table_string(it.table, "description");

                if (!text.empty()) {
                    ImGui::SetTooltip("%s", text.c_str());
                }
            }
            list_cell(it.name.c_str());
            list_cell(at);
            ImGui::PopID();
        }
    }
    end_list();
}

void template_list(const MapData &map, ItemUi &ui)
{
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", "filter by name or number", ui.filter, sizeof(ui.filter));
    const std::string want = lower(ui.filter);
    std::vector<int> shown;

    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##group", item_group_name(ui.group))) {
        for (int g = 0; g < ITEM_GROUPS; g++) {
            if (ImGui::Selectable(item_group_name((ItemGroup)g), ui.group == (ItemGroup)g)) {
                ui.group = (ItemGroup)g;
            }
        }
        ImGui::EndCombo();
    }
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

        if (t.deleted || family_of(t.table) != ui.family || !in_item_group(t, ui.group, ui.driver)) {
            continue;
        }
        if (want.empty() || lower(t.name).find(want) != std::string::npos || std::to_string(t.number) == want) {
            shown.push_back((int)i);
        }
    }
    sort_rows_by_number(map.item_templates, shown);
    ImGui::BeginDisabled(ui.armed < 0 || ui.armed >= (int)map.item_templates.size());
    if (ImGui::Button("Edit the selected template")) {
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
            if (table_int(t.table, "driver") == driver::GREENBALL) { /* all named alike: say which greenling */
                const std::vector<int> made = spawned_templates(t.table);
                const Npc *n = made.empty() ? nullptr : char_template(map, made[0]);

                if (n) {
                    snprintf(label, sizeof(label), "%s: %s", t.name.c_str(), n->name.c_str());
                }
            }
            ImGui::PushID(t.number); /* a popup per row: its id must differ from the other rows' */
            if (list_row(std::to_string(t.number).c_str(), ui.armed == shown[(size_t)row])) {
                ui.armed = shown[(size_t)row];
                ui.selected = -1; /* the map item's form would look like the picked template's */
            }
            if (ImGui::BeginPopupContextItem("##templatemenu")) {
                ImGui::TextDisabled("Template %d: %s", t.number, t.name.c_str());
                if (ImGui::MenuItem("Place it (then click a free tile)")) {
                    ui.armed = shown[(size_t)row];
                }
                if (ImGui::MenuItem("Edit the template")) {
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
    const std::string want = lower(ui.filter);
    std::vector<int> shown;

    if (ImGui::RadioButton("On the map", !ui.templates)) {
        ui.templates = false;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Templates", ui.templates)) {
        ui.templates = true;
    }
    if (ui.templates) {
        ImGui::TextDisabled("pick one, then click the map to add an NPC made from it");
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
    for (size_t i = 0; i < map.npcs.size(); i++) {
        const Npc &n = map.npcs[i];

        if (n.deleted || n.on_map() == ui.templates || (ui.templates && !in_char_group(n, ui.group))) {
            continue;
        }
        if (want.empty() || lower(n.name).find(want) != std::string::npos || std::to_string(n.number) == want) {
            shown.push_back((int)i);
        }
    }
    sort_rows_by_number(map.npcs, shown);
    if (!begin_list("##npcs", {{"No.", 46}, {"Name", 0}}, true)) {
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
                    ui.armed = shown[(size_t)row];
                } else {
                    picked = shown[(size_t)row];
                }
            }
            if (ImGui::BeginPopupContextItem("##npcmenu")) {
                ImGui::TextDisabled("%s %d: %s", ui.templates ? "Template" : "NPC", n.number, n.name.c_str());
                if (ImGui::MenuItem(ui.templates ? "Place it (then click a tile)" : "Select it and go to it")) {
                    if (ui.templates) {
                        ui.armed = shown[(size_t)row];
                    } else {
                        picked = shown[(size_t)row];
                    }
                }
                if (ImGui::MenuItem("Copy the number")) {
                    ImGui::SetClipboardText(std::to_string(n.number).c_str());
                }
                ImGui::EndPopup();
            }
            list_cell(n.name.c_str());
            ImGui::PopID();
        }
    }
    end_list();
    return picked;
}
