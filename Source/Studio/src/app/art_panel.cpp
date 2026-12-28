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
#include "app/help_marker.h"
#include "gfx/art_import.h"
#include "gfx/art_update.h"
#include "world/anim.h"
#include "world/words.h"
#include "world/looks.h"
#include "world/sprite_names.h"
#include "world/text_search.h"

namespace {

const Art *chosen(const ArtUi &ui, const ArtEnv &env)
{
    const std::vector<Art> &all = env.wizard.library->entries;

    return ui.selected >= 0 && ui.selected < (int)all.size() ? &all[(size_t)ui.selected] : nullptr;
}

/* any character of the game as a set of files to repaint, named as the wizard reads them */
void export_window(ArtUi &ui, const ArtEnv &env)
{
    if (!ImGui::BeginPopupModal("Export character pictures", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }
    const std::vector<Look> characters = looks(*env.map, *env.wizard.library);

    if (std::vector<std::string> folder; ui.export_dialog.chosen(folder)) {
        snprintf(ui.export_folder, sizeof(ui.export_folder), "%s", folder[0].c_str());
    }
    const auto now = std::find_if(characters.begin(), characters.end(),
                                  [&ui](const Look &look) { return look.sprite == ui.export_sprite; });

    ImGui::TextUnformatted("Character");
    ImGui::SetNextItemWidth(420);
    if (ImGui::BeginCombo("##who", now == characters.end() ? "Choose..." : now->name.c_str())) {
        for (const Look &look : characters) {
            ImGui::PushID(look.sprite);
            if (ImGui::Selectable(look.name.c_str(), look.sprite == ui.export_sprite)) {
                ui.export_sprite = look.sprite;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::TextUnformatted("Folder");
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

        ui.export_note = n < 0 ? err : "Exported " + counted((size_t)n, "picture");
    }
    ImGui::EndDisabled();
    same_line_if_fits("Close");
    if (ImGui::Button("Close")) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::TextUnformatted(ui.export_note.c_str());
    ImGui::EndPopup();
}

/* chooses the asset that begins with this number, wherever it is in the list now */
void choose_again(ArtUi &ui, const ArtEnv &env, int first)
{
    const std::vector<Art> &all = env.wizard.library->entries;
    const auto at = std::ranges::find(all, first, &Art::first);

    ui.selected = at == all.end() ? -1 : (int)(at - all.begin());
    ui.name_for = -1;
    ui.scroll = true;
}

/* what the name box shows: a character's title, else the name of the sprite without the folder of its kind */
std::string name_of(const Art &a)
{
    return a.kind == ArtKind::Character ? a.name : a.sprite.substr(a.sprite.find('/') + 1);
}

/* the box with the name; a new one is written when the box is left */
void name_box(ArtUi &ui, const ArtEnv &env, const Art &a)
{
    if (ui.name_for != ui.selected) {
        snprintf(ui.name, sizeof(ui.name), "%s", name_of(a).c_str());
        ui.name_for = ui.selected;
    }
    ImGui::TextUnformatted(
            a.kind == ArtKind::Character ? "Name" : ("Name in " + a.sprite.substr(0, a.sprite.find('/'))).c_str());
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##name", ui.name, sizeof(ui.name));
    if (!ImGui::IsItemDeactivatedAfterEdit() || name_of(a) == ui.name) {
        return;
    }
    const int first = a.first;
    const bool is_character = a.kind == ArtKind::Character;

    ui.note.clear();
    if (env.rename(a, ui.name, ui.note)) {
        if (is_character) {
            sprite_names().name(first, ui.name);
        }
        choose_again(ui, env, first);
    }
}

/* tells of the pictures of a new asset, and chooses it */
void is_new(ArtUi &ui, const ArtEnv &env, int first, int count)
{
    for (int nr = first; nr < first + count; nr++) {
        if (env.wizard.files->has_file(nr)) {
            env.added(nr);
        }
    }
    ui.filter[0] = 0; /* the list shows it */
    choose_again(ui, env, first);
}

/* Another sprite with the pictures of this one: of a character people say it is copied, of a wall that it has a variant. */
const char *variant_title(const Art &a)
{
    return a.kind == ArtKind::Character ? "Copy character as" : "Create variant";
}

/* the window that asks for a variant's name; true when there is one more sprite now */
bool variant_window(ArtUi &ui, const ArtEnv &env, const Art &a)
{
    const bool is_character = a.kind == ArtKind::Character;
    bool made = false;

    if (!ImGui::BeginPopupModal(variant_title(a), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        return false;
    }
    ImGui::PushTextWrapPos(420);
    ImGui::Text("A %s of its own that looks like %s. Replace the pictures that are to be different: "
                "all others stay those of %s, also when they change there.",
                is_character ? "character" : "sprite", a.name.c_str(), a.name.c_str());
    ImGui::InputText(
            label_above(is_character ? "Name" : ("Name in " + a.sprite.substr(0, a.sprite.find('/'))).c_str(), 420),
            ui.variant, sizeof(ui.variant));
    if (ImGui::Button(is_character ? "Copy" : "Create")) {
        ui.variant_note.clear();
        const Art base = a; /* the list is another one afterwards */
        const int first = add_variant(*env.wizard.files, *env.wizard.library, base, ui.variant, ui.variant_note);

        if (first > 0) {
            is_new(ui, env, first, env.wizard.library->at(first)->count);
            made = true;
            ImGui::CloseCurrentPopup();
        }
    }
    same_line_if_fits("Cancel");
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
    if (!ui.variant_note.empty()) {
        ImGui::TextColored(BAD, "%s", ui.variant_note.c_str());
    }
    ImGui::PopTextWrapPos();
    ImGui::EndPopup();
    return made;
}

/* the buttons for other pictures and for a variant, with their windows; true when the list is another one */
bool change_buttons(ArtUi &ui, const ArtEnv &env, const Art &a)
{
    ImGui::BeginDisabled(!a.figure.empty()); /* the next export would take it back */
    if (ImGui::Button("Replace pictures...", ImVec2(-1, 0))) {
        start_replacing(ui.replace, env, a);
    }
    ImGui::EndDisabled();
    if (ImGui::Button((std::string(variant_title(a)) + "...").c_str(), ImVec2(-1, 0))) {
        snprintf(ui.variant, sizeof(ui.variant), "%s", variant_name(*env.wizard.files, a).c_str());
        ui.variant_note.clear();
        ImGui::OpenPopup(variant_title(a));
    }
    const int first = a.first;

    if (replace_window(ui.replace, env, a)) {
        choose_again(ui, env, first);
        return true;
    }
    return variant_window(ui, env, a);
}

/* the number of the picture the page shows, or of the first where it shows them all by itself */
int shown_picture(const ArtUi &ui, const Art &a)
{
    return a.first + (a.status == ART_PAIR ? (int)ui.in_use : std::clamp(ui.wall, 0, still_pictures(a) - 1));
}

/* what a wall blocks, and what the picture that is shown is to the light */
void facts_boxes(ArtUi &ui, const ArtEnv &env, const Art &a)
{
    if (!ui.changed) {
        ui.edited = a;
        ui.edited_shown = shown_picture(ui, a);
        if (const SpritePicture *p = env.wizard.files->sprites().picture(ui.edited_shown)) {
            ui.edited.light = p->facts.light;
        }
    }
    if (a.kind == ArtKind::Wall) {
        ui.changed |= blocks_boxes(ui.edited.blocks);
        ImGui::TextWrapped("New tiles get these flags when you paint with it. Tiles already on the map keep theirs: "
                           "change those in the Flags workspace.");
    }
    if (a.kind == ArtKind::Wall || a.kind == ArtKind::Object) {
        ImGui::Spacing();
        ui.changed |= light_boxes(a.kind, ui.edited.light, env.store->get(ui.edited_shown));
    }
    if (ui.changed && !ImGui::IsAnyItemActive()) { /* not at each step of a slider */
        ui.note.clear();
        save_art(*env.wizard.files, *env.wizard.library, ui.edited, ui.edited_shown, ui.note);
        ui.changed = false;
    }
}

/* what uses each sprite, as it is now or was half a second ago */
const SpriteUses &uses_now(ArtUi &ui, const ArtEnv &env)
{
    if (!ui.uses_at || SDL_GetTicks() - ui.uses_at > 500) {
        ui.uses.count(*env.map, env.wizard.files->sprites());
        ui.uses_at = std::max<Uint64>(SDL_GetTicks(), 1);
    }
    return ui.uses;
}

/* what the art is, in words */
std::string what_it_is(const Art &a)
{
    if (a.kind == ArtKind::Character) {
        return "Character";
    }
    if (a.kind == ArtKind::Floor) {
        return a.count == 1 ? "Ground tile" : std::to_string(a.count) + " ground tiles";
    }
    if (a.kind == ArtKind::Wall) {
        return a.count <= 2 ? "Scenery" : std::to_string(a.count / 2) + " pieces of scenery";
    }
    if (a.kind == ArtKind::Screen) {
        return a.count == 1 ? "Picture on the screen" : std::to_string(a.count) + " pictures on the screen";
    }
    if (a.status == ART_PAIR) {
        return "Object with two states";
    }
    if (const ObjectAnim *anim = a.status > 0 ? object_anim(a.status) : nullptr) {
        return std::string("Animated object, ") + anim->name;
    }
    return a.count == 1 ? "Still object" : "Still object, " + std::to_string(a.count) + " pictures";
}

} // namespace

int still_pictures(const Art &art)
{
    return (art.kind == ArtKind::Object && !art.status) || art.kind == ArtKind::Screen ? art.count : 1;
}

void art_list(ArtUi &ui, const ArtEnv &env)
{
    const std::vector<Art> &all = env.wizard.library->entries;

    if (ImGui::Button("Add art...", ImVec2(-1, 0))) {
        ui.wizard.frame.start();
    }
    if (const int first = art_wizard(ui.wizard, env.wizard); first > 0) {
        const bool is_character = env.wizard.library->at(first)->kind == ArtKind::Character;

        is_new(ui, env, first, is_character ? CHARACTER_BLOCK : (int)ui.wizard.fitted.size());
    }
    if (ImGui::Button("Export character...", ImVec2(-1, 0))) {
        ui.export_note.clear();
        ImGui::OpenPopup("Export character pictures");
    }
    export_window(ui, env);
    ImGui::Separator();
    if (all.empty()) {
        ImGui::TextDisabled("Nothing has been added yet.");
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##artfilter", "Search names", ui.filter, sizeof(ui.filter));
    ImGui::Checkbox("Only sprites without a known use", &ui.only_unused);
    ImGui::SameLine();
    help_marker("No tile, no item, no NPC and no other sprite has them, and the game does not draw them by name. "
                "A look that a god has given somebody with #sprite is not known here.");
    const SpriteUses *const uses = ui.only_unused ? &uses_now(ui, env) : nullptr;
    const auto is_wanted = [&](const Art &a) {
        return has_words(search_text(a.name + " " + a.sprite), ui.filter) && (!uses || uses->of(a.sprite).empty());
    };
    static constexpr std::pair<ArtKind, const char *> GROUPS[] = {{ArtKind::Character, "Characters"},
                                                                  {ArtKind::Object, "Objects"},
                                                                  {ArtKind::Wall, "Scenery: walls, trees, tables"},
                                                                  {ArtKind::Floor, "Ground"},
                                                                  {ArtKind::Screen, "Icons, effects, interface"}};

    for (const auto &[kind, title] : GROUPS) {
        const bool any = std::ranges::any_of(all, [&, k = kind](const Art &a) { return a.kind == k && is_wanted(a); });

        if (!any || !ImGui::CollapsingHeader(title, ImGuiTreeNodeFlags_DefaultOpen)) {
            continue;
        }
        for (int i = 0; i < (int)all.size(); i++) {
            const Art &a = all[(size_t)i];

            if (a.kind != kind || !is_wanted(a)) {
                continue;
            }
            ImGui::PushID(i);
            if (ImGui::Selectable(a.name.c_str(), ui.selected == i)) {
                ui.show(i);
            }
            if (ui.scroll && ui.selected == i) {
                ImGui::SetScrollHereY();
                ui.scroll = false;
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
        ImGui::TextDisabled("Choose a picture on the left to see it as the game shows it.");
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
        const NumberedSprites &sprites = env.wizard.files->sprites();

        if (sprites.low(nr) != nr) { /* a table has none */
            ImGui::Checkbox("Walls hidden", &ui.hidden);
            ImGui::SameLine();
        }
        if (a->count > 2) {
            ImGui::SetNextItemWidth(160);
            ImGui::SliderInt("Wall", &ui.wall, 0, a->count / 2 - 1);
            ImGui::SameLine();
        }
        ui.wall = std::clamp(ui.wall, 0, std::max(a->count / 2 - 1, 0));
        nr += ui.wall * 2;
        nr = ui.hidden ? sprites.low(nr) : nr;
        scene.row = true;
    } else if (a->status == ART_PAIR) {
        ImGui::Checkbox("In use", &ui.in_use);
        ImGui::SameLine();
        nr += ui.in_use;
    } else if (anim) {
        nr = env.wizard.files->sprites().after(nr, (int)(SDL_GetTicks() / 100) % anim->frames);
    } else if (still_pictures(*a) > 1) {
        ImGui::SetNextItemWidth(160);
        ImGui::SliderInt("Picture", &ui.wall, 0, a->count - 1);
        ImGui::SameLine();
        ui.wall = std::clamp(ui.wall, 0, a->count - 1);
        nr += ui.wall;
    }
    ImGui::SetNextItemWidth(200);
    ImGui::SliderFloat("Zoom", &ui.zoom, 1, 6, "%.0fx");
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
    name_box(ui, env, *a);
    a = chosen(ui, env); /* the list is another one after a new name */
    if (!a) {
        return nullptr;
    }
    ImGui::TextUnformatted(what_it_is(*a).c_str());
    if (const std::string &base = sprite_of(*env.wizard.files, *a).variant_of; !base.empty()) {
        ImGui::TextWrapped("A %s of %s", a->kind == ArtKind::Character ? "copy" : "variant", base.c_str());
    }
    if (const Sprite *s = env.store->get(a->first)) {
        ImGui::Text("%d x %d pixels", s->w, s->h);
    }
    if (!a->figure.empty()) {
        ImGui::TextWrapped("Drawn by Sprite Studio from Resources/Figures/%s.toml: change the character there.",
                           a->figure.c_str());
    }
    const NumberedSprites &sprites = env.wizard.files->sprites();
    const bool is_one = a->kind == ArtKind::Character || a->count == 1;

    ImGui::TextWrapped("%s%s", sprite_name(sprites, a->first).c_str(),
                       is_one ? "" : (" to " + sprite_name(sprites, a->first + a->count - 1)).c_str());
    ImGui::Spacing();
    if (a->kind != ArtKind::Screen && ImGui::Button(a->kind == ArtKind::Character ? "Create NPC..."
                                                    : a->kind == ArtKind::Object  ? "Create item..."
                                                                                  : "Paint in Terrain Builder",
                                                    ImVec2(-1, 0))) {
        use = a;
    }
    if (change_buttons(ui, env, *a)) {
        a = chosen(ui, env);
        use = nullptr;
    }
    if (!a) {
        return nullptr;
    }
    facts_boxes(ui, env, *a);
    a = chosen(ui, env); /* the list has been read again if something was changed */
    if (!a) {
        return nullptr;
    }
    ImGui::Spacing();
    ImGui::SeparatorText("Used by");
    const std::vector<std::string> &uses = uses_now(ui, env).of(a->sprite);

    if (uses.empty()) {
        ImGui::TextDisabled("Nothing");
    }
    for (size_t i = 0; i < uses.size() && i < 20; i++) {
        ImGui::Bullet();
        ImGui::SameLine();
        ImGui::TextWrapped("%s", uses[i].c_str());
    }
    if (uses.size() > 20) {
        ImGui::TextDisabled("and %zu more", uses.size() - 20);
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
        ImGui::Text("Its pictures are moved to the folder .removed among the sprites.");
        if (ImGui::Button("Remove")) {
            const std::vector<int> before = env.wizard.files->all();

            if (remove_art(*env.wizard.files, *env.wizard.library, Art(*a), ui.note)) {
                for (const int nr : before) {
                    if (!env.wizard.files->has_file(nr)) {
                        env.removed(nr);
                    }
                }
                ui.run = -1;
                ui.selected = ui.name_for = -1;
                use = nullptr;
            }
            ImGui::CloseCurrentPopup();
        }
        same_line_if_fits("Cancel");
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    return use;
}
