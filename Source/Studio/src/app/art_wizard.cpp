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
#include "app/art_wizard.h"
#include "app/label_above.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include "Common/flags.h"
#include "app/char_grid.h"
#include "Common/sprite_change.h"
#include "gfx/art_import.h"
#include "world/anim.h"
#include "world/words.h"

namespace {

const char *const STEPS[] = {"Kind", "Pictures", "Fit", "Finish"};
const char *const CHARACTER_STEPS[] = {"Kind", "Pictures", "Fit", "Check", "Finish"};

const ObjectAnim *wizard_anim(int kind)
{
    return kind >= 2 && kind < WIZARD_CHARACTER ? &object_anims()[(size_t)(kind - 1)] : nullptr;
}

/* how many pictures the kind needs */
int frames_needed(int kind)
{
    const ObjectAnim *a = wizard_anim(kind);

    return a ? a->frames : kind == 1 ? 2 : 1;
}

std::string needed_text(int kind)
{
    if (kind == WIZARD_GROUND) {
        return "one picture for each tile, 32 x 32 (a wider one is scaled down)";
    }
    if (kind == WIZARD_WALL) {
        return "one picture for each wall or tree";
    }
    const int n = frames_needed(kind);

    if (kind == 1) {
        return "2 pictures: at rest, then in use";
    }
    return n == 1 ? "1 picture" : std::to_string(n) + " pictures, in the order they play";
}

bool right_count(int kind, size_t n)
{
    return n == (size_t)frames_needed(kind);
}

bool character(const ArtWizard &w)
{
    return w.kind == WIZARD_CHARACTER;
}

/* whether enough was read to go on: a character may lack pictures until the check */
bool have_pictures(const ArtWizard &w)
{
    if (w.kind == WIZARD_WALL) {
        return !w.read.empty() && (!w.paired || w.read.size() % 2 == 0);
    }
    return character(w) || w.kind == WIZARD_GROUND ? !w.read.empty() : right_count(w.kind, w.read.size());
}

/* whether each picture is followed by a lowered one that is cut from it. Only what stands in the foreground has them: a
   thing looks the same while walls are hidden */
bool cuts_lowered(const ArtWizard &w)
{
    return w.kind == WIZARD_WALL && !w.paired && w.lowers;
}

/* how many pictures a wall has */
int each_wall(const ArtWizard &w)
{
    return w.paired || w.lowers ? 2 : 1;
}

void drop_read(ArtWizard &w)
{
    w.offsets.clear();
    free_frames(w.read);
    free_frames(w.fitted);
    w.note.clear();
    w.stale = true;
}

void read_source(ArtWizard &w)
{
    std::string err;

    drop_read(w);
    if (character(w)) {
        std::map<int, SDL_Surface *> found;

        if (w.source == ArtSource::Pack) {
            found = read_pack_character(w.path, w.pack_first, err);
        } else {
            const std::vector<std::string> files = w.source == ArtSource::Files ? w.files : character_pictures(w.path);
            std::map<int, std::string> at = offset_files(files, err);

            for (const auto &[offset, file] : w.replaced) {
                at[offset] = file;
            }
            for (const auto &[offset, file] : at) {
                const std::vector<SDL_Surface *> one = read_pictures({file}, err);

                if (one.empty()) {
                    break;
                }
                found[offset] = one[0];
            }
        }
        if (w.source == ArtSource::Pack) {
            for (const auto &[offset, file] : w.replaced) {
                const std::vector<SDL_Surface *> one = read_pictures({file}, err);

                if (!one.empty()) {
                    SDL_DestroySurface(found.count(offset) ? found[offset] : nullptr);
                    found[offset] = one[0];
                }
            }
        }
        for (const auto &[offset, surface] : found) {
            w.offsets.push_back(offset);
            w.read.push_back(surface);
        }
        w.note = err;
        return;
    }
    switch (w.source) {
    case ArtSource::Files:
        w.read = read_pictures(w.files, err);
        break;
    case ArtSource::Folder:
        w.read = read_pictures(folder_pictures(w.path), err);
        if (w.read.empty() && err.empty()) {
            err = "There are no PNG files in this folder.";
        }
        break;
    case ArtSource::Sheet:
        w.read = read_sheet(w.path, w.cols, w.rows, err);
        break;
    case ArtSource::Pack:
        w.read = read_pack(w.path, w.pack_first,
                           w.kind == WIZARD_GROUND || w.kind == WIZARD_WALL ? std::clamp(w.pack_count, 1, 400)
                                                                            : frames_needed(w.kind),
                           err);
        break;
    }
    w.note = err;
}

/* fits what was read, adds the lowered pictures of walls, and makes the textures for the preview */
void refit(ArtWizard &w, SDL_Renderer *renderer)
{
    for (Sprite &s : w.shown) {
        SDL_DestroyTexture(s.texture);
    }
    w.shown.clear();
    free_frames(w.fitted);
    w.stale = false;
    if (!have_pictures(w)) {
        return;
    }
    std::vector<SDL_Point> nudge;

    for (int offset : w.offsets) {
        const auto at = w.nudges.find(offset);

        nudge.push_back(at == w.nudges.end() ? SDL_Point{0, 0} : at->second);
    }
    w.note.clear();
    if (w.kind == WIZARD_GROUND) {
        w.fitted = floor_tiles(w.read, w.fit, w.note);
    } else {
        w.fitted = fit_frames(w.read, w.fit, NEW_SPRITE_SIZE_MAX, w.note, &nudge);
    }
    if (cuts_lowered(w)) {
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
            w.light = ArtLight(); /* a wall is no door, though one was made up to the last step */
            drop_read(w);
        }
        ImGui::Indent();
        ImGui::TextDisabled("%s", what);
        ImGui::Unindent();
    };

    choice(0, "Still object", "One picture: furniture, a plant, a weapon, anything that does not move");
    choice(1, "Object with two states",
           "Off and on, or closed and open: an item shows the second picture while in use");
    for (size_t i = 1; i < object_anims().size(); i++) {
        const std::string name = std::string("Animation: ") + object_anims()[i].name;

        choice((int)i + 1, name.c_str(), needed_text((int)i + 1).c_str());
    }
    choice(WIZARD_GROUND, "Ground tiles",
           "The map's background: grass, floors, paths. One tile or many, cut to the game's diamond.");
    choice(WIZARD_WALL, "Walls and trees",
           "The map's foreground. While walls are hidden the game shows a lowered picture of each: it is cut from "
           "yours, or you bring your own.");
    choice(WIZARD_CHARACTER, "Character", "A person or monster with all its animations: 392 numbered pictures");
    if (w.kind == WIZARD_CHARACTER || w.kind == WIZARD_WALL) {
        w.fit.trim = false; /* each picture keeps its own place, or a swung sword would move the body */
    } else if (w.kind >= 0) {
        w.fit.trim = true;
    }
}

void path_row(ArtWizard &w, const char *hint, bool folder, SDL_Window *window)
{
    ImGui::SetNextItemWidth(-100);
    ImGui::InputTextWithHint("##path", hint, w.path, sizeof(w.path));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        drop_read(w);
    }
    same_line_if_fits("Browse...");
    if (ImGui::Button("Browse...")) {
        if (folder) {
            w.source_dialog.folder(window);
        } else {
            w.source_dialog.png_files(window);
        }
    }
}

void source_step(ArtWizard &w, SDL_Window *window)
{
    if (std::vector<std::string> chosen; w.source_dialog.chosen(chosen)) {
        if (w.source == ArtSource::Files) {
            w.files = chosen;
        } else {
            snprintf(w.path, sizeof(w.path), "%s", chosen[0].c_str());
        }
        read_source(w);
    }
    if (character(w)) {
        ImGui::TextUnformatted("A complete character has 392 pictures, but fewer are accepted. The files are called as "
                               "in the game's own folders (walk/up.1.png), or the last number in a name says which "
                               "picture it is, counted from the first: 0 to 447 (walk_066.png).");
    } else {
        ImGui::Text("This needs %s.", needed_text(w.kind).c_str());
    }
    ImGui::Spacing();
    const auto source = [&w](ArtSource s, const char *name) {
        if (ImGui::RadioButton(name, w.source == s) && w.source != s) {
            w.source = s;
            w.path[0] = 0;
            w.files.clear();
            w.replaced.clear();
            drop_read(w);
        }
        ImGui::SameLine();
    };

    source(ArtSource::Files, "PNG files");
    source(ArtSource::Folder, "Folder");
    if (!character(w)) {
        source(ArtSource::Sheet, "Sheet");
    }
    source(ArtSource::Pack, "Graphics pack");
    ImGui::NewLine();
    switch (w.source) {
    case ArtSource::Files:
        if (ImGui::Button("Choose PNG files...")) {
            w.source_dialog.png_files(window, true);
        }
        ImGui::TextDisabled(character(w) ? "You can choose several."
                                         : "You can choose several. They are used in the order of their names.");
        for (size_t i = 0; i < w.files.size() && i < 10; i++) {
            ImGui::BulletText("%s", w.files[i].c_str());
        }
        if (w.files.size() > 10) {
            ImGui::BulletText("and %d more", (int)w.files.size() - 10);
        }
        break;
    case ArtSource::Folder:
        path_row(w, "Folder with the PNG files", true, window);
        ImGui::TextDisabled(character(w) ? "Uses the PNG files in the folder, or those in the folders inside it."
                                         : "Uses every PNG file in the folder, in the order of their names.");
        break;
    case ArtSource::Sheet:
        path_row(w, "PNG file with all pictures in a grid", false, window);
        ImGui::SetNextItemWidth(70);
        ImGui::InputInt("Columns", &w.cols, 0);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70);
        ImGui::InputInt("Rows", &w.rows, 0);
        ImGui::TextDisabled("Cells are read row by row. Empty cells are skipped.");
        break;
    case ArtSource::Pack:
        path_row(w, "Folder with another client's graphics (gx00, pnglib, gfx)", true, window);
        ImGui::SetNextItemWidth(110);
        ImGui::InputInt(character(w) ? "First picture number of the character" : "First picture number in the pack",
                        &w.pack_first, 0);
        if (w.kind == WIZARD_GROUND || w.kind == WIZARD_WALL) {
            ImGui::SetNextItemWidth(110);
            ImGui::InputInt("Number of pictures", &w.pack_count, 0);
        }
        break;
    }
    if (w.source != ArtSource::Files) {
        ImGui::BeginDisabled(!w.path[0]);
        if (ImGui::Button("Load")) {
            read_source(w);
        }
        ImGui::EndDisabled();
    }
    if (w.kind == WIZARD_WALL &&
        ImGui::Checkbox("Every second picture is the lowered version of the one before", &w.paired)) {
        w.stale = true;
    }
    if (character(w) && !w.read.empty()) {
        ImGui::Spacing();
        ImGui::Text("Loaded %d of 392 pictures.", (int)w.read.size());
        if (w.read.size() < character_offsets().size()) {
            ImGui::TextColored(WARN, "The Check step shows which ones are missing.");
        }
    } else if (!w.read.empty()) {
        ImGui::Spacing();
        ImGui::Text("Loaded %s, the first %d x %d pixels.", counted(w.read.size(), "picture").c_str(), w.read[0]->w,
                    w.read[0]->h);
    }
}

/* the frame to show now */
const Sprite *playing(const ArtWizard &w)
{
    const ObjectAnim *a = wizard_anim(w.kind);

    if (w.shown.empty()) {
        return nullptr;
    }
    if (character(w)) { /* walking towards you, or what there is */
        for (const FrameRun &r : character_runs()) {
            if (std::string(r.action) == "Walk" && r.direction == "Down") {
                const int offset = r.offset + (int)(SDL_GetTicks() / 100) % r.count;
                const auto at = std::lower_bound(w.offsets.begin(), w.offsets.end(), offset);

                if (at != w.offsets.end() && *at == offset) {
                    return &w.shown[(size_t)(at - w.offsets.begin())];
                }
            }
        }
        return &w.shown[0];
    }
    /* the game steps an object's frames about ten times a second; a pair changes every second here */
    const size_t at =
            a ? (size_t)(SDL_GetTicks() / 100) % (size_t)a->frames : (size_t)(SDL_GetTicks() / 1000) % w.shown.size();

    return &w.shown[std::min(at, w.shown.size() - 1)];
}

/* ground tiles only need their background taken out: the diamond is the game's */
void ground_step(ArtWizard &w, const ArtWizardEnv &env)
{
    bool changed = ImGui::Checkbox("Remove background colour", &w.fit.key);

    if (w.fit.key) {
        ImGui::SetNextItemWidth(200);
        changed |= ImGui::SliderInt("Colour tolerance", &w.fit.tolerance, 0, 128);
        ImGui::TextDisabled("The background is magenta.");
    }
    if (changed || w.stale) {
        refit(w, env.renderer);
    }
    ImGui::TextWrapped("The ground is covered with the new tile%s, to show where the edges meet.",
                       w.shown.size() == 1 ? "" : "s");
    StageScene scene = env.scene;

    for (const Sprite &s : w.shown) {
        scene.mix.push_back(&s);
    }
    ImGui::SetNextItemWidth(200);
    ImGui::SliderFloat("Zoom", &w.zoom, 1, 4, "%.0fx");
    art_stage(scene, ImVec2(ImGui::GetContentRegionAvail().x, 360), w.zoom);
    if (!w.shown.empty()) {
        ImGui::TextDisabled("%s", counted(w.shown.size(), "tile").c_str());
    }
}

void fit_step(ArtWizard &w, const ArtWizardEnv &env)
{
    if (w.kind == WIZARD_GROUND) {
        ground_step(w, env);
        return;
    }
    bool changed = false;

    changed |= ImGui::Checkbox("Remove background colour", &w.fit.key);
    if (w.fit.key) {
        float rgb[3] = {w.fit.key_r / 255.f, w.fit.key_g / 255.f, w.fit.key_b / 255.f};

        ImGui::SameLine();
        if (ImGui::ColorEdit3("##key", rgb, ImGuiColorEditFlags_NoInputs)) {
            w.fit.key_r = (unsigned char)(rgb[0] * 255 + 0.5f);
            w.fit.key_g = (unsigned char)(rgb[1] * 255 + 0.5f);
            w.fit.key_b = (unsigned char)(rgb[2] * 255 + 0.5f);
            changed = true;
        }
        same_line_if_fits("Use corner colour");
        if (ImGui::SmallButton("Use corner colour") && !w.read.empty()) {
            Uint8 alpha = 0;

            SDL_ReadSurfacePixel(w.read[0], 0, 0, &w.fit.key_r, &w.fit.key_g, &w.fit.key_b, &alpha);
            changed = true;
        }
        ImGui::SetNextItemWidth(200);
        changed |= ImGui::SliderInt("Colour tolerance", &w.fit.tolerance, 0, 128);
    }
    changed |= ImGui::Checkbox("Trim empty edges and place it on the tile", &w.fit.trim);
    ImGui::SetNextItemWidth(200);
    changed |= ImGui::SliderInt("Height in pixels (0 = unchanged)", &w.fit.height, 0, NEW_SPRITE_SIZE_MAX / 2);
    ImGui::SetNextItemWidth(200);
    changed |= ImGui::SliderInt("Move right", &w.fit.move_x, -64, 64);
    ImGui::SetNextItemWidth(200);
    changed |= ImGui::SliderInt("Move up", &w.fit.lift, -64, 64);
    if (w.kind == WIZARD_WALL && !w.paired) {
        changed |= ImGui::Checkbox("Lower it while walls are hidden", &w.lowers);
        help_marker(
                "For walls and trees: a picture is cut from yours for that. Not for a table: only its legs would be "
                "left.");
    }
    if (cuts_lowered(w)) {
        ImGui::SetNextItemWidth(200);
        changed |= ImGui::SliderInt("Height when walls are hidden", &w.keep, 4, 64);
    }
    /* 392 pictures are too many to fit again at every step of a slider */
    if (changed && character(w)) {
        w.stale = true;
    }
    if ((changed && !character(w)) || (w.stale && !ImGui::IsMouseDown(ImGuiMouseButton_Left))) {
        refit(w, env.renderer);
    }
    ImGui::Spacing();
    StageScene scene = env.scene;

    scene.thing = playing(w);
    if (w.kind == WIZARD_WALL && !w.shown.empty()) {
        const int each = each_wall(w), walls = (int)w.shown.size() / each;

        if (each == 2) {
            ImGui::Checkbox("Walls hidden", &w.hidden);
        }
        if (walls > 1) {
            if (each == 2) {
                ImGui::SameLine();
            }
            ImGui::SetNextItemWidth(200);
            ImGui::SliderInt("Wall", &w.shown_one, 0, walls - 1);
        }
        w.shown_one = std::clamp(w.shown_one, 0, walls - 1);
        scene.thing = &w.shown[(size_t)(w.shown_one * each + (each == 2 && w.hidden))];
        scene.row = true;
    }
    ImGui::SetNextItemWidth(200);
    ImGui::SliderFloat("Zoom", &w.zoom, 1, 4, "%.0fx");
    art_stage(scene, ImVec2(ImGui::GetContentRegionAvail().x, 300), w.zoom);
    if (!w.shown.empty()) {
        ImGui::TextDisabled("%d x %d pixels, %d picture%s", w.shown[0].w, w.shown[0].h, (int)w.shown.size(),
                            w.shown.size() == 1 ? "" : "s");
    }
}

/* the chosen animation picture by picture, and putting it right */
void run_detail(ArtWizard &w, const ArtWizardEnv &env, const CharFrames &frame)
{
    if (w.run < 0) {
        ImGui::TextDisabled("Click an animation to see its pictures and adjust it.");
        return;
    }
    const FrameRun &r = character_runs()[(size_t)w.run];

    w.picture = std::min(w.picture, r.count - 1);
    ImGui::Text("%s: %s", r.action, r.direction.c_str());
    for (int i = 0; i < r.count; i++) {
        const Sprite *s = frame(r.offset + i);

        ImGui::PushID(i);
        if (i) {
            ImGui::SameLine();
        }
        ImGui::BeginGroup();
        const bool hit = ImGui::InvisibleButton("##picture", ImVec2(80, 110));
        const ImVec2 p0 = ImGui::GetItemRectMin(), p1 = ImGui::GetItemRectMax();
        ImDrawList *d = ImGui::GetWindowDrawList();

        d->AddRectFilled(p0, p1, IM_COL32(72, 76, 84, 255));
        if (s) {
            draw_figure(*s, p0, p1);
        } else {
            d->AddText(ImVec2(p0.x + 12, p0.y + 46), IM_COL32(255, 110, 90, 255), "Missing");
        }
        d->AddRect(p0, p1, w.picture == i ? IM_COL32(255, 200, 60, 255) : IM_COL32(40, 40, 50, 255), 0, 0,
                   w.picture == i ? 3.f : 1.f);
        ImGui::TextDisabled("%d", r.offset + i);
        ImGui::EndGroup();
        if (hit) {
            w.picture = i;
        }
        ImGui::PopID();
    }
    const int offset = r.offset + w.picture;

    if (ImGui::Button("Replace selected picture...")) {
        w.replacing = offset;
        w.replace_dialog.png_files(env.window);
    }
    same_line_if_fits("Reload pictures");
    if (ImGui::Button("Reload pictures")) {
        read_source(w);
    }
    ImGui::SameLine();
    ImGui::TextDisabled("After you edit them in a paint program");
    ImGui::TextUnformatted("Move");
    const struct {
        const char *name;
        int x, y;
    } moves[] = {{"Left", -1, 0}, {"Right", 1, 0}, {"Up", 0, -1}, {"Down", 0, 1}};

    for (const auto &m : moves) {
        ImGui::SameLine();
        if (ImGui::Button(m.name)) {
            for (int i = 0; i < r.count; i++) {
                if (!w.one_picture || i == w.picture) {
                    SDL_Point &p = w.nudges[r.offset + i];

                    p.x += m.x;
                    p.y += m.y;
                    w.stale = true;
                }
            }
        }
    }
    ImGui::SameLine();
    ImGui::Checkbox("Only the selected picture", &w.one_picture);
}

void check_step(ArtWizard &w, const ArtWizardEnv &env)
{
    if (std::vector<std::string> chosen; w.replace_dialog.chosen(chosen)) {
        w.replaced[w.replacing] = chosen[0];
        read_source(w);
    }
    if (w.stale) {
        refit(w, env.renderer);
    }
    const CharFrames frame = [&w](int offset) -> const Sprite * {
        const auto at = std::lower_bound(w.offsets.begin(), w.offsets.end(), offset);
        const size_t i = (size_t)(at - w.offsets.begin());

        return at != w.offsets.end() && *at == offset && i < w.shown.size() ? &w.shown[i] : nullptr;
    };
    const auto missing = (size_t)std::ranges::count_if(
            character_offsets(), [&w](int offset) { return !std::ranges::binary_search(w.offsets, offset); });

    if (missing) {
        ImGui::TextColored(BAD, "%s missing (red). You can still add it: the game draws nothing in their place.",
                           counted(missing, "picture").c_str());
    } else {
        ImGui::TextUnformatted("All 392 pictures are there. Look through every animation.");
    }
    ImGui::BeginChild("##grid", ImVec2(0, -230));
    char_grid(frame, w.run);
    ImGui::EndChild();
    ImGui::Separator();
    run_detail(w, env, frame);
}

} // namespace

ArtWizard::~ArtWizard()
{
    free_frames(read);
    free_frames(fitted);
}

bool blocks_boxes(uint32_t &blocks)
{
    bool changed = ImGui::CheckboxFlags("Blocks the way", &blocks, MF_MOVEBLOCK);

    changed |= ImGui::CheckboxFlags("Blocks sight", &blocks, MF_SIGHTBLOCK);
    return changed;
}

bool light_boxes(ArtKind kind, ArtLight &light, const Sprite *picture)
{
    static constexpr const char *WORDS[ART_FORMS] = {
            "Object: casts a shadow",       "Wall that fills its tile",     "Wall with a window",
            "Window with painted shades",   "Closed door, north to south",  "Closed door, west to east",
            "Flat or clear: no shadow",     "Fence, north to south",        "Fence, west to east",
            "Fence corner, north and west", "Fence corner, north and east", "Fence corner, south and west",
            "Fence corner, south and east"};
    bool changed = false;

    label_above("Light and shadow", -1,
                "How the game lights it. A wall stops light and has a bright and a dark side. A window lets light "
                "through its opening. A closed door stops light (first picture; the second is the open door). This "
                "depends only on the picture: a wall you can walk through is lit like any other.");
    if (ImGui::BeginCombo("##form", WORDS[(int)light.form])) {
        for (int i = 0; i < ART_FORMS; i++) {
            const bool door = i == (int)ArtForm::DoorX || i == (int)ArtForm::DoorY;

            if (door && kind != ArtKind::Object) {
                continue; /* it opens, so it is an item */
            }
            if (ImGui::Selectable(WORDS[i], i == (int)light.form) && i != (int)light.form) {
                light.form = (ArtForm)i;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    if (bool shines = light.flame >= 0; ImGui::Checkbox("Can give light", &shines)) {
        light.flame = shines ? (picture ? picture->h / 3 : 0) : -1;
        changed = true;
    }
    if (!picture || picture->w <= 0) {
        return changed;
    }
    ImGui::TextWrapped(
            "Right-click the middle of its foot, where it touches the ground: its shadow starts there.%s",
            light.flame < 0
                    ? ""
                    : " Click the flame: its height sets how far the light reaches and how long the shadows are.");
    constexpr float ZOOM = 3;
    const ImVec2 at = ImGui::GetCursorScreenPos(), size((float)picture->w * ZOOM, (float)picture->h * ZOOM);
    const int middle_x = picture->w / 2, middle_y = picture->h - 8; /* of the tile, on the picture */

    ImGui::InvisibleButton("##picture", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    if (ImGui::IsItemHovered()) {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const int x = (int)((mouse.x - at.x) / ZOOM), y = (int)((mouse.y - at.y) / ZOOM);

        if (light.flame >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            light.flame = std::clamp(y, 0, std::min(255, picture->h - 1));
            changed = true;
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            light.stand_x = std::clamp(x - middle_x, -64, 64);
            light.stand_y = std::clamp(y - middle_y, -64, 64);
            changed = true;
        }
    }
    ImDrawList *d = ImGui::GetWindowDrawList();
    const auto on = [&at](float x, float y) {
        return ImVec2(at.x + x * ZOOM, at.y + y * ZOOM);
    };
    const float mx = (float)middle_x, my = (float)middle_y;
    const float sx = mx + (float)light.stand_x, sy = my + (float)light.stand_y;

    d->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), IM_COL32(40, 40, 40, 255));
    d->AddQuad(on(mx, my - 8), on(mx + 16, my), on(mx, my + 8), on(mx - 16, my), IM_COL32(255, 255, 0, 120));
    if (picture->texture) {
        d->AddImage((ImTextureID)(uintptr_t)picture->texture, at, ImVec2(at.x + size.x, at.y + size.y));
    }
    if (light.flame >= 0) {
        const float row = (float)light.flame + 0.5f;

        d->AddLine(on(0, row), on((float)picture->w, row), IM_COL32(0, 255, 255, 200));
    }
    d->AddLine(on(sx - 3, sy), on(sx + 3, sy), IM_COL32(255, 0, 255, 255), 2);
    d->AddLine(on(sx, sy - 3), on(sx, sy + 3), IM_COL32(255, 0, 255, 255), 2);
    return changed;
}

int art_wizard(ArtWizard &w, const ArtWizardEnv &env)
{
    int made = 0;

    if (w.frame.opening) {
        w.kind = -1;
        w.source = ArtSource::Files;
        w.files.clear();
        w.replaced.clear();
        w.nudges.clear();
        w.run = -1;
        w.path[0] = w.name[0] = 0;
        w.blocks = MF_MOVEBLOCK | MF_SIGHTBLOCK;
        w.paired = false;
        w.lowers = true;
        w.light = ArtLight();
        w.fit = FitOptions();
        w.fit.trim = true;
        drop_read(w);
    }
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const bool is_character = character(w);
    const int count = is_character ? 5 : 4;

    /* big: a character's check shows ten animations across */
    if (!wizard_begin(w.frame, "Add art", is_character ? CHARACTER_STEPS : STEPS, count,
                      std::min(1200.f, screen.x * 0.92f), std::min(880.f, screen.y * 0.94f))) {
        return 0;
    }
    const int step = w.frame.step;
    const int last = count - 1;

    if (step == 0) {
        kind_step(w);
    } else if (step == 1) {
        source_step(w, env.window);
    } else if (step == 2) {
        fit_step(w, env);
    } else if (step < last) {
        check_step(w, env);
    } else {
        const ArtKind kind = is_character              ? ArtKind::Character
                             : w.kind == WIZARD_GROUND ? ArtKind::Floor
                             : w.kind == WIZARD_WALL   ? ArtKind::Wall
                                                       : ArtKind::Object;
        const std::string name = is_character ? sprite_word(w.name) : sprite_path("", w.name);

        ImGui::TextUnformatted("Name");
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##name", is_character ? "Such as Old Knight" : "Such as lamps/old lantern", w.name,
                                 sizeof(w.name));
        ImGui::TextDisabled("Saved as %s%s", art_folder(kind), name.empty() ? "..." : name.c_str());
        if (w.kind == WIZARD_WALL) {
            ImGui::Spacing();
            blocks_boxes(w.blocks);
        }
        if (!is_character && w.kind != WIZARD_GROUND) {
            ImGui::Spacing();
            light_boxes(w.kind == WIZARD_WALL ? ArtKind::Wall : ArtKind::Object, w.light,
                        w.shown.empty() ? nullptr : &w.shown[0]);
        }
        ImGui::Spacing();
        ImGui::TextWrapped("\"Add\" saves %d picture%s in the game's folder of sprites. You can then %s.",
                           (int)w.fitted.size(), w.fitted.size() == 1 ? "" : "s",
                           is_character                                       ? "create an NPC with it"
                           : w.kind == WIZARD_GROUND || w.kind == WIZARD_WALL ? "paint with it"
                                                                              : "create an item with it");
        if (is_character && w.offsets.size() < character_offsets().size()) {
            ImGui::TextColored(WARN, "%d of the 392 pictures are missing.",
                               (int)(character_offsets().size() - w.offsets.size()));
        }
        if (!w.note.empty()) {
            ImGui::TextColored(BAD, "%s", w.note.c_str());
        }
    }
    std::string why;

    if (w.kind < 0) {
        why = "Choose what to add.";
    } else if (step >= 1 && !have_pictures(w)) {
        why = !w.note.empty() ? w.note
              : w.read.empty()
                      ? "Choose the pictures."
                      : "Loaded " + counted(w.read.size(), "picture") + ", but this needs " + needed_text(w.kind) + ".";
    } else if (step >= 2 && w.fitted.empty() && !w.stale) {
        why = w.note;
    } else if (step == last && sprite_word(w.name).empty()) {
        why = "Enter a name.";
    }
    if (wizard_end(w.frame, count, "Add", why.empty() ? nullptr : why.c_str()) == WizardEnd::Finished) {
        const ObjectAnim *a = wizard_anim(w.kind);
        Art art;
        std::string err;

        art.name = w.name;
        art.status = a ? a->status : w.kind == 1 ? ART_PAIR : 0;
        art.kind = w.kind == WIZARD_GROUND ? ArtKind::Floor : w.kind == WIZARD_WALL ? ArtKind::Wall : ArtKind::Object;
        art.blocks = w.kind == WIZARD_WALL ? w.blocks : 0;
        art.light = w.kind == WIZARD_GROUND ? ArtLight() : w.light;
        std::map<int, SDL_Surface *> by_offset;

        for (size_t i = 0; i < w.offsets.size() && i < w.fitted.size(); i++) {
            by_offset[w.offsets[i]] = w.fitted[i];
        }
        const int first = is_character ? add_character(*env.files, *env.library, w.name, by_offset, err)
                                       : add_art(*env.files, *env.library, art, w.fitted, err, each_wall(w));

        if (first > 0) {
            made = first;
        } else {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Add art", err.c_str(), env.window);
        }
    }
    return made;
}
