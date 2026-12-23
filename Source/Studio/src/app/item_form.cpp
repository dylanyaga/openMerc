/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/item_form.h"

#include "imgui.h"
#include "app/colours.h"
#include "app/label_above.h"
#include "app/sprite_label.h"
#include "edit/makers.h"
#include "world/area_names.h"
#include "world/item_family.h"
#include "world/mine_walls.h"
#include "world/record_file.h"

bool armed_template(const MapData &map, ItemUi &ui, const std::string &more)
{
    if (ui.armed < 0 || ui.armed >= (int)map.item_templates.size()) {
        return false;
    }
    const ItemTemplate &t = map.item_templates[(size_t)ui.armed];

    const std::string name = ui.armed_own.empty() ? t.name : table_string(ui.armed_own, "name");

    ImGui::TextColored(GOOD, "Click the map to place: %s (%d)%s", name.c_str(), t.number, more.c_str());
    same_line_if_fits("Stop");
    if (ImGui::SmallButton("Stop")) {
        ui.arm(-1);
    }
    return ui.armed >= 0;
}

void mine_wall_wires(const MapData &map, const PlacedItem &it, MapView &view)
{
    for (const auto &[x, y] : mine_walls(it.table)) {
        const bool stands = mine_wall_stands(map, x, y);
        const Uint8 r = stands ? 120 : 255, g = stands ? 220 : 90, b = stands ? 120 : 80;

        view.wires.push_back({it.x, it.y, x, y, r, g, b, true});
        view.rings.push_back({x, y, r, g, b});
    }
}

ItemForm::ItemForm(Editor &editor, MapData &map_data, SpriteStore &sprites, ItemUi &state)
    : ed(editor), map(map_data), store(sprites), ui(state)
{
    if (ui.selected >= (int)map.items.size() || (ui.selected >= 0 && map.items[(size_t)ui.selected].deleted)) {
        ui.selected = -1;
    }
    if (ui.selected >= 0) {
        follow_item(ui, item());
    } else {
        ui.pick = {};
    }
}

PlacedItem &ItemForm::item() const
{
    return map.items[(size_t)ui.selected];
}

bool ItemForm::selected(const char *hint)
{
    if (ui.selected < 0) {
        ImGui::TextWrapped("%s", hint);
    }
    return ui.selected >= 0;
}

bool ItemForm::heading(const std::string &kind, const std::string &title)
{
    const PlacedItem &it = item();

    ImGui::TextUnformatted(title.empty() ? it.name.c_str() : title.c_str());
    ImGui::TextDisabled("item %d at %d, %d  %s", it.number, it.x, it.y, area_names_at(map.areas, it.x, it.y).c_str());
    if (!kind.empty()) {
        ImGui::TextDisabled("%s", kind.c_str());
    }
    if (ImGui::Button("Delete")) {
        ed.delete_item(ui.selected);
        return false;
    }
    same_line_if_fits("Go to");
    if (ImGui::Button("Go to")) {
        out.centre = true;
    }
    ImGui::Separator();
    return true;
}

void ItemForm::apply()
{
    if (ed.replace_item(ui.selected, ui.form, out.message)) {
        ui.base = item().table;
        ui.form = ui.base;
    }
}

void ItemForm::name()
{
    char text[160];

    snprintf(text, sizeof(text), "%s", table_string(ui.form, "name").c_str());
    if (ImGui::InputText(label_above("name"), text, sizeof(text))) {
        table_set(ui.form, "name", string_value(text));
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        apply();
    }
}

void ItemForm::walls(const char *title)
{
    const int first = mine_walls_slot((int)table_int(ui.form, "driver"));

    if (first < 0) {
        return;
    }
    std::vector<std::pair<int, int>> all = mine_walls(ui.form);
    int remove = -1;

    ImGui::Spacing();
    ImGui::TextUnformatted(title);
    for (int w = 0; w < (int)all.size(); w++) {
        const auto [x, y] = all[(size_t)w];
        const bool stands = mine_wall_stands(map, x, y);

        ImGui::PushID(1000 + w);
        ImGui::TextColored(stands ? GOOD : BAD, "%d, %d%s", x, y, stands ? "" : "  (gone)");
        ImGui::SameLine();
        if (ImGui::SmallButton(ui.pick.of_wall(w) ? "click the map..." : "Pick")) {
            ui.pick = ui.pick.of_wall(w) ? MapPick{} : MapPick{MapPick::What::MineWall, w};
        }
        same_line_if_fits("Remove");
        if (ImGui::SmallButton("Remove")) {
            remove = w;
        }
        ImGui::PopID();
    }
    if (remove >= 0) {
        all.erase(all.begin() + remove);
        set_mine_walls(ui.form, all);
        ui.pick = {};
        apply();
    }
    if (all.size() < ITEM_SLOTS - (size_t)first && ImGui::SmallButton("Add a mine wall")) {
        all.push_back({item().x, item().y}); /* a place holder until the click says where */
        set_mine_walls(ui.form, all);
        ui.pick = {MapPick::What::MineWall, (int)all.size() - 1};
        apply();
    }
}

void ItemForm::free_bit(int bit, const char *all_used, const char *told, const char *help)
{
    if (bit < 0) {
        ImGui::TextDisabled("%s", all_used);
    } else if (ImGui::Button(("Give it a free bit (" + std::to_string(bit) + ")").c_str())) {
        if (give_free_bit(ed, ui.selected, out.message)) {
            out.message = "gave it bit " + std::to_string(bit) + ": " + told;
        }
    }
    if (help && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", help);
    }
}

void ItemForm::look_and_fields()
{
    ImGui::Spacing();
    form_preview(store, ui.form, form_sprite(ui.form));
    if (ImGui::CollapsingHeader("All fields") && item_fields(ed, map, ui, out.message)) {
        apply();
    }
}
