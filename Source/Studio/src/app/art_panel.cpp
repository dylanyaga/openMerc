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
#include "app/art_panel.h"
#include "app/label_above.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <map>
#include "app/char_grid.h"
#include "gfx/art_import.h"
#include "world/anim.h"
#include "world/looks.h"
#include "world/sprite_names.h"

namespace {

const Art *chosen(const ArtUi &ui, const ArtEnv &env)
{
    const std::vector<Art> &all = env.wizard.library->entries;

    return ui.selected >= 0 && ui.selected < (int)all.size() ? &all[(size_t)ui.selected] : nullptr;
}

/* any character of the game as a set of files to repaint, named as the wizard reads them */
void export_window(ArtUi &ui, const ArtEnv &env)
{
    if (!ImGui::BeginPopupModal("Export a character's pictures", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    const std::vector<Look> characters = looks(*env.map, *env.wizard.library);

    if (std::vector<std::string> folder; ui.export_dialog.chosen(folder)) {
        snprintf(ui.export_folder, sizeof(ui.export_folder), "%s", folder[0].c_str());
    }
    const auto now = std::find_if(characters.begin(), characters.end(),
                                  [&ui](const Look &look) { return look.sprite == ui.export_sprite; });

    ImGui::TextUnformatted("Which character");
    ImGui::SetNextItemWidth(420);
    if (ImGui::BeginCombo("##who", now == characters.end() ? "choose..." : now->name.c_str())) {
        for (const Look &look : characters) {
            ImGui::PushID(look.sprite);
            if (ImGui::Selectable(look.name.c_str(), look.sprite == ui.export_sprite)) {
                ui.export_sprite = look.sprite;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::TextUnformatted("Into which folder");
    ImGui::SetNextItemWidth(320);
    ImGui::InputText("##folder", ui.export_folder, sizeof(ui.export_folder));
    same_line_if_fits("Browse...");
    if (ImGui::Button("Browse...")) {
        ui.export_dialog.folder(env.wizard.window);
    }
    ImGui::BeginDisabled(!ui.export_sprite || !ui.export_folder[0]);
    if (ImGui::Button("Export")) {
        std::string err;
        const int n = export_character(*env.wizard.files, ui.export_sprite, ui.export_folder, err);

        ui.export_note = n < 0 ? err : "wrote " + std::to_string(n) + " pictures";
    }
    ImGui::EndDisabled();
    same_line_if_fits("Close");
    if (ImGui::Button("Close")) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::TextUnformatted(ui.export_note.c_str());
    ImGui::EndPopup();
}

/* what the art is, in words */
std::string what_it_is(const Art &a)
{
    if (a.kind == ArtKind::Character) {
        return "character";
    }
    if (a.kind == ArtKind::Floor) {
        return a.count == 1 ? "ground tile" : std::to_string(a.count) + " ground tiles";
    }
    if (a.kind == ArtKind::Wall) {
        return a.count <= 2 ? "scenery" : std::to_string(a.count / 2) + " pieces of scenery";
    }
    if (a.status == ART_PAIR) {
        return "object with two states";
    }
    if (const ObjectAnim *anim = a.status > 0 ? object_anim(a.status) : nullptr) {
        return std::string("animated object, ") + anim->name;
    }
    return a.count == 1 ? "still object" : "still object, " + std::to_string(a.count) + " pictures";
}

} // namespace

int still_pictures(const Art &art)
{
    return art.kind == ArtKind::Object && !art.status ? art.count : 1;
}

void art_list(ArtUi &ui, const ArtEnv &env)
{
    std::vector<Art> &all = env.wizard.library->entries;

    if (ImGui::Button("Add new art...", ImVec2(-1, 0))) {
        ui.wizard.frame.start();
    }
    if (const int first = art_wizard(ui.wizard, env.wizard); first > 0) {
        ui.selected = (int)all.size() - 1;
        ui.name_for = -1;
        for (int nr = first; nr < first + all.back().count; nr++) {
            if (env.wizard.files->has_file(nr)) {
                env.added(nr);
            }
        }
    }
    if (ImGui::Button("Export a character...", ImVec2(-1, 0))) {
        ui.export_note.clear();
        ImGui::OpenPopup("Export a character's pictures");
    }
    export_window(ui, env);
    ImGui::Separator();
    if (all.empty()) {
        ImGui::TextDisabled("Nothing has been added yet.");
    }
    static constexpr std::pair<ArtKind, const char *> GROUPS[] = {{ArtKind::Character, "Characters"},
                                                                  {ArtKind::Object, "Objects"},
                                                                  {ArtKind::Wall, "Scenery: walls, trees, tables"},
                                                                  {ArtKind::Floor, "Ground"}};

    for (const auto &[kind, title] : GROUPS) {
        const bool any = std::any_of(all.begin(), all.end(), [k = kind](const Art &a) { return a.kind == k; });

        if (!any || !ImGui::CollapsingHeader(title, ImGuiTreeNodeFlags_DefaultOpen)) {
            continue;
        }
        for (int i = (int)all.size() - 1; i >= 0; i--) { /* the newest first */
            const Art &a = all[(size_t)i];

            if (a.kind != kind) {
                continue;
            }
            ImGui::PushID(i);
            if (ImGui::Selectable((a.name + "  (" + std::to_string(a.first) + ")").c_str(), ui.selected == i)) {
                ui.show(i);
            }
            ImGui::PopID();
        }
    }
}

void art_preview(ArtUi &ui, const ArtEnv &env)
{
    const Art *a = chosen(ui, env);
    StageScene scene = env.wizard.scene;

    if (!a) {
        ImGui::TextDisabled("Choose a piece of art on the left to see it in the game's view.");
        return;
    }
    if (a->kind == ArtKind::Character) {
        const int first = a->first;

        char_grid([&env, first](int offset) { return env.store->get(first + offset); }, ui.run);
        return;
    }
    const ObjectAnim *anim = a->status > 0 ? object_anim(a->status) : nullptr;
    int nr = a->first;

    if (a->kind == ArtKind::Floor) {
        for (int i = 0; i < a->count; i++) {
            if (const Sprite *s = env.store->get(a->first + i)) {
                scene.mix.push_back(s);
            }
        }
        nr = 0;
    } else if (a->kind == ArtKind::Wall) {
        ImGui::Checkbox("Walls hidden", &ui.hidden);
        ImGui::SameLine();
        if (a->count > 2) {
            ImGui::SetNextItemWidth(160);
            ImGui::SliderInt("which wall", &ui.wall, 0, a->count / 2 - 1);
            ImGui::SameLine();
        }
        ui.wall = std::clamp(ui.wall, 0, std::max(a->count / 2 - 1, 0));
        nr += ui.wall * 2 + (ui.hidden && a->count > 1);
        scene.row = true;
    } else if (a->status == ART_PAIR) {
        ImGui::Checkbox("In use", &ui.in_use);
        ImGui::SameLine();
        nr += ui.in_use;
    } else if (anim) {
        nr += (int)(SDL_GetTicks() / 100) % anim->frames * anim->step;
        if (anim->step == 2) {
            ImGui::Checkbox("Walls hidden", &ui.hidden);
            ImGui::SameLine();
            nr += ui.hidden;
        }
    } else if (still_pictures(*a) > 1) {
        ImGui::SetNextItemWidth(160);
        ImGui::SliderInt("which picture", &ui.wall, 0, a->count - 1);
        ImGui::SameLine();
        ui.wall = std::clamp(ui.wall, 0, a->count - 1);
        nr += ui.wall;
    }
    ImGui::SetNextItemWidth(200);
    ImGui::SliderFloat("zoom", &ui.zoom, 1, 6, "%.0fx");
    scene.thing = nr ? env.store->get(nr) : nullptr;
    art_stage(scene, ImGui::GetContentRegionAvail(), ui.zoom);
}

const Art *art_details(ArtUi &ui, const ArtEnv &env)
{
    const Art *a = chosen(ui, env);
    const Art *use = nullptr;

    if (!a) {
        ImGui::TextDisabled("New pictures are added with the button on the left.");
        return nullptr;
    }
    if (ui.name_for != ui.selected) {
        snprintf(ui.name, sizeof(ui.name), "%s", a->name.c_str());
        ui.name_for = ui.selected;
    }
    ImGui::TextUnformatted("Name");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##name", ui.name, sizeof(ui.name));
    if (ImGui::IsItemDeactivatedAfterEdit() && ui.name[0]) {
        env.wizard.library->entries[(size_t)ui.selected].name = ui.name;
        if (a->kind == ArtKind::Character) {
            sprite_names().name(a->first, ui.name);
        }
        env.wizard.library->save(env.wizard.gfx, ui.note);
    }
    ImGui::TextUnformatted(what_it_is(*a).c_str());
    if (const Sprite *s = env.store->get(a->first)) {
        ImGui::Text("%d x %d pixels", s->w, s->h);
    }
    if (!a->figure.empty()) {
        ImGui::TextWrapped("Drawn by Sprite Studio from Resources/Figures/%s.toml: change the character there.",
                           a->figure.c_str());
    }
    if (a->kind == ArtKind::Character) {
        ImGui::Text("First sprite number %d", a->first);
    } else if (a->count == 1) {
        ImGui::Text("Sprite number %d", a->first);
    } else {
        ImGui::Text("Sprite numbers %d to %d", a->first, a->first + a->count - 1);
    }
    ImGui::Spacing();
    if (ImGui::Button(a->kind == ArtKind::Character ? "Use it for a new NPC..."
                      : a->kind == ArtKind::Object  ? "Use it in a new item..."
                                                    : "Paint with it in the Terrain Builder",
                      ImVec2(-1, 0))) {
        use = a;
    }
    if (a->kind == ArtKind::Wall) {
        if (blocks_boxes(env.wizard.library->entries[(size_t)ui.selected].blocks)) {
            env.wizard.library->save(env.wizard.gfx, ui.note);
        }
        ImGui::TextWrapped("It is painted with this. What stands on the map already stays as it is: change that in the "
                           "Flags workspace. \"Hide walls\" lowers only what blocks.");
    }
    if (a->kind == ArtKind::Wall || a->kind == ArtKind::Object) {
        Art &mine = env.wizard.library->entries[(size_t)ui.selected];

        ImGui::Spacing();
        if (light_boxes(mine.kind, mine.light, env.store->get(mine.first))) {
            env.wizard.library->save(env.wizard.gfx, ui.note);
        }
    }
    ImGui::Spacing();
    ImGui::SeparatorText("Used by");
    if (ui.uses_for != a->first || SDL_GetTicks() - ui.uses_at > 500) {
        ui.uses = art_uses(*env.map, *a);
        ui.uses_for = a->first;
        ui.uses_at = SDL_GetTicks();
    }
    const std::vector<std::string> &uses = ui.uses;

    if (uses.empty()) {
        ImGui::TextDisabled("Nothing yet.");
    }
    for (size_t i = 0; i < uses.size() && i < 20; i++) {
        ImGui::Bullet();
        ImGui::SameLine();
        ImGui::TextWrapped("%s", uses[i].c_str());
    }
    ImGui::Spacing();
    ImGui::BeginDisabled(!uses.empty() || env.unsaved);
    if (ImGui::Button("Remove")) {
        ImGui::OpenPopup("Remove this art?");
    }
    ImGui::EndDisabled();
    if (!uses.empty()) {
        ImGui::TextDisabled("It cannot be removed while something uses it.");
    } else if (env.unsaved) {
        ImGui::TextDisabled("Save your changes before removing art.");
    }
    if (!ui.note.empty()) {
        ImGui::TextColored(BAD, "%s", ui.note.c_str());
    }
    if (ImGui::BeginPopupModal("Remove this art?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Its pictures are moved to the graphics folder's .removed folder.");
        if (ImGui::Button("Remove it")) {
            const Art gone = *a;

            if (remove_art(*env.wizard.files, *env.wizard.library, env.wizard.gfx, (size_t)ui.selected, ui.note)) {
                for (int nr = gone.first; nr < gone.first + gone.count; nr++) {
                    env.removed(nr);
                }
                ui.run = -1;
                ui.selected = ui.name_for = -1;
                use = nullptr;
            }
            ImGui::CloseCurrentPopup();
        }
        same_line_if_fits("Keep it");
        if (ImGui::Button("Keep it")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    return use;
}
