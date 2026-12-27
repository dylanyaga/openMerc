/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/sprite_browser.h"

#include <algorithm>
#include "imgui.h"
#include "app/help_marker.h"
#include "app/sprite_cell.h"
#include "world/sprite_names.h"

namespace {

std::string with_count(const std::string &name, size_t pictures)
{
    return name + "  (" + std::to_string(pictures) + ")";
}

/* the folders to choose from; a choice ends the search */
void folder_menu(SpriteBrowse &ui, const SpriteShelf &shelf, SpriteShelf::Tops tops, const OwnSprites *own)
{
    const auto offer = [&ui](const std::string &label, const std::string &folder) {
        const bool now = !ui.typed[0] && ui.folder == folder;

        if (ImGui::Selectable(label.c_str(), now)) {
            ui.folder = folder;
            ui.typed[0] = 0;
        }
        if (now && ImGui::IsWindowAppearing()) {
            ImGui::SetScrollHereY();
        }
    };

    if (own) {
        offer(with_count(own->name, own->sprites.size()), SpriteBrowse::OWN);
    }
    if (tops.size() > 1) {
        offer(with_count("All folders", shelf.in(tops, "", ui.every).size()), "");
    }
    for (const ShelfFolder &f : shelf.folders(tops, ui.every)) {
        offer(with_count(f.name, (size_t)f.pictures), f.name);
    }
}

} // namespace

void SpriteBrowse::go_to(const SpriteShelf &shelf, int nr)
{
    if (const std::string of = shelf.folder_of(nr); !of.empty()) {
        folder = of;
        typed[0] = 0;
    }
}

std::vector<int> browse_sprites(SpriteBrowse &ui, const SpriteShelf &shelf, SpriteShelf::Tops tops,
                                const OwnSprites *own)
{
    const auto now = [&] {
        return ui.typed[0]                             ? shelf.found(tops, ui.typed, ui.every)
               : own && ui.folder == SpriteBrowse::OWN ? own->sprites
                                                       : shelf.in(tops, ui.folder, ui.every);
    };

    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##spritesearch", "Search names", ui.typed, sizeof(ui.typed));
    std::vector<int> shown = now();
    const std::string of = ui.typed[0]                             ? "Found in all folders"
                           : own && ui.folder == SpriteBrowse::OWN ? own->name
                           : ui.folder.empty()                     ? "All folders"
                                                                   : ui.folder;

    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##spritefolder", with_count(of, shown.size()).c_str(), ImGuiComboFlags_HeightLarge)) {
        folder_menu(ui, shelf, tops, own);
        ImGui::EndCombo();
        shown = now();
    }
    if (ui.typed[0] || !own || ui.folder != SpriteBrowse::OWN) {
        if (ImGui::Checkbox("Show every stage", &ui.every)) {
            shown = now();
        }
        ImGui::SameLine();
        help_marker("An animation, or a thing that wears out, has several pictures. Only the first of them is shown, "
                    "and those that something uses by themselves.");
    }
    return shown;
}

int sprite_pictures(SpriteStore &store, const std::vector<int> &list, int current, int *scroll_to,
                    const std::function<void(int)> &with_cell)
{
    int taken = 0;

    sprite_zoom_slider();
    const int columns = sprite_cell_columns();

    ImGui::BeginChild("##grid");
    if (scroll_to && *scroll_to > 0) {
        const float row_height = sprite_cell_height() + ImGui::GetStyle().ItemSpacing.y;
        const auto at = std::ranges::find(list, *scroll_to);

        if (at != list.end()) {
            ImGui::SetScrollY((float)((at - list.begin()) / columns) * row_height - row_height);
        }
        *scroll_to = 0;
    }
    if (list.empty()) {
        ImGui::TextDisabled("No sprites");
    }
    sprite_cell_grid((int)list.size(), columns, 0, [&](int i) {
        const int nr = list[(size_t)i];

        ImGui::PushID(nr);
        if (sprite_cell(store.get(nr), nr == current)) {
            taken = nr;
        }
        if (ImGui::IsItemHovered()) {
            sprite_cell_tooltip(store, nr);
        }
        if (with_cell) {
            with_cell(nr);
        } else {
            sprite_menu(store, nr);
        }
        ImGui::PopID();
    });
    ImGui::EndChild();
    return taken;
}

void sprite_menu(const SpriteStore &store, int nr, const std::function<void()> &rows)
{
    if (!ImGui::BeginPopupContextItem("##cellmenu")) {
        return;
    }
    const std::string name = sprite_name(store.known(), nr);

    ImGui::TextDisabled("%s", name.c_str());
    if (rows) {
        rows();
    }
    if (ImGui::MenuItem("Copy name")) {
        ImGui::SetClipboardText(name.c_str());
    }
    ImGui::EndPopup();
}
