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
#include "app/pack_import.h"

#include <algorithm>
#include "imgui.h"
#include "app/label_above.h"
#include "app/sprite_cell.h"
#include "app/sprite_chooser.h"
#include "gfx/art_import.h"
#include "world/words.h"

PackImport::Thumbs::~Thumbs()
{
    clear();
}

void PackImport::Thumbs::clear()
{
    for (auto &kv : by_number) {
        if (kv.second.texture) {
            SDL_DestroyTexture(kv.second.texture);
        }
    }
    by_number.clear();
}

namespace {

bool matches(const PackEntry &e, const char *filter)
{
    int lo = 0, hi = 0;

    if (!filter[0]) {
        return true;
    }
    if (sscanf(filter, "%d-%d", &lo, &hi) == 2) {
        return e.number >= lo && e.number <= hi;
    }
    if (sscanf(filter, "%d", &lo) == 1) {
        return e.number == lo;
    }
    return std::string(LegacyPack::kind_name(e.kind)).find(filter) != std::string::npos;
}

void refilter(PackImport &ui)
{
    ui.shown.clear();
    for (size_t i = 0; i < ui.pack.entries().size(); i++) {
        if (matches(ui.pack.entries()[i], ui.filter)) {
            ui.shown.push_back((int)i);
        }
    }
    snprintf(ui.last_filter, sizeof(ui.last_filter), "%s", ui.filter);
}

const Sprite *thumb(PackImport &ui, SDL_Renderer *renderer, const PackEntry &e)
{
    auto it = ui.thumbs.by_number.find(e.number);

    if (it != ui.thumbs.by_number.end()) {
        return it->second.texture ? &it->second : nullptr;
    }
    if (ui.thumbs.by_number.size() > 800) {
        ui.thumbs.clear();
    }
    Sprite sp;
    std::string err;
    SDL_Surface *s = ui.pack.load(e, err);

    if (s) {
        sp.texture = SDL_CreateTextureFromSurface(renderer, s);
        sp.w = s->w;
        sp.h = s->h;
        SDL_DestroySurface(s);
    }
    sp.tried = true;
    Sprite &slot = ui.thumbs.by_number[e.number];

    slot = sp;
    return slot.texture ? &slot : nullptr;
}

bool too_big(const PackEntry &e)
{
    return e.w > NEW_SPRITE_SIZE_MAX || e.h > NEW_SPRITE_SIZE_MAX;
}

/* the line that asks for the folder, and Open */
void pack_folder(const SpriteChoice &choice, PackImport &ui)
{
    if (std::vector<std::string> chosen; ui.dialog.chosen(chosen)) {
        snprintf(ui.path, sizeof(ui.path), "%s", chosen[0].c_str());
    }
    ImGui::SetNextItemWidth(-170);
    ImGui::InputTextWithHint("##packpath", "Folder with gx00.idx/.dat, pnglib.idx/.dat or NNNNN.png/.bmp", ui.path,
                             sizeof(ui.path));
    same_line_if_fits("Browse...##pack");
    if (ImGui::Button("Browse...##pack")) {
        ui.dialog.folder(choice.window);
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!ui.path[0]);
    if (ImGui::Button("Open##pack")) {
        std::string err;

        ui.thumbs.clear();
        ui.picked.clear();
        ui.opened = ui.pack.open(ui.path, err);
        ui.note = ui.opened ? "" : err;
        ui.note_bad = !ui.opened;
        if (ui.opened) {
            refilter(ui);
        }
    }
    ImGui::EndDisabled();
}

/* the filter, the buttons that tick many, and how the numbers are given */
void pack_filter(PackImport &ui)
{
    if (strcmp(ui.filter, ui.last_filter) != 0) {
        refilter(ui);
    }
    ImGui::Text("%s in %s", counted(ui.pack.entries().size(), "picture").c_str(), ui.pack.where().c_str());
    ImGui::SetNextItemWidth(130);
    ImGui::InputTextWithHint("##packfilter", "Number, 100-200, gx00...", ui.filter, sizeof(ui.filter));
    same_line_if_fits("Select shown");
    if (ImGui::Button("Select shown")) {
        for (int i : ui.shown) {
            if (const PackEntry &e = ui.pack.entries()[(size_t)i]; !too_big(e)) {
                ui.picked.insert(e.number);
            }
        }
    }
    same_line_if_fits("Clear selection");
    if (ImGui::Button("Clear selection")) {
        ui.picked.clear();
    }
    ImGui::SameLine();
    sprite_zoom_slider();
    ImGui::Checkbox("Keep the pack's numbers where they are free (otherwise use the next free ones)", &ui.keep_numbers);
}

/* one picture of the pack: a click on it or on the box below ticks it */
void pack_cell(const SpriteChoice &choice, PackImport &ui, const PackEntry &e)
{
    const bool refused = too_big(e);
    bool on = ui.picked.count(e.number) > 0;

    ImGui::PushID(e.number);
    ImGui::BeginGroup();
    if (sprite_cell(thumb(ui, choice.renderer, e), on) && !refused) {
        on = !on;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::BeginTooltip();
        ImGui::Text("%d   %d x %d   %s%s", e.number, e.w, e.h, LegacyPack::kind_name(e.kind),
                    refused ? "   (too big to import)" : "");
        ImGui::EndTooltip();
    }
    ImGui::BeginDisabled(refused);
    ImGui::Checkbox("##pick", &on);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("%d", e.number);
    ImGui::EndGroup();
    ImGui::PopID();
    if (on) {
        ui.picked.insert(e.number);
    } else {
        ui.picked.erase(e.number);
    }
}

/* makes sprites of the ticked pictures, all or none; the first number made, or 0 with the reason in the note */
int import_ticked(const SpriteChoice &choice, PackImport &ui)
{
    std::vector<SDL_Surface *> pics;
    std::vector<Import> things;
    std::vector<int> made;
    std::string err;

    for (const PackEntry &e : ui.pack.entries()) {
        if (!ui.picked.count(e.number)) {
            continue;
        }
        SDL_Surface *s = ui.pack.load(e, err);

        if (!s) {
            break;
        }
        pics.push_back(s);
        things.push_back({"pack_" + std::to_string(e.number), s, ui.keep_numbers ? e.number : 0});
    }
    const bool done = err.empty() && pics.size() == ui.picked.size() && add_things(*choice.files, things, made, err);

    for (SDL_Surface *s : pics) {
        SDL_DestroySurface(s);
    }
    ui.note_bad = !done;
    if (!done) {
        ui.note = err.empty() ? "Some pictures could not be read." : err;
        return 0;
    }
    ui.note = "Imported " + counted(made.size(), "sprite") + ": " + std::to_string(made.front()) +
              (made.size() > 1 ? " to " + std::to_string(made.back()) : "");
    ui.picked.clear();
    for (int nr : made) {
        if (choice.imported) {
            choice.imported(nr);
        }
    }
    return made.front();
}

} // namespace

int pack_import(const SpriteChoice &choice, PackImport &ui)
{
    int first = 0;

    if (!choice.files || !choice.renderer) {
        return 0;
    }
    if (!ImGui::CollapsingHeader("Import from a graphics pack (gx00, pnglib or loose files)")) {
        return 0;
    }
    pack_folder(choice, ui);
    if (ui.opened) {
        pack_filter(ui);
        const int columns = sprite_cell_columns();

        if (ImGui::BeginChild("##packgrid", ImVec2(0, 340), ImGuiChildFlags_Borders)) {
            sprite_cell_grid((int)ui.shown.size(), columns, ImGui::GetFrameHeightWithSpacing(),
                             [&](int i) { pack_cell(choice, ui, ui.pack.entries()[(size_t)ui.shown[(size_t)i]]); });
        }
        ImGui::EndChild();
        ImGui::BeginDisabled(ui.picked.empty());
        char label[48];

        snprintf(label, sizeof(label), "Import %zu selected##pack", ui.picked.size());
        if (ImGui::Button(label)) {
            first = import_ticked(choice, ui);
        }
        ImGui::EndDisabled();
    }
    if (!ui.note.empty()) {
        ImGui::TextColored(ui.note_bad ? BAD : GOOD, "%s", ui.note.c_str());
    }
    ImGui::Separator();
    return first;
}
