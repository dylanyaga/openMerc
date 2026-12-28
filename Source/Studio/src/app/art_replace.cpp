/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/art_replace.h"

#include <algorithm>
#include <map>
#include "imgui.h"
#include "app/art_panel.h"
#include "app/colours.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_label.h"
#include "gfx/art_import.h"
#include "gfx/art_update.h"
#include "world/sprite_names.h"
#include "world/words.h"

namespace {

constexpr const char *TITLE = "Replace pictures";

/* the files go to the rows from the chosen one on; a character's tell by their numbers which picture they are */
void take_files(ArtReplace &ui, const ArtEnv &env, const Art &art, const std::vector<std::string> &files)
{
    std::map<size_t, std::string> by_row;

    ui.note.clear();
    if (art.kind == ArtKind::Character) {
        for (const auto &[number, file] : numbered_files(art, files, ui.note)) {
            auto row = std::ranges::find(ui.rows, number, &ArtReplace::Row::number);

            if (row == ui.rows.end()) {
                ui.rows.push_back({number, character_place_name(number - art.first()), nullptr});
                row = ui.rows.end() - 1;
            }
            by_row[(size_t)(row - ui.rows.begin())] = file;
        }
    } else if (ui.choosing + files.size() > ui.rows.size()) {
        ui.note = counted(files.size(), "file") + " for " + counted(ui.rows.size() - ui.choosing, "picture") + ".";
        return;
    } else {
        for (size_t i = 0; i < files.size(); i++) {
            by_row[ui.choosing + i] = files[i];
        }
    }
    for (const auto &[row, file] : by_row) {
        const std::vector<SDL_Surface *> read = read_pictures({file}, ui.note);

        if (read.empty()) {
            break;
        }
        ui.gone.push_back(std::move(ui.rows[row].made));
        ui.rows[row].made = std::make_unique<ArtReplace::Picture>(read[0], env.wizard.renderer);
    }
    if (art.kind == ArtKind::Character) {
        std::erase_if(ui.rows, [](const ArtReplace::Row &row) { return !row.made; });
        std::ranges::sort(ui.rows, {}, &ArtReplace::Row::number);
    }
}

void rows_table(ArtReplace &ui, const ArtEnv &env, bool can_choose)
{
    constexpr float BOX = 72;

    const float rows = (float)ui.rows.size() * (BOX + 2 * ImGui::GetStyle().CellPadding.y);

    ImGui::BeginChild("##pictures", ImVec2(560, std::min(rows + 2 * ImGui::GetFrameHeightWithSpacing(), 420.f)),
                      ImGuiChildFlags_Borders);
    if (begin_list("##rows", {{"Picture", 0}, {"Now", BOX + 12}, {"New", BOX + 100}}, false)) {
        for (size_t i = 0; i < ui.rows.size(); i++) {
            ArtReplace::Row &row = ui.rows[i];

            ImGui::PushID((int)i);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", row.name.c_str());
            ImGui::TableNextColumn();
            sprite_preview(env.store->get(row.number), BOX, 0, 0);
            ImGui::TableNextColumn();
            if (row.made) {
                sprite_preview(&row.made->shown, BOX, 0, 0);
                ImGui::SameLine();
            }
            if (can_choose && ImGui::Button(row.made ? "Other..." : "Choose...")) {
                ui.choosing = i;
                ui.dialog.png_files(env.wizard.window, true);
            }
            ImGui::PopID();
        }
        end_list();
    }
    ImGui::EndChild();
}

} // namespace

ArtReplace::Picture::Picture(SDL_Surface *read, SDL_Renderer *renderer) : surface(read)
{
    shown.texture = renderer ? SDL_CreateTextureFromSurface(renderer, read) : nullptr;
    shown.w = read->w;
    shown.h = read->h;
}

ArtReplace::Picture::~Picture()
{
    SDL_DestroyTexture(shown.texture); /* (nothing for none) */
    SDL_DestroySurface(surface);
}

void start_replacing(ArtReplace &ui, const ArtEnv &env, const Art &art)
{
    const NumberedSprites &sprites = env.wizard.files->sprites();

    for (ArtReplace::Row &row : ui.rows) {
        ui.gone.push_back(std::move(row.made));
    }
    ui.rows.clear();
    ui.note.clear();
    ui.dialog = FileDialog(); /* what is still chosen for another sprite is not for this one */
    if (art.kind != ArtKind::Character) {
        for (const int nr : art.numbers) {
            ui.rows.push_back({nr, sprite_name(sprites, nr), nullptr});
        }
    }
    ImGui::OpenPopup(TITLE);
}

bool replace_window(ArtReplace &ui, const ArtEnv &env, const Art &art)
{
    const bool is_character = art.kind == ArtKind::Character;
    std::map<int, SDL_Surface *> pictures;
    bool done = false;

    ui.gone.clear();
    if (!ImGui::IsPopupOpen(TITLE)) {
        ui.rows.clear();
    }
    if (!ImGui::BeginPopupModal(TITLE, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return false;
    }
    if (std::vector<std::string> files; ui.dialog.chosen(files)) {
        take_files(ui, env, art, files);
    }
    ImGui::PushTextWrapPos(560);
    if (is_character) {
        ImGui::TextUnformatted("Export the character, change its pictures in a paint program and choose those you "
                               "changed. The number in a file's name says which picture it is.");
        if (ImGui::Button("Choose files...")) {
            ui.dialog.png_files(env.wizard.window, true);
        }
    } else if (ui.rows.size() > 1) {
        ImGui::TextUnformatted("Several files chosen at once go to that picture and to those below it.");
    }
    rows_table(ui, env, !is_character);
    for (const ArtReplace::Row &row : ui.rows) {
        if (row.made) {
            pictures[row.number] = row.made->surface;
        }
    }
    if (const std::string &base = sprite_of(*env.wizard.files, art).variant_of; base.empty()) {
        ImGui::TextDisabled("The old pictures are moved to the folder .removed among the sprites.");
    } else {
        ImGui::TextDisabled("It is a %s: the pictures of %s stay as they are.", is_character ? "copy" : "variant",
                            base.c_str());
    }
    ImGui::BeginDisabled(pictures.empty());
    if (ImGui::Button(pictures.empty() ? "Replace" : ("Replace " + counted(pictures.size(), "picture")).c_str())) {
        std::vector<int> others;

        ui.note.clear();
        done = replace_pictures(*env.wizard.files, *env.wizard.library, Art(art), pictures, others, ui.note);
        if (done) {
            env.repainted(others);
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();
    same_line_if_fits("Cancel");
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
    if (!ui.note.empty()) {
        ImGui::TextColored(BAD, "%s", ui.note.c_str());
    }
    ImGui::PopTextWrapPos();
    ImGui::EndPopup();
    return done;
}
