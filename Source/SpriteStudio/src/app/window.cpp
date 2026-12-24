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

#include "app/colours.h"
#include "figure/figure_text.h"
#include "figure/worn.h"
#include "fit/compare.h"

namespace fs = std::filesystem;

/* what a small picture shows of him */
enum class Cut {
    All,
    Head,
    Trunk
};

/* places something is worn at, as a panel shows them */
struct PlaceRow {
    Place place;
    const char *name;
    bool bare;  /* there may be nothing */
    int facing; /* where it is seen best from */
    Cut cut;
};

namespace {

constexpr float LEFT = 290, RIGHT = 290; /* the panels' widths */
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
constexpr Finish FINISHES[] = {
        {"Skin", 29, 86, 17, 9},          {"Cloth", 34, 62, 4, 6},   {"Leather", 32, 52, 12, 14},
        {"Shiny leather", 8, 7, 108, 22}, {"Metal", 12, 65, 61, 12}, {"Bright metal", 25, 70, 40, 10},
        {"Wood", 22, 62, 14, 6},          {"Hair", 52, 36, 10, 9},   {"Fur", 26, 70, 10, 7}};

void finish(Material &m, const Finish &f)
{
    m = {m.name, m.colour, f.ambient, f.diffuse, f.shine, f.sharpness};
}

ImVec4 shown(const Colour &c)
{
    return {(float)c.r / 255, (float)c.g / 255, (float)c.b / 255, 1};
}

/* ready colours, a row for each kind of thing */
struct Paint {
    const char *name;
    Colour colour;
};
struct Paints {
    const char *kind;
    const char *finish; /* the surface that goes with them, or nullptr: it stays as it is */
    std::vector<Paint> colours;
};
const std::vector<Paints> &paints()
{
    static const std::vector<Paints> all = {{"Skin",
                                             "Skin",
                                             {{"pale skin", {236, 196, 176}},
                                              {"light skin", {213, 157, 136}},
                                              {"tanned skin", {188, 128, 96}},
                                              {"brown skin", {146, 94, 66}},
                                              {"dark skin", {96, 60, 44}},
                                              {"green skin", {112, 148, 76}},
                                              {"grey skin", {150, 156, 148}},
                                              {"blue skin", {112, 142, 186}}}},
                                            {"Hair",
                                             "Hair",
                                             {{"black hair", {44, 38, 40}},
                                              {"dark brown hair", {84, 54, 36}},
                                              {"brown hair", {128, 80, 46}},
                                              {"red hair", {158, 54, 26}},
                                              {"ginger hair", {204, 98, 36}},
                                              {"blond hair", {226, 184, 92}},
                                              {"grey hair", {146, 146, 150}},
                                              {"white hair", {226, 226, 232}}}},
                                            {"Fur",
                                             "Fur",
                                             {{"brown fur", {166, 136, 100}},
                                              {"dark fur", {104, 78, 58}},
                                              {"black fur", {58, 52, 54}},
                                              {"grey fur", {150, 148, 146}},
                                              {"red fur", {176, 98, 52}},
                                              {"white fur", {228, 226, 220}}}},
                                            {"Cloth",
                                             nullptr,
                                             {{"white", {224, 220, 210}},
                                              {"black", {52, 50, 56}},
                                              {"red", {176, 38, 40}},
                                              {"orange", {222, 116, 40}},
                                              {"yellow", {220, 190, 70}},
                                              {"green", {58, 124, 62}},
                                              {"blue", {54, 84, 170}},
                                              {"purple", {110, 60, 150}},
                                              {"brown", {116, 78, 48}}}},
                                            {"Metal",
                                             "Metal",
                                             {{"steel", {150, 154, 170}},
                                              {"dark iron", {92, 94, 106}},
                                              {"bronze", {170, 116, 66}},
                                              {"gold", {222, 178, 70}}}}};
    return all;
}

constexpr PlaceRow CLOTHES[] = {
        {Place::Weapon, "Weapon", true, DX_LEFTUP, Cut::All}, {Place::Hat, "Hat", true, DX_UP, Cut::Head},
        {Place::Hair, "Hair", true, DX_LEFTUP, Cut::Head},    {Place::Beard, "Beard", true, DX_UP, Cut::Head},
        {Place::Top, "Top", false, DX_UP, Cut::All},          {Place::Shoulders, "Shoulders", true, DX_UP, Cut::All},
        {Place::Arms, "Arms", true, DX_UP, Cut::All},         {Place::Legs, "Legs", true, DX_UP, Cut::All},
        {Place::Feet, "Feet", true, DX_UP, Cut::All},         {Place::Back, "Cloak", true, DX_DOWN, Cut::All},
};
constexpr PlaceRow LIMBS[] = {
        {Place::Head, "Head", true, DX_LEFTUP, Cut::Head},     {Place::Trunk, "Trunk", true, DX_UP, Cut::All},
        {Place::RightArm, "Right arm", true, DX_UP, Cut::All}, {Place::LeftArm, "Left arm", true, DX_UP, Cut::All},
        {Place::RightLeg, "Right leg", true, DX_UP, Cut::All}, {Place::LeftLeg, "Left leg", true, DX_UP, Cut::All},
};
constexpr PlaceRow EMBLEMS[] = {
        {Place::OnChest, "Chest", true, DX_RIGHTUP, Cut::Trunk},
        {Place::OnBack, "Back", true, DX_LEFTDOWN, Cut::Trunk},
        {Place::OnRightSleeve, "Right sleeve", true, DX_RIGHTDOWN, Cut::Trunk},
        {Place::OnLeftSleeve, "Left sleeve", true, DX_LEFTUP, Cut::Trunk},
};

std::pair<ImVec2, ImVec2> cut_out(const Picture &picture, Cut cut)
{
    int top = 0;

    if (cut == Cut::All) {
        return {ImVec2(5 / 64.f, 2 / 64.f), ImVec2(59 / 64.f, 1)};
    }
    const auto empty = [&picture](int y) {
        for (int x = 24; x < 40; x++) {
            if (picture.solid(x, y)) {
                return false;
            }
        }
        return true;
    };

    while (top < PICTURE_SIZE - 34 && empty(top)) {
        top++;
    }
    top = std::max(0, cut == Cut::Head ? top - 2 : top + 3);
    return {ImVec2(18 / 64.f, (float)top / 64), ImVec2(46 / 64.f, (float)(top + 32) / 64)};
}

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

/* a button that stays bright while it is the chosen one */
bool choice(const char *name, bool chosen, ImVec2 size = {0, 0})
{
    if (chosen) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    }
    const bool clicked = ImGui::Button(name, size);

    if (chosen) {
        ImGui::PopStyleColor();
    }
    return clicked;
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
        const Sharp sharp(d);

        d->AddImage(picture, a, b, uv0, uv1);
    }
    d->AddRect(a, b, chosen ? CHOSEN : ImGui::IsItemHovered() ? HOVERED : FRAME, 4, chosen ? 2.f : 1.f);
    return clicked;
}

/* one of many things to choose from, three in a row, with its name below */
bool tile(size_t i, const std::string &name, ImTextureID picture, ImVec2 uv0, ImVec2 uv1, bool chosen)
{
    constexpr float WIDE = 84, HIGH = 96;

    if (i % 3) {
        ImGui::SameLine(0, 6);
    }
    ImGui::BeginGroup();
    const float left = ImGui::GetCursorPosX(), top = ImGui::GetCursorPosY();
    const bool clicked = picture_button(name.c_str(), picture, ImVec2(WIDE, HIGH), chosen, uv0, uv1);

    ImGui::PushTextWrapPos(left + WIDE);
    ImGui::TextWrapped("%s", name.c_str());
    ImGui::PopTextWrapPos();
    ImGui::SetCursorPos(ImVec2(left, top + HIGH + 2 * ImGui::GetTextLineHeight() + 6));
    ImGui::Dummy(ImVec2(WIDE, 1));
    ImGui::EndGroup();
    return clicked;
}

} // namespace

Window::Window(SDL_Renderer *renderer, std::string figures_folder, std::string graphics_folder)
    : figures(std::move(figures_folder)), graphics(std::move(graphics_folder)), textures(renderer),
      hand_over(renderer, graphics)
{
    wardrobe.load(figures, problem);
}

bool Window::open(const std::string &path, std::string &err)
{
    if (!document.open(path, err)) {
        return false;
    }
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
        problem.clear();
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
        if (ImGui::MenuItem("Put in the game...", "Ctrl+E", false, document.is_open())) {
            open_next = "Put in the game";
        }
        if (ImGui::MenuItem("Save pictures to a folder...", nullptr, false, document.is_open())) {
            open_next = "Save pictures to a folder";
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
        } else if (ImGui::IsKeyPressed(ImGuiKey_E, false) && document.is_open()) {
            open_next = "Put in the game";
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

void Window::left_panel()
{
    static constexpr struct {
        Tab tab;
        const char *name;
    } TABS[] = {{Tab::Shape, "Shape"},
                {Tab::Limbs, "Limbs"},
                {Tab::Clothes, "Clothes"},
                {Tab::Emblems, "Emblems"},
                {Tab::Presets, "Presets"}};
    constexpr float GAP = 3;
    float room = ImGui::GetContentRegionAvail().x + GAP; /* what the words leave of it */

    for (const auto &t : TABS) {
        room -= ImGui::CalcTextSize(t.name).x + GAP;
    }
    for (const auto &t : TABS) {
        if (t.tab != Tab::Shape) {
            ImGui::SameLine(0, GAP);
        }
        if (choice(t.name, tab == t.tab,
                   ImVec2(std::floor(ImGui::CalcTextSize(t.name).x + room / std::size(TABS)), 26))) {
            tab = t.tab;
        }
    }
    ImGui::Spacing();
    if (tab == Tab::Shape) {
        shape_panel();
    } else if (tab == Tab::Clothes) {
        things_panel(CLOTHES, chosen_clothes);
    } else if (tab == Tab::Limbs) {
        ImGui::TextWrapped("Flesh, rotten flesh or bare bones, limb by limb. Clothes go over all of them.");
        ImGui::Spacing();
        things_panel(LIMBS, chosen_limb);
    } else if (tab == Tab::Emblems) {
        ImGui::TextWrapped("Small pictures on what he wears, or on his skin. Their colours are on the right.");
        ImGui::Spacing();
        things_panel(EMBLEMS, chosen_emblem);
    } else {
        presets_panel();
    }
}

/* what he has, place by place, and below it what there is for the chosen place */
void Window::things_panel(std::span<const PlaceRow> rows, Place &chosen_place)
{
    const PlaceRow *row = &*std::ranges::find(rows, chosen_place, &PlaceRow::place);
    const char *const nothing = is_limb(chosen_place) ? "Flesh" : "Nothing";

    for (const PlaceRow &r : rows) {
        const Worn *now = worn_at(document.figure(), r.place);

        if (ImGui::Selectable(r.name, r.place == chosen_place)) {
            chosen_place = r.place;
            row = &r;
        }
        ImGui::SameLine(100);
        if (now) {
            ImGui::TextUnformatted(now->name.c_str());
        } else {
            ImGui::TextDisabled("%s", is_limb(r.place) ? "flesh" : "nothing");
        }
    }
    ImGui::Spacing();
    ImGui::SeparatorText(row->name);
    if (is_emblem(chosen_place)) {
        emblem_sliders(chosen_place);
    } else {
        torn_slider(chosen_place);
    }

    static const Figure NOTHING;
    std::vector<const Figure *> all = wardrobe.pieces(chosen_place);

    if (row->bare) {
        all.insert(all.begin(), &NOTHING);
    }
    fittings.show(row->name, document, row->facing, all.size(),
                  [&](size_t i, Figure &figure) { put_on(figure, *all[i], chosen_place); });

    const Worn *worn = worn_at(document.figure(), chosen_place);
    const std::string now = worn ? worn->name : "";
    const Figure *chosen = nullptr;

    for (size_t i = 0; i < all.size(); i++) {
        const auto [from, to] = cut_out(fittings.at(i), row->cut);
        const std::string &name = all[i]->name;

        if (tile(i, name.empty() ? nothing : name, textures.in_place("tile " + std::to_string(i), fittings.at(i)), from,
                 to, name == now)) {
            chosen = all[i];
        }
    }
    if (chosen) {
        document.wear(*chosen, chosen_place);
    }
}

/* how torn the thing at this place is, if it can be */
void Window::torn_slider(Place place)
{
    const Worn *worn = worn_at(document.figure(), place);

    if (!worn || place == Place::Weapon || (is_limb(place) && worn->covers.empty())) {
        return;
    }
    auto torn = (float)worn->torn;

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("torn");
    ImGui::SameLine(100);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##torn", &torn, 0, 100, "%.0f%%", ImGuiSliderFlags_NoInput)) {
        document.tear(place, std::round(torn));
    }
    help("Holes, and a ragged edge where it ends");
    ImGui::Spacing();
}

/* how large the emblem at this place is, and where it lies */
void Window::emblem_sliders(Place place)
{
    static constexpr struct {
        const char *name;
        double Drawing::*value;
        float least, most;
    } SLIDERS[] = {{"size", &Drawing::wide, 2, 24}, {"up", &Drawing::up, -12, 12}, {"aside", &Drawing::aside, -8, 8}};
    const Worn *worn = worn_at(document.figure(), place);

    if (!worn) {
        return;
    }
    Drawing drawing = worn->drawing;
    bool moved = false;

    for (const auto &s : SLIDERS) {
        auto value = (float)(drawing.*s.value);

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(s.name);
        ImGui::SameLine(100);
        ImGui::SetNextItemWidth(-1);
        if (ImGui::SliderFloat((std::string("##") + s.name).c_str(), &value, s.least, s.most, "%.1f",
                               ImGuiSliderFlags_NoInput)) {
            drawing.*s.value = std::round(value * 10) / 10;
            moved = true;
        }
    }
    if (moved) {
        document.move_emblem(place, drawing);
    }
    ImGui::Spacing();
}

/* whole looks, seen on him */
void Window::presets_panel()
{
    const std::vector<Figure> &all = wardrobe.presets();
    const Figure *chosen = nullptr;

    ImGui::TextWrapped("A click puts on the whole look.");
    ImGui::Checkbox("body shape", &preset_parts.shape);
    help("The sliders of the preset");
    ImGui::SameLine();
    ImGui::Checkbox("clothes and colours", &preset_parts.clothes);
    ImGui::Checkbox("flesh and bones", &preset_parts.limbs);
    help("Whole flesh again, if the preset has no bare or rotten limbs. Off: he keeps his own");
    ImGui::Spacing();
    fittings.show("presets" + std::to_string(4 * preset_parts.limbs + 2 * preset_parts.shape + preset_parts.clothes),
                  document, DX_UP, all.size(), [&](size_t i, Figure &f) { take_look(f, all[i], preset_parts); });
    for (size_t i = 0; i < all.size(); i++) {
        const auto [from, to] = cut_out(fittings.at(i), Cut::All);

        if (tile(i, all[i].name, textures.in_place("tile " + std::to_string(i), fittings.at(i)), from, to, false)) {
            chosen = &all[i];
        }
    }
    if (chosen) {
        document.take(*chosen, preset_parts);
    }
    ImGui::NewLine();
    if (ImGui::Button("Save this look as a preset...")) {
        problem.clear();
        new_preset = document.figure().name;
        open_next = "New preset";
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

/* what a click on a colour shows: ready colours, a wheel for any other, and how it takes the light */
void Window::colour(Material &m)
{
    Colour &c = m.colour;

    ImGui::SeparatorText(m.name.c_str());
    for (const Paints &row : paints()) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", row.kind);
        ImGui::SameLine(50);
        for (const Paint &p : row.colours) {
            if (ImGui::ColorButton(p.name, shown(p.colour), ImGuiColorEditFlags_NoTooltip)) {
                c = p.colour;
                if (row.finish) {
                    finish(m, *std::ranges::find(FINISHES, std::string_view(row.finish), &Finish::name));
                }
            }
            help(p.name);
            ImGui::SameLine(0, 3);
        }
        ImGui::NewLine();
    }
    float rgb[3] = {(float)c.r / 255, (float)c.g / 255, (float)c.b / 255};

    ImGui::Spacing();
    if (ImGui::ColorPicker3("##any", rgb, ImGuiColorEditFlags_PickerHueWheel | ImGuiColorEditFlags_NoSidePreview)) {
        c = {std::round(rgb[0] * 255.0), std::round(rgb[1] * 255.0), std::round(rgb[2] * 255.0)};
    }
    surface(m);
}

void Window::surface(Material &m)
{
    const auto is_like = [&](const Finish &s) {
        return m.ambient == s.ambient && m.diffuse == s.diffuse && m.shine == s.shine && m.sharpness == s.sharpness;
    };
    const auto now = std::ranges::find_if(FINISHES, is_like);
    const auto slider = [](const char *name, double &value, float least, float most, const char *tip) {
        float v = (float)value;

        ImGui::SetNextItemWidth(130);
        if (ImGui::SliderFloat(name, &v, least, most, "%.0f")) {
            value = std::round(v);
        }
        help(tip);
    };

    ImGui::SeparatorText("How it shines");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("like");
    ImGui::SameLine(50);
    ImGui::SetNextItemWidth(130);
    if (ImGui::BeginCombo("##surface", now == std::end(FINISHES) ? "Custom" : now->name)) {
        for (const Finish &s : FINISHES) {
            if (ImGui::Selectable(s.name, is_like(s))) {
                finish(m, s);
            }
        }
        ImGui::EndCombo();
    }
    help("Leather, metal, hair...: what it looks like it is made of. The colour stays");
    if (ImGui::TreeNode("By hand")) {
        slider("in shade", m.ambient, 0, 100, "How bright it is where no light falls");
        slider("in light", m.diffuse, 0, 120, "How much brighter it is where light falls");
        slider("shine", m.shine, 0, 150, "The bright spot where it faces the light");
        slider("shine's edge", m.sharpness, 1, 60, "Low: a wide soft shine. High: a small hard one");
        ImGui::TreePop();
    }
}

/* a row for one colour: what it looks like, its name, and what has it */
void Window::material(size_t which, const std::vector<std::string> &on)
{
    Material m = document.figure().materials[which];
    const Material was = m;
    std::string all;

    for (const std::string &name : on) {
        all += (all.empty() ? "" : ", ") + name;
    }
    ImGui::PushID((int)which);

    const bool square = ImGui::ColorButton("##colour", shown(m.colour), ImGuiColorEditFlags_NoTooltip);

    ImGui::SameLine();

    const bool row = ImGui::Selectable(m.name.c_str(), ImGui::IsPopupOpen("colours"));

    help(("A click changes the colour of: " + all).c_str());
    ImGui::SameLine(128);
    if (ImGui::CalcTextSize(all.c_str()).x <= ImGui::GetContentRegionAvail().x) {
        ImGui::TextDisabled("%s", all.c_str());
    } else {
        ImGui::TextDisabled("%s +%zu", on[0].c_str(), on.size() - 1);
    }
    if (square || row) {
        ImGui::OpenPopup("colours");
    }
    if (ImGui::BeginPopup("colours")) {
        colour(m);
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
    const std::vector<std::vector<std::string>> on = seen_on(document.figure());

    for (size_t i = 0; i < on.size(); i++) {
        if (!on[i].empty()) {
            material(i, on[i]);
        }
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
    const Sharp sharp(d);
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

    {
        const Sharp sharp(d);

        d->AddImage(textures.in_place(place, picture), at,
                    ImVec2(at.x + PICTURE_SIZE * zoom, at.y + PICTURE_SIZE * zoom));
    }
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
        if (i > 0) {
            ImGui::SameLine(0, 4);
        }
        if (choice(STAGE_MOTIONS[i], stage.motion == i)) {
            stage.motion = i;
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
        int lost = 0;

        for (const int picture : shown) {
            lost = std::max(lost, pictures.at(picture).lost);
        }
        if (lost > 0) {
            const std::string text =
                    "Cut off at the edge: " + std::to_string(lost) + (lost == 1 ? " pixel" : " pixels");
            const char *const words = text.c_str();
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
        } else if (open_next == "Put in the game" || open_next == "Save pictures to a folder") {
            hand_over.begin(document);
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
    popup("New preset", [&] {
        char text[64];

        snprintf(text, sizeof(text), "%s", new_preset.c_str());
        ImGui::TextUnformatted("Clothes, colours and the shape of the body, for any character to put on.");
        if (ImGui::IsWindowAppearing()) {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(260);
        const bool enter = ImGui::InputText("name", text, sizeof(text), ImGuiInputTextFlags_EnterReturnsTrue);

        new_preset = text;
        const bool there = wardrobe.has_preset(new_preset);

        if (there) {
            ImGui::TextColored(BAD, "There is a preset of this name.");
        }
        if (!problem.empty()) {
            ImGui::TextColored(BAD, "%s", problem.c_str());
        }
        if (ImGui::Button(there ? "Replace it" : "Save it") || (enter && !there)) {
            problem.clear();
            if (wardrobe.save_preset(document.figure(), new_preset, problem)) {
                fittings = {};
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            problem.clear();
            ImGui::CloseCurrentPopup();
        }
    });
    popup("Put in the game", [&] { game_changed |= hand_over.game(document); });
    popup("Save pictures to a folder", [&] { hand_over.folder(document); });
    popup("Not saved yet", [&] {
        const auto go_on = [&] {
            ImGui::CloseCurrentPopup();
            if (ask == Ask::Quit) {
                running = false;
            } else {
                problem.clear();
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
    if (game_changed) { /* now, while no picture of theirs waits to be drawn */
        game_changed = false;
        textures.forget_files();
        if (compared == hand_over.first()) { /* the character beside ours is itself */
            compare_with(compared, problem);
        }
    }
    menus();
    keys();

    const float top = ImGui::GetFrameHeight();
    const ImVec2 all(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y - top);

    if (document.is_open()) {
        panel("shape", ImVec2(0, top), ImVec2(LEFT, all.y), [&] { left_panel(); });
        panel("look", ImVec2(all.x - RIGHT, top), ImVec2(RIGHT, all.y), [&] { look_panel(); });
        panel("middle", ImVec2(LEFT, top), ImVec2(all.x - LEFT - RIGHT, all.y), [&] { middle(); });
    }
    popups();
    if (!ImGui::IsAnyItemActive()) {
        document.settle();
    }
}
