/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/window.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

#include "figure/figure_text.h"
#include "fit/compare.h"

namespace fs = std::filesystem;

namespace {

constexpr float LEFT = 290, RIGHT = 290; /* the panels' widths */
constexpr ImVec4 GOOD(0.5f, 1, 0.5f, 1), BAD(1, 0.5f, 0.4f, 1);
constexpr ImU32 CHOSEN = IM_COL32(255, 210, 90, 255), HOVERED = IM_COL32(150, 160, 190, 255),
                FRAME = IM_COL32(60, 62, 78, 255), STAGE_BACK = IM_COL32(24, 24, 32, 255);

constexpr ImGuiWindowFlags PANEL = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;

/* what the character stands on: the game's floors, a few pictures each */
struct Floor {
    const char *name;
    std::vector<int> pictures;
};
const std::vector<Floor> &floors()
{
    static const std::vector<Floor> all = {{"Grass", {551, 552, 554}},
                                           {"Cobblestones", {542, 543, 544, 545, 546, 547, 548, 549}},
                                           {"Wood", {133, 134, 135, 136, 137, 139, 140, 141}},
                                           {"Stone", {1100}},
                                           {"Nothing", {}}};
    return all;
}

/* how a surface takes the light, by what people call it */
struct Finish {
    const char *name;
    double ambient, diffuse, shine, sharpness;
};
constexpr Finish FINISHES[] = {{"Skin", 29, 86, 17, 9},   {"Cloth", 34, 62, 4, 6},
                               {"Suede", 32, 52, 12, 14}, {"Shiny leather", 8, 7, 108, 22},
                               {"Metal", 12, 65, 61, 12}, {"Bright metal", 25, 70, 40, 10},
                               {"Hair", 40, 30, 12, 9}};

/* the middle of a tile in a character's picture */
constexpr float FOOT_X = PICTURE_SIZE / 2.f, FOOT_Y = 57;

std::string first_picture(const std::string &graphics, int first, int offset)
{
    char name[32];

    snprintf(name, sizeof(name), "/%05d.png", first + offset);
    return graphics + name;
}

template <class F> void panel(const char *id, ImVec2 at, ImVec2 size, F contents)
{
    ImGui::SetNextWindowPos(at);
    ImGui::SetNextWindowSize(size);
    if (ImGui::Begin(id, nullptr, PANEL)) {
        contents();
    }
    ImGui::End();
}

void help(const char *tip)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
        ImGui::SetTooltip("%s", tip);
    }
}

/* a picture to click: a frame around it, bright when chosen */
bool picture_button(const char *id, ImTextureID picture, ImVec2 size, bool chosen, ImVec2 uv0 = {0, 0},
                    ImVec2 uv1 = {1, 1})
{
    const bool clicked = ImGui::InvisibleButton(id, size);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList *d = ImGui::GetWindowDrawList();

    d->AddRectFilled(a, b, STAGE_BACK, 4);
    if (picture) {
        d->AddImage(picture, a, b, uv0, uv1);
    }
    d->AddRect(a, b, chosen ? CHOSEN : ImGui::IsItemHovered() ? HOVERED : FRAME, 4, chosen ? 2.f : 1.f);
    return clicked;
}

} // namespace

Window::Window(SDL_Renderer *renderer, std::string figures_folder, std::string graphics_folder)
    : figures(std::move(figures_folder)), graphics(std::move(graphics_folder)), textures(renderer)
{}

bool Window::open(const std::string &path, std::string &err)
{
    if (!document.open(path, err)) {
        return false;
    }
    problem.clear();
    return true;
}

bool Window::compare_with(int first, std::string &err)
{
    if (!first) {
        original.clear();
        compared = 0;
        return true;
    }
    PictureSet loaded;

    if (!load_original(graphics, first, loaded, err)) {
        return false;
    }
    original = std::move(loaded);
    compared = first;
    return true;
}

void Window::quit()
{
    lose(Ask::Quit);
}

/* goes on with it, after a question if there is something to lose */
void Window::lose(Ask what)
{
    ask = what;
    if (document.dirty()) {
        open_next = "Not saved yet";
    } else if (what == Ask::Quit) {
        running = false;
    } else if (what == Ask::Open) {
        open(wanted, problem);
    }
}

void Window::save()
{
    problem.clear();
    document.save(problem);
}

void Window::menus()
{
    if (!ImGui::BeginMainMenuBar()) {
        return;
    }
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Open...", "Ctrl+O")) {
            open_next = "Open a character";
        }
        if (ImGui::MenuItem("Save", "Ctrl+S", false, document.is_open() && document.dirty())) {
            save();
        }
        if (ImGui::MenuItem("New from this one...", nullptr, false, document.is_open())) {
            open_next = "New character";
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Quit")) {
            quit();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, document.can_undo())) {
            document.undo();
        }
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, document.can_redo())) {
            document.redo();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Floor")) {
        for (size_t i = 0; i < floors().size(); i++) {
            if (ImGui::MenuItem(floors()[i].name, nullptr, floor == (int)i)) {
                floor = (int)i;
            }
        }
        ImGui::EndMenu();
    }
    if (document.is_open()) {
        ImGui::Separator();
        ImGui::TextUnformatted(document.figure().name.c_str());
        if (document.dirty()) {
            ImGui::TextColored(GOOD, "(changed)");
        }
    }
    if (!problem.empty()) {
        ImGui::TextColored(BAD, "%s", problem.c_str());
    }
    ImGui::EndMainMenuBar();
}

void Window::keys()
{
    const ImGuiIO &io = ImGui::GetIO();

    if (io.WantTextInput || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId)) {
        return;
    }
    if (io.KeyCtrl) {
        if (ImGui::IsKeyPressed(ImGuiKey_Z)) {
            io.KeyShift ? document.redo() : document.undo();
        } else if (ImGui::IsKeyPressed(ImGuiKey_Y)) {
            document.redo();
        } else if (ImGui::IsKeyPressed(ImGuiKey_S, false) && document.dirty()) {
            save();
        } else if (ImGui::IsKeyPressed(ImGuiKey_O, false)) {
            open_next = "Open a character";
        }
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
        stage.playing = !stage.playing;
    } else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) {
        stage.step(1);
    } else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) {
        stage.step(-1);
    }
}

void Window::shape_panel()
{
    static constexpr struct {
        const char *name;
        std::initializer_list<Shape> sliders;
    } GROUPS[] = {
            {"Whole body", {Shape::Size, Shape::Build, Shape::Head}},
            {"Trunk", {Shape::Shoulders, Shape::Chest, Shape::Belly, Shape::Hips, Shape::Torso}},
            {"Arms and legs", {Shape::Arms, Shape::ArmWidth, Shape::Legs, Shape::LegWidth}},
            {"In the hand", {Shape::Weapon}},
    };
    const float reset = ImGui::GetFrameHeight();

    ImGui::SeparatorText("Shape");
    for (const auto &group : GROUPS) {
        ImGui::Spacing();
        ImGui::TextDisabled("%s", group.name);
        for (const Shape s : group.sliders) {
            const ShapeSlider &slider = SHAPE_SLIDERS[(size_t)s];
            const double value = document.shape(s);
            /* the mark stands in the middle at 100, whatever the two ends are */
            float mark =
                    (float)(value < 100 ? (value - 100) / (100 - slider.least) : (value - 100) / (slider.most - 100));
            char text[16];
            const std::string word = "##" + std::string(slider.name) + " slider";

            ImGui::PushID(slider.name);
            snprintf(text, sizeof(text), "%.0f%%%%", value);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(slider.name);
            help(slider.help);
            ImGui::SameLine(100);
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - reset - 6);
            if (ImGui::SliderFloat(word.c_str(), &mark, -1, 1, text, ImGuiSliderFlags_NoInput)) {
                document.set_shape(s, std::round(100 + mark * (mark < 0 ? 100 - slider.least : slider.most - 100)));
            }
            help(slider.help);
            if (document.shape(s) != 100) {
                ImGui::SameLine(0, 6);
                if (ImGui::Button("x", ImVec2(reset, 0))) {
                    document.set_shape(s, 100);
                }
                help("Back to how it was");
            }
            ImGui::PopID();
        }
    }
    ImGui::Spacing();
    if (ImGui::Button("All back to how they were")) {
        document.reset_shape();
    }
}

void Window::material(size_t which)
{
    Material m = document.figure().materials[which];
    float rgb[3] = {(float)m.colour.r / 255, (float)m.colour.g / 255, (float)m.colour.b / 255};
    const Material was = m;

    ImGui::PushID((int)which);
    if (ImGui::ColorEdit3("##colour", rgb, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueWheel)) {
        m.colour = {std::round(rgb[0] * 255.0), std::round(rgb[1] * 255.0), std::round(rgb[2] * 255.0)};
    }
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(m.name.c_str());
    ImGui::SameLine(100);
    ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - 6);

    const auto is_like = [&](const Finish &s) {
        return m.ambient == s.ambient && m.diffuse == s.diffuse && m.shine == s.shine && m.sharpness == s.sharpness;
    };
    const auto now = std::ranges::find_if(FINISHES, is_like);

    if (ImGui::BeginCombo("##surface", now == std::end(FINISHES) ? "its own" : now->name)) {
        for (const Finish &s : FINISHES) {
            if (ImGui::Selectable(s.name, is_like(s))) {
                m = {m.name, m.colour, s.ambient, s.diffuse, s.shine, s.sharpness};
            }
        }
        ImGui::EndCombo();
    }
    help("What it is made of: how it takes the light");
    ImGui::SameLine(0, 6);
    if (ImGui::Button("...", ImVec2(ImGui::GetFrameHeight(), 0))) {
        ImGui::OpenPopup("light");
    }
    help("How it takes the light, by numbers");
    if (ImGui::BeginPopup("light")) {
        const auto slider = [](const char *name, double &value, float least, float most, const char *tip) {
            float v = (float)value;

            ImGui::SetNextItemWidth(130);
            if (ImGui::SliderFloat(name, &v, least, most, "%.0f")) {
                value = std::round(v);
            }
            help(tip);
        };

        slider("in shade", m.ambient, 0, 100, "How bright it is where no light falls");
        slider("in light", m.diffuse, 0, 120, "How much brighter it is where light falls");
        slider("shine", m.shine, 0, 150, "The bright spot where it faces the light");
        slider("shine's edge", m.sharpness, 1, 60, "Low: a wide soft shine. High: a small hard one");
        ImGui::EndPopup();
    }
    ImGui::PopID();
    if (!(m == was)) {
        document.set_material(which, m);
    }
}

void Window::look_panel()
{
    ImGui::SeparatorText("Colours");
    for (size_t i = 0; i < document.figure().materials.size(); i++) {
        material(i);
    }
    ImGui::Dummy(ImVec2(0, 14));
    ImGui::SeparatorText("Compare with");
    if (compared) {
        const Textures::Loaded t = textures.file(first_picture(graphics, compared, 0));

        if (picture_button("##compared", t.id, ImVec2(96, 124), false, {0.12f, 0}, {0.88f, 1})) {
            open_next = "Compare with";
        }
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::Text("character %d", compared);
        if (ImGui::Button("Another...")) {
            open_next = "Compare with";
        }
        if (ImGui::Button("Nobody")) {
            compare_with(0, problem);
        }
        ImGui::EndGroup();
    } else if (ImGui::Button("A character of the game...")) {
        open_next = "Compare with";
    }
}

/* the floor all over the stage, a tile's middle at `centre` */
void Window::ground(ImVec2 centre, float zoom)
{
    const std::vector<int> &tiles = floors()[(size_t)floor].pictures;
    ImDrawList *d = ImGui::GetWindowDrawList();
    const ImVec2 a = d->GetClipRectMin(), b = d->GetClipRectMax();
    const int reach = tiles.empty() ? -1 : 2 + (int)(std::max(b.x - a.x, 2 * (b.y - a.y)) / (32 * zoom));

    for (int x = -reach; x <= reach; x++) {
        for (int y = -reach; y <= reach; y++) {
            const ImVec2 at(centre.x + ((float)(16 * (x + y)) - 16) * zoom,
                            centre.y + ((float)(8 * (x - y)) - 24) * zoom);
            const ImVec2 end(at.x + 32 * zoom, at.y + 32 * zoom);

            if (end.x < a.x || at.x > b.x || end.y < a.y || at.y > b.y) {
                continue;
            }
            const auto pick = (size_t)((unsigned)(x * 7 + y * 13 + 1000) % tiles.size());

            d->AddImage(textures.file(first_picture(graphics, tiles[pick], 0)).id, at, end);
        }
    }
}

void Window::person(const char *place, const Picture &picture, ImVec2 centre, float zoom, const char *name)
{
    ImDrawList *d = ImGui::GetWindowDrawList();
    const ImVec2 at(centre.x - FOOT_X * zoom, centre.y - FOOT_Y * zoom);

    d->AddImage(textures.in_place(place, picture), at, ImVec2(at.x + PICTURE_SIZE * zoom, at.y + PICTURE_SIZE * zoom));
    if (name) {
        const ImVec2 size = ImGui::CalcTextSize(name);
        const ImVec2 text(centre.x - size.x / 2, centre.y + 9 * zoom);

        d->AddRectFilled(ImVec2(text.x - 6, text.y - 3), ImVec2(text.x + size.x + 6, text.y + size.y + 3),
                         IM_COL32(0, 0, 0, 170), 4);
        d->AddText(text, IM_COL32_WHITE, name);
    }
}

void Window::motions()
{
    for (int i = 0; i < STAGE_MOTION_COUNT; i++) {
        const bool chosen = stage.motion == i;

        if (i > 0) {
            ImGui::SameLine(0, 4);
        }
        if (chosen) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        }
        if (ImGui::Button(STAGE_MOTIONS[i])) {
            stage.motion = i;
        }
        if (chosen) {
            ImGui::PopStyleColor();
        }
    }
    if (ImGui::Button(stage.playing ? "Pause" : "Play", ImVec2(60, 0))) {
        stage.playing = !stage.playing;
    }
    help("Space");
    ImGui::SameLine();
    if (ImGui::ArrowButton("##back", ImGuiDir_Left)) {
        stage.step(-1);
    }
    help("One picture back (left arrow)");
    ImGui::SameLine(0, 2);
    if (ImGui::ArrowButton("##on", ImGuiDir_Right)) {
        stage.step(1);
    }
    help("One picture on (right arrow)");
    ImGui::SameLine();

    float speed = (float)(stage.speed * 100);

    ImGui::SetNextItemWidth(140);
    if (ImGui::SliderFloat("##speed", &speed, 10, 200, "speed %.0f%%")) {
        stage.speed = speed / 100;
    }
}

/* the same motion seen from every side; a click shows that one large */
void Window::ways()
{
    const float room = ImGui::GetContentRegionAvail().x / (float)std::size(STAGE_FACINGS) - 6;
    const float zoom = room >= 88 ? 2 : 1;
    const ImVec2 size(44 * zoom, 62 * zoom);
    bool first = true;

    for (const int way : STAGE_FACINGS) {
        if (!has_facing(stage.motion, way)) {
            continue;
        }
        if (!first) {
            ImGui::SameLine(0, 6);
        }
        first = false;
        const std::string place = "way " + std::to_string(way);

        if (picture_button(place.c_str(), textures.in_place(place, pictures.at(stage.picture(way))), size,
                           motion_pictures(stage.motion, stage.facing) == motion_pictures(stage.motion, way),
                           {10 / 64.f, 2 / 64.f}, {54 / 64.f, 1})) {
            stage.facing = way;
        }
    }
}

void Window::middle()
{
    std::vector<int> shown;
    const float below = 2 * ImGui::GetFrameHeightWithSpacing() + 124 + 12;

    for (const int way : STAGE_FACINGS) {
        if (has_facing(stage.motion, way)) {
            shown.push_back(stage.picture(way));
        }
    }
    shown.push_back(stage.picture());
    pictures.follow(document);
    pictures.want(shown);

    if (ImGui::BeginChild("stage", ImVec2(0, -below))) {
        const ImVec2 at = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
        const int offset = stage.picture();
        const auto other = original.find(offset);
        const bool two = other != original.end();
        const float zoom = std::max(1.f, std::floor(std::min(size.y / 78, size.x / (two ? 104.f : 64.f))));
        const float apart = two ? 24 * zoom : 0;
        const ImVec2 centre(std::floor(at.x + size.x / 2), std::floor(at.y + (size.y + 46 * zoom) / 2));

        ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), STAGE_BACK);
        ground(ImVec2(centre.x - apart, centre.y), zoom);
        if (two) {
            person("original", other->second, ImVec2(centre.x + apart, centre.y), zoom, "the game's");
        }
        person("large", pictures.at(offset), ImVec2(centre.x - apart, centre.y), zoom,
               two ? document.figure().name.c_str() : nullptr);
        /* as large as in the game */
        const ImVec2 corner(at.x + size.x - 78, at.y + 10);

        ImGui::GetWindowDrawList()->AddRectFilled(corner, ImVec2(corner.x + 68, corner.y + 84), IM_COL32(0, 0, 0, 150),
                                                  4);
        person("small", pictures.at(offset), ImVec2(corner.x + 34, corner.y + 59), 1, nullptr);
        ImGui::GetWindowDrawList()->AddText(ImVec2(corner.x + 3, corner.y + 68), IM_COL32(200, 200, 210, 255),
                                            "game size");
        if (std::ranges::any_of(shown, [this](int p) { return touches_edge(pictures.at(p)); })) {
            const char *const words = "Cut off: too large for the game's pictures";
            const ImVec2 from(at.x + 10, at.y + 10), room = ImGui::CalcTextSize(words);

            ImGui::GetWindowDrawList()->AddRectFilled(from, ImVec2(from.x + room.x + 12, from.y + room.y + 8),
                                                      IM_COL32(0, 0, 0, 190), 4);
            ImGui::GetWindowDrawList()->AddText(ImVec2(from.x + 6, from.y + 4), ImGui::GetColorU32(BAD), words);
        }
    }
    ImGui::EndChild();
    motions();
    ways();
}

/* the characters in the folder, to open one */
void Window::choose_character()
{
    int in_row = 0;

    for (const auto &[path, picture] : characters) {
        const std::string name = fs::path(path).stem().string();

        ImGui::BeginGroup();
        if (picture_button(path.c_str(), textures.in_place(path, picture), ImVec2(96, 128), path == document.path(),
                           {8 / 64.f, 0}, {56 / 64.f, 1})) {
            wanted = path;
            ImGui::CloseCurrentPopup();
            lose(Ask::Open);
        }
        ImGui::TextUnformatted(name.c_str());
        ImGui::EndGroup();
        if (++in_row % 5) {
            ImGui::SameLine();
        }
    }
    ImGui::NewLine();
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
}

void Window::choose_original()
{
    int in_row = 0;

    if (ImGui::BeginChild("all", ImVec2(8 * 78, 460))) {
        for (int first = 2000; first < 65000; first += 1024) {
            const Textures::Loaded t = textures.file(first_picture(graphics, first, 0));

            if (!t.id) {
                continue;
            }
            if (in_row++ % 8) {
                ImGui::SameLine();
            }
            if (picture_button(std::to_string(first).c_str(), t.id, ImVec2(70, 96), first == compared, {0.12f, 0},
                               {0.88f, 1})) {
                problem.clear();
                compare_with(first, problem);
                ImGui::CloseCurrentPopup();
            }
        }
    }
    ImGui::EndChild();
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
}

void Window::popups()
{
    if (!open_next.empty()) {
        if (open_next == "Open a character") {
            characters.clear();
            std::error_code ec;

            for (const auto &f : fs::directory_iterator(figures, ec)) {
                Figure figure;
                PoseSet poses;
                std::string err;

                if (f.path().extension() == ".toml" && load_figure(f.path().string(), figure, poses, err)) {
                    characters.push_back({f.path().string(), draw_figure(figure, poses.stand, facing_yaw(DX_UP))});
                }
            }
            std::ranges::sort(characters, {}, [](const auto &c) { return c.first; });
        }
        ImGui::OpenPopup(open_next.c_str());
        open_next.clear();
    }
    const ImVec2 middle(ImGui::GetIO().DisplaySize.x / 2, ImGui::GetIO().DisplaySize.y / 2);
    const auto popup = [&](const char *name, auto contents) {
        ImGui::SetNextWindowPos(middle, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal(name, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
            contents();
            ImGui::EndPopup();
        }
    };

    popup("Open a character", [&] { choose_character(); });
    popup("Compare with", [&] { choose_original(); });
    popup("New character", [&] {
        char text[64];

        snprintf(text, sizeof(text), "%s", new_name.c_str());
        ImGui::TextUnformatted("It begins as this one looks now and gets a file of its own.");
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(260);
        const bool enter = ImGui::InputText("name", text, sizeof(text), ImGuiInputTextFlags_EnterReturnsTrue);

        new_name = text;
        if (!problem.empty()) {
            ImGui::TextColored(BAD, "%s", problem.c_str());
        }
        if (ImGui::Button("Make it") || enter) {
            problem.clear();
            if (document.save_as(new_name, problem)) {
                new_name.clear();
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            problem.clear();
            ImGui::CloseCurrentPopup();
        }
    });
    popup("Not saved yet", [&] {
        const auto go_on = [&] {
            ImGui::CloseCurrentPopup();
            if (ask == Ask::Quit) {
                running = false;
            } else {
                open(wanted, problem);
            }
        };

        ImGui::Text("%s has changes that are not saved.", document.figure().name.c_str());
        if (ImGui::Button("Save")) {
            save();
            if (problem.empty()) {
                go_on();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Throw them away")) {
            go_on();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
    });
}

void Window::frame(double seconds)
{
    stage.pass(seconds);
    menus();
    keys();

    const float top = ImGui::GetFrameHeight();
    const ImVec2 all(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y - top);

    if (document.is_open()) {
        panel("shape", ImVec2(0, top), ImVec2(LEFT, all.y), [&] { shape_panel(); });
        panel("look", ImVec2(all.x - RIGHT, top), ImVec2(RIGHT, all.y), [&] { look_panel(); });
        panel("middle", ImVec2(LEFT, top), ImVec2(all.x - LEFT - RIGHT, all.y), [&] { middle(); });
    }
    popups();
    if (!ImGui::IsAnyItemActive()) {
        document.settle();
    }
}
