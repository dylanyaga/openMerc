/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/pack_import.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <set>
#include "imgui.h"
#include "app/label_above.h"
#include "app/sprite_cell.h"
#include "gfx/legacy_pack.h"

namespace {

struct PickedFolder {
    std::mutex lock;
    std::string path;
    bool fresh = false;
};
PickedFolder picked_folder;

void SDLCALL folder_done(void *, const char *const *list, int)
{
    if (list && list[0]) {
        std::lock_guard<std::mutex> guard(picked_folder.lock);

        picked_folder.path = list[0];
        picked_folder.fresh = true;
    }
}

struct Thumbs {
    std::map<int, Sprite> by_number;

    ~Thumbs()
    {
        clear();
    }
    void clear()
    {
        for (auto &kv : by_number) {
            if (kv.second.texture) {
                SDL_DestroyTexture(kv.second.texture);
            }
        }
        by_number.clear();
    }
};

/* the pack being browsed; the thumbnails are made when a cell is first drawn */
struct PackUi {
    LegacyPack pack;
    bool opened = false;
    std::set<int> picked;
    std::vector<int> shown; /* indexes into pack.entries() after the filter */
    char path[512] = {};
    char filter[32] = {};
    bool keep_numbers = false;
    std::string note;
    bool note_bad = false;
    Thumbs thumbs;
    char last_filter[32] = {};
};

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

void refilter(PackUi &ui)
{
    ui.shown.clear();
    for (size_t i = 0; i < ui.pack.entries().size(); i++) {
        if (matches(ui.pack.entries()[i], ui.filter)) {
            ui.shown.push_back((int)i);
        }
    }
    snprintf(ui.last_filter, sizeof(ui.last_filter), "%s", ui.filter);
}

const Sprite *thumb(PackUi &ui, SDL_Renderer *renderer, const PackEntry &e)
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

} // namespace

int pack_import(const SpriteChoice &choice)
{
    static PackUi ui;
    int first = 0;

    if (!choice.files || !choice.renderer) {
        return 0;
    }
    if (!ImGui::CollapsingHeader("Import from a graphics pack (gx00, pnglib or loose files)")) {
        return 0;
    }
    {
        std::lock_guard<std::mutex> guard(picked_folder.lock);

        if (picked_folder.fresh) {
            snprintf(ui.path, sizeof(ui.path), "%s", picked_folder.path.c_str());
            picked_folder.fresh = false;
        }
    }
    ImGui::SetNextItemWidth(-170);
    ImGui::InputTextWithHint("##packpath", "folder with gx00.idx/.dat, pnglib.idx/.dat or NNNNN.png/.bmp", ui.path,
                             sizeof(ui.path));
    same_line_if_fits("Browse...##pack");
    if (ImGui::Button("Browse...##pack")) {
        SDL_ShowOpenFolderDialog(folder_done, nullptr, choice.window, nullptr, false);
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
    if (ui.opened) {
        if (strcmp(ui.filter, ui.last_filter) != 0) {
            refilter(ui);
        }
        ImGui::Text("%zu pictures in %s", ui.pack.entries().size(), ui.pack.where().c_str());
        ImGui::SetNextItemWidth(130);
        ImGui::InputTextWithHint("##packfilter", "number, 100-200, gx00...", ui.filter, sizeof(ui.filter));
        same_line_if_fits("Tick shown");
        if (ImGui::Button("Tick shown")) {
            for (int i : ui.shown) {
                const PackEntry &e = ui.pack.entries()[(size_t)i];

                if (e.w <= NEW_SPRITE_SIZE_MAX && e.h <= NEW_SPRITE_SIZE_MAX) {
                    ui.picked.insert(e.number);
                }
            }
        }
        same_line_if_fits("Clear ticks");
        if (ImGui::Button("Clear ticks")) {
            ui.picked.clear();
        }
        ImGui::SameLine();
        sprite_zoom_slider();
        ImGui::Checkbox("keep the pack's numbers where they are free (else the next free numbers from the new range)",
                        &ui.keep_numbers);

        const int columns = sprite_cell_columns();
        const float row_h = sprite_cell_height() + ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;

        if (ImGui::BeginChild("##packgrid", ImVec2(0, 340), ImGuiChildFlags_Borders)) {
            ImGuiListClipper clip;

            clip.Begin(((int)ui.shown.size() + columns - 1) / columns, row_h);
            while (clip.Step()) {
                for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
                    for (int col = 0; col < columns && row * columns + col < (int)ui.shown.size(); col++) {
                        const PackEntry &e = ui.pack.entries()[(size_t)ui.shown[(size_t)(row * columns + col)]];
                        const bool too_big = e.w > NEW_SPRITE_SIZE_MAX || e.h > NEW_SPRITE_SIZE_MAX;
                        bool on = ui.picked.count(e.number) > 0;

                        if (col) {
                            ImGui::SameLine();
                        }
                        ImGui::PushID(e.number);
                        ImGui::BeginGroup();
                        const Sprite *sp = thumb(ui, choice.renderer, e);

                        if (sprite_cell(sp, on) && !too_big) {
                            on = !on;
                        }
                        if (ImGui::IsItemHovered()) {
                            ImGui::BeginTooltip();
                            ImGui::Text("%d   %d x %d   %s%s", e.number, e.w, e.h, LegacyPack::kind_name(e.kind),
                                        too_big ? "   (too big to import)" : "");
                            ImGui::EndTooltip();
                        }
                        ImGui::BeginDisabled(too_big);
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
                }
            }
        }
        ImGui::EndChild();
        ImGui::BeginDisabled(ui.picked.empty());
        char label[48];

        snprintf(label, sizeof(label), "Import %zu ticked##pack", ui.picked.size());
        if (ImGui::Button(label)) {
            std::vector<SDL_Surface *> pics;
            std::vector<int> wanted, made;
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
                wanted.push_back(ui.keep_numbers ? e.number : 0);
            }
            if (err.empty() && pics.size() == ui.picked.size() &&
                choice.files->import_surfaces(pics, wanted, made, err)) {
                ui.note = "imported " + std::to_string(made.size()) + " sprites: " + std::to_string(made.front()) +
                          (made.size() > 1 ? " to " + std::to_string(made.back()) : "");
                ui.note_bad = false;
                first = made.front();
                ui.picked.clear();
                for (int nr : made) {
                    if (choice.imported) {
                        choice.imported(nr);
                    }
                }
            } else {
                ui.note = err.empty() ? "some pictures could not be read" : err;
                ui.note_bad = true;
            }
            for (SDL_Surface *s : pics) {
                SDL_DestroySurface(s);
            }
        }
        ImGui::EndDisabled();
    }
    if (!ui.note.empty()) {
        ImGui::TextColored(ui.note_bad ? ImVec4(1, 0.5f, 0.4f, 1) : ImVec4(0.5f, 1, 0.5f, 1), "%s", ui.note.c_str());
    }
    ImGui::Separator();
    return first;
}
