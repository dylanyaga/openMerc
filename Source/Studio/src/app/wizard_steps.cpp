/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/wizard_steps.h"

#include <cstdio>
#include <string>
#include "imgui.h"
#include "world/item_draft.h"
#include "world/record_file.h"

void take_base(LookDraft &d, int base, TomlTable fields)
{
    d.base = base;
    d.fields = std::move(fields);
    snprintf(d.name, sizeof(d.name), "%s", table_string(d.fields, "name").c_str());
    snprintf(d.description, sizeof(d.description), "%s", table_string(d.fields, "description").c_str());
}

int choose_type(const std::vector<TypeChoice> &types, int chosen)
{
    int picked = -1;

    ImGui::TextUnformatted("What should it do?");
    for (size_t i = 0; i < types.size(); i++) {
        ImGui::PushID((int)i);
        ImGui::BeginDisabled(!types[i].usable); /* nothing to take the rest of its fields from */
        if (ImGui::RadioButton(types[i].name, chosen == (int)i)) {
            picked = (int)i;
        }
        ImGui::Indent();
        ImGui::TextDisabled("%s", types[i].what);
        ImGui::Unindent();
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    return picked;
}

void choose_item_look(const MapData &map, const ItemUi &ui, LookDraft &d, const std::vector<int> &bases,
                      const std::function<void(int)> &take, bool blocks_option)
{
    const auto label = [&map](int i) {
        const ItemTemplate &t = map.item_templates[(size_t)i];

        return std::to_string(t.number) + "  " + t.name;
    };

    ImGui::TextUnformatted("Start from");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##base", label(d.base).c_str())) {
        for (int i : bases) {
            if (ImGui::Selectable(label(i).c_str(), i == d.base)) {
                take(i);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Spacing();
    ImGui::TextUnformatted("Picture: keep it, pick another, or import a new one");
    if (const TomlValue *sprite = toml_find(d.fields, "sprite");
        sprite && sprite->type == TomlValue::Type::array && !sprite->array.empty()) {
        TomlValue all = *sprite, first = *sprite;

        first.array.resize(1);
        if (sprite_field(first, ui.choice)) {
            all.array[0] = first.array[0];
            if (all.array.size() > 1 && all.array[1].integer) { /* the picture while it is in use */
                all.array[1] = first.array[0];
            }
            table_set(d.fields, "sprite", all);
        }
    }
    ImGui::Spacing();
    ImGui::TextUnformatted("Name");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##name", d.name, sizeof(d.name));
    ImGui::TextUnformatted("Description, as a player reads it");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##description", d.description, sizeof(d.description));
    set_draft_text(d.fields, d.name, d.description);
    bool blocks = draft_blocks(d.fields);

    if (blocks_option && ImGui::Checkbox("Blocks the way", &blocks)) {
        set_draft_blocks(d.fields, blocks);
    }
}

void create_and_arm(Editor &ed, ItemUi &ui, const TomlTable &fields)
{
    std::string err;
    const int made = ed.add_item_template(fields, err);

    if (made >= 0) {
        ui.armed = made;
        ui.placed = false;
        ui.selected = -1;
        ed.brush.tool = Tool::Item;
    }
}
