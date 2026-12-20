/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/art_wizard.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <mutex>
#include "gfx/art_import.h"
#include "world/anim.h"

namespace {

const char *const STEPS[] = {"Kind", "Pictures", "Fit", "Finish"};
constexpr int STEP_COUNT = (int)(sizeof(STEPS) / sizeof(STEPS[0]));

/* what a file dialog picked (it may answer from another thread) */
struct {
    std::mutex lock;
    std::vector<std::string> paths;
    bool fresh = false;
} picked;

void SDLCALL dialog_done(void *, const char *const *list, int)
{
    std::lock_guard<std::mutex> guard(picked.lock);

    if (list && list[0]) {
        picked.paths.assign(1, list[0]);
        for (int i = 1; list[i]; i++) {
            picked.paths.push_back(list[i]);
        }
        std::sort(picked.paths.begin(), picked.paths.end());
        picked.fresh = true;
    }
}

const ObjectAnim *wizard_anim(int kind)
{
    return kind >= 2 ? &object_anims()[(size_t)(kind - 1)] : nullptr;
}

/* how many pictures the kind needs; an animation with lowered pictures may also be given them all */
int frames_needed(int kind)
{
    const ObjectAnim *a = wizard_anim(kind);

    return a ? a->frames : kind == 1 ? 2 : 1;
}

std::string needed_text(int kind)
{
    const ObjectAnim *a = wizard_anim(kind);
    const int n = frames_needed(kind);

    if (kind == 1) {
        return "2 pictures: first at rest, then in use";
    }
    if (a && a->step == 2) {
        return std::to_string(n) + " pictures, one per frame (or " + std::to_string(2 * n) +
               ": each frame followed by its lowered picture)";
    }
    return n == 1 ? "1 picture" : std::to_string(n) + " pictures, in the order they play";
}

bool right_count(int kind, size_t n)
{
    const ObjectAnim *a = wizard_anim(kind);

    return n == (size_t)frames_needed(kind) || (a && a->step == 2 && n == (size_t)anim_numbers(*a));
}

void drop_read(ArtWizard &w)
{
    free_frames(w.read);
    free_frames(w.fitted);
    w.note.clear();
    w.stale = true;
}

void read_source(ArtWizard &w)
{
    std::string err;

    drop_read(w);
    switch (w.source) {
    case ArtSource::Files:
        w.read = read_pictures(w.files, err);
        break;
    case ArtSource::Folder:
        w.read = read_pictures(folder_pictures(w.path), err);
        if (w.read.empty() && err.empty()) {
            err = "no PNG files in that folder";
        }
        break;
    case ArtSource::Sheet:
        w.read = read_sheet(w.path, w.cols, w.rows, err);
        break;
    case ArtSource::Pack:
        w.read = read_pack(w.path, w.pack_first, frames_needed(w.kind), err);
        break;
    }
    w.note = err;
}

/* fits what was read, adds the lowered pictures an animation needs, and makes the textures for the preview */
void refit(ArtWizard &w, SDL_Renderer *renderer)
{
    const ObjectAnim *a = wizard_anim(w.kind);

    for (Sprite &s : w.shown) {
        SDL_DestroyTexture(s.texture);
    }
    w.shown.clear();
    free_frames(w.fitted);
    w.stale = false;
    if (!right_count(w.kind, w.read.size())) {
        return;
    }
    w.note.clear();
    w.fitted = fit_frames(w.read, w.fit, NEW_SPRITE_SIZE_MAX, w.note);
    if (a && a->step == 2 && w.fitted.size() == (size_t)a->frames) {
        std::vector<SDL_Surface *> both;

        for (SDL_Surface *s : w.fitted) {
            both.push_back(s);
            both.push_back(lowered(s, w.keep));
        }
        w.fitted = both;
    }
    for (SDL_Surface *s : w.fitted) {
        Sprite sprite;

        sprite.texture = SDL_CreateTextureFromSurface(renderer, s);
        SDL_SetTextureScaleMode(sprite.texture, SDL_SCALEMODE_NEAREST);
        sprite.w = s->w;
        sprite.h = s->h;
        w.shown.push_back(sprite);
    }
}

void kind_step(ArtWizard &w)
{
    ImGui::TextUnformatted("What are you adding?");
    const auto choice = [&w](int kind, const char *name, const char *what) {
        if (ImGui::RadioButton(name, w.kind == kind) && w.kind != kind) {
            w.kind = kind;
            drop_read(w);
        }
        ImGui::Indent();
        ImGui::TextDisabled("%s", what);
        ImGui::Unindent();
    };

    choice(0, "A still object", "One picture: furniture, a plant, a weapon, anything that does not move.");
    choice(1, "An object with two states", "Off and on, shut and open: an item shows the second while in use.");
    for (size_t i = 1; i < object_anims().size(); i++) {
        const std::string name = std::string("An animation: ") + object_anims()[i].name;

        choice((int)i + 1, name.c_str(), needed_text((int)i + 1).c_str());
    }
}

void path_row(ArtWizard &w, const char *hint, bool folder, SDL_Window *window)
{
    ImGui::SetNextItemWidth(-100);
    ImGui::InputTextWithHint("##path", hint, w.path, sizeof(w.path));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        drop_read(w);
    }
    ImGui::SameLine();
    if (ImGui::Button("Browse...")) {
        static const SDL_DialogFileFilter png[] = {{"PNG pictures", "png"}};

        if (folder) {
            SDL_ShowOpenFolderDialog(dialog_done, nullptr, window, nullptr, false);
        } else {
            SDL_ShowOpenFileDialog(dialog_done, nullptr, window, png, 1, nullptr, false);
        }
    }
}

void source_step(ArtWizard &w, SDL_Window *window)
{
    {
        std::lock_guard<std::mutex> guard(picked.lock);

        if (picked.fresh) {
            picked.fresh = false;
            if (w.source == ArtSource::Files) {
                w.files = picked.paths;
            } else {
                snprintf(w.path, sizeof(w.path), "%s", picked.paths[0].c_str());
            }
            read_source(w);
        }
    }
    ImGui::Text("This needs %s.", needed_text(w.kind).c_str());
    ImGui::Spacing();
    const auto source = [&w](ArtSource s, const char *name) {
        if (ImGui::RadioButton(name, w.source == s) && w.source != s) {
            w.source = s;
            w.path[0] = 0;
            w.files.clear();
            drop_read(w);
        }
        ImGui::SameLine();
    };

    source(ArtSource::Files, "PNG files");
    source(ArtSource::Folder, "A folder");
    source(ArtSource::Sheet, "A sheet");
    source(ArtSource::Pack, "A graphics pack");
    ImGui::NewLine();
    switch (w.source) {
    case ArtSource::Files:
        if (ImGui::Button("Choose the PNG files...")) {
            static const SDL_DialogFileFilter png[] = {{"PNG pictures", "png"}};

            SDL_ShowOpenFileDialog(dialog_done, nullptr, window, png, 1, nullptr, true);
        }
        ImGui::TextDisabled("Several at once: they are taken in the order of their names.");
        for (const std::string &f : w.files) {
            ImGui::BulletText("%s", f.c_str());
        }
        break;
    case ArtSource::Folder:
        path_row(w, "the folder that holds the PNG files", true, window);
        ImGui::TextDisabled("Every PNG in it, in the order of the names.");
        break;
    case ArtSource::Sheet:
        path_row(w, "one PNG with all the pictures in a grid", false, window);
        ImGui::SetNextItemWidth(70);
        ImGui::InputInt("columns", &w.cols, 0);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70);
        ImGui::InputInt("rows", &w.rows, 0);
        ImGui::TextDisabled("Cells are taken row by row; empty ones are left out.");
        break;
    case ArtSource::Pack:
        path_row(w, "the folder of another client's graphics (gx00, pnglib, gfx)", true, window);
        ImGui::SetNextItemWidth(110);
        ImGui::InputInt("first picture number in the pack", &w.pack_first, 0);
        break;
    }
    if (w.source == ArtSource::Sheet || w.source == ArtSource::Pack) {
        ImGui::BeginDisabled(!w.path[0]);
        if (ImGui::Button("Read")) {
            read_source(w);
        }
        ImGui::EndDisabled();
    }
    if (!w.read.empty()) {
        ImGui::Spacing();
        ImGui::Text("Read %d picture%s, the first %d x %d.", (int)w.read.size(), w.read.size() == 1 ? "" : "s",
                    w.read[0]->w, w.read[0]->h);
    }
}

/* the frame to show now */
const Sprite *playing(const ArtWizard &w)
{
    const ObjectAnim *a = wizard_anim(w.kind);

    if (w.shown.empty()) {
        return nullptr;
    }
    /* the game steps an object's frames about ten times a second; a pair changes every second here */
    const size_t at = a ? (size_t)(SDL_GetTicks() / 100) % (size_t)a->frames * (size_t)a->step
                        : (size_t)(SDL_GetTicks() / 1000) % w.shown.size();

    return &w.shown[std::min(at, w.shown.size() - 1)];
}

void fit_step(ArtWizard &w, const ArtWizardEnv &env)
{
    const ObjectAnim *a = wizard_anim(w.kind);
    bool changed = false;

    changed |= ImGui::Checkbox("Remove a flat background colour", &w.fit.key);
    if (w.fit.key) {
        float rgb[3] = {w.fit.key_r / 255.f, w.fit.key_g / 255.f, w.fit.key_b / 255.f};

        ImGui::SameLine();
        if (ImGui::ColorEdit3("##key", rgb, ImGuiColorEditFlags_NoInputs)) {
            w.fit.key_r = (unsigned char)(rgb[0] * 255 + 0.5f);
            w.fit.key_g = (unsigned char)(rgb[1] * 255 + 0.5f);
            w.fit.key_b = (unsigned char)(rgb[2] * 255 + 0.5f);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Take the corner's") && !w.read.empty()) {
            Uint8 alpha = 0;

            SDL_ReadSurfacePixel(w.read[0], 0, 0, &w.fit.key_r, &w.fit.key_g, &w.fit.key_b, &alpha);
            changed = true;
        }
        ImGui::SetNextItemWidth(200);
        changed |= ImGui::SliderInt("how close a colour counts", &w.fit.tolerance, 0, 128);
    }
    changed |= ImGui::Checkbox("Cut off the empty edges and stand it on the tile", &w.fit.trim);
    ImGui::SetNextItemWidth(200);
    changed |= ImGui::SliderInt("height in pixels (0 = as it is)", &w.fit.height, 0, NEW_SPRITE_SIZE_MAX / 2);
    ImGui::SetNextItemWidth(200);
    changed |= ImGui::SliderInt("move right", &w.fit.move_x, -64, 64);
    ImGui::SetNextItemWidth(200);
    changed |= ImGui::SliderInt("lift up", &w.fit.lift, -64, 64);
    if (a && a->step == 2 && w.read.size() == (size_t)a->frames) {
        ImGui::SetNextItemWidth(200);
        changed |= ImGui::SliderInt("height when walls are hidden", &w.keep, 4, 64);
    }
    if (changed || w.stale) {
        refit(w, env.renderer);
    }
    ImGui::Spacing();
    StageScene scene = env.scene;

    scene.thing = playing(w);
    ImGui::SetNextItemWidth(200);
    ImGui::SliderFloat("zoom", &w.zoom, 1, 4, "%.0fx");
    art_stage(scene, ImVec2(ImGui::GetContentRegionAvail().x, 300), w.zoom);
    if (!w.shown.empty()) {
        ImGui::TextDisabled("%d x %d pixels, %d picture number%s", w.shown[0].w, w.shown[0].h, (int)w.shown.size(),
                            w.shown.size() == 1 ? "" : "s");
    }
}

} // namespace

ArtWizard::~ArtWizard()
{
    free_frames(read);
    free_frames(fitted);
}

int art_wizard(ArtWizard &w, const ArtWizardEnv &env)
{
    int made = 0;

    if (w.frame.opening) {
        w.kind = -1;
        w.source = ArtSource::Files;
        w.files.clear();
        w.path[0] = w.name[0] = 0;
        w.fit = FitOptions();
        w.fit.trim = true;
        drop_read(w);
    }
    if (!wizard_begin(w.frame, "Add new art", STEPS, STEP_COUNT, 720, 700)) {
        return 0;
    }
    const int step = w.frame.step;

    if (step == 0) {
        kind_step(w);
    } else if (step == 1) {
        source_step(w, env.window);
    } else if (step == 2) {
        fit_step(w, env);
    } else {
        ImGui::TextUnformatted("What should it be called in Studio?");
        ImGui::SetNextItemWidth(-1);
        ImGui::InputText("##name", w.name, sizeof(w.name));
        ImGui::Spacing();
        ImGui::TextWrapped("\"Add\" writes %d picture%s to the game's graphics folder. After that, \"Use it\" makes an "
                           "item out of it.",
                           (int)w.fitted.size(), w.fitted.size() == 1 ? "" : "s");
        if (!w.note.empty()) {
            ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", w.note.c_str());
        }
    }
    std::string why;

    if (w.kind < 0) {
        why = "choose what it is";
    } else if (step >= 1 && !right_count(w.kind, w.read.size())) {
        why = !w.note.empty()  ? w.note
              : w.read.empty() ? "choose the pictures"
                               : "that is " + std::to_string(w.read.size()) + " pictures: " + needed_text(w.kind);
    } else if (step >= 2 && w.fitted.empty() && !w.stale) {
        why = w.note;
    } else if (step == 3 && !w.name[0]) {
        why = "it needs a name";
    }
    if (wizard_end(w.frame, STEP_COUNT, "Add", why.empty() ? nullptr : why.c_str()) == WizardEnd::Finished) {
        const ObjectAnim *a = wizard_anim(w.kind);
        Art art;
        std::string err;

        art.name = w.name;
        art.status = a ? a->status : w.kind == 1 ? ART_PAIR : 0;
        const int first = add_art(*env.files, *env.library, env.gfx, art, w.fitted, err);

        if (first > 0) {
            made = first;
        } else {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Add new art", err.c_str(), env.window);
        }
    }
    return made;
}
