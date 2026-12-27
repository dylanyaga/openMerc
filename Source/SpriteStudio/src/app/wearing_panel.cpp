/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/wearing_panel.h"

#include <algorithm>
#include <cmath>

#include "Common/character_codes.h"
#include "app/widgets.h"

/* places something is worn at, as the panel shows them */
struct PlaceRow {
    Place place;
    const char *name;
    bool bare;  /* there may be nothing */
    int facing; /* where it is seen best from */
    Cut cut;
    BodyKind kind = BodyKind::Person; /* who has this place even if there is nothing for it */
};

namespace {

constexpr PlaceRow CLOTHES[] = {
        {Place::Weapon, "Weapon", true, DX_LEFTUP, Cut::All},
        {Place::Hat, "Hat", true, DX_UP, Cut::Head},
        {Place::Hair, "Hair", true, DX_LEFTUP, Cut::Head},
        {Place::Beard, "Beard", true, DX_UP, Cut::Head},
        {Place::Top, "Top", false, DX_UP, Cut::All},
        {Place::Over, "Tunic", true, DX_UP, Cut::All},
        {Place::Shoulders, "Shoulders", true, DX_UP, Cut::All},
        {Place::Arms, "Arms", true, DX_UP, Cut::All},
        {Place::Legs, "Legs", true, DX_UP, Cut::All},
        {Place::Feet, "Feet", true, DX_UP, Cut::All},
        {Place::Back, "Cloak", true, DX_DOWN, Cut::All},
        {Place::Tail, "Tail", true, DX_RIGHT, Cut::All, BodyKind::Lizard},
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
/* a spider's markings: a picture on its abdomen, and rings on its legs */
constexpr PlaceRow MARKINGS[] = {
        {Place::OnBack, "Abdomen", true, DX_UP, Cut::All, BodyKind::Spider},
        {Place::Legs, "Legs", true, DX_UP, Cut::All, BodyKind::Spider},
};

/* how torn the thing at this place is, if it can be */
void torn_slider(Document &document, Place place)
{
    const Worn *worn = worn_at(document.figure(), place);

    if (!worn || place == Place::Weapon || (is_limb(place) && worn->covers.empty())) {
        return;
    }
    auto torn = (float)worn->torn;

    label("Torn");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderFloat("##torn", &torn, 0, 100, "%.0f%%", ImGuiSliderFlags_NoInput)) {
        document.tear(place, std::round(torn));
    }
    help("Adds holes and a ragged edge");
    ImGui::Spacing();
}

/* how large the emblem at this place is, and where it lies */
void emblem_sliders(Document &document, Place place)
{
    static constexpr struct {
        const char *name;
        double Drawing::*value;
        float least, most;
    } SLIDERS[] = {{"Size", &Drawing::wide, 2, 24},
                   {"Vertical", &Drawing::up, -12, 12},
                   {"Horizontal", &Drawing::aside, -8, 8}};
    const Worn *worn = worn_at(document.figure(), place);

    if (!worn) {
        return;
    }
    Drawing drawing = worn->drawing;
    bool moved = false;

    for (const auto &s : SLIDERS) {
        auto value = (float)(drawing.*s.value);

        label(s.name);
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

} // namespace

/* the buttons that bring up the grid; true when one was clicked */
bool WearingPanel::emblem_buttons(const PlaceRow &row, const Document &document)
{
    const bool drawn = ImGui::Button("Draw your own...");
    bool changed = false;

    help("Draw a new emblem on a grid");
    if (worn_at(document.figure(), row.place)) {
        ImGui::SameLine();
        changed = ImGui::Button("Edit...");
        help("Edit this emblem on the grid");
    }
    if (drawn || changed) {
        draw_emblem.begin(document, row.place, row.facing, changed);
    }
    ImGui::Spacing();
    return drawn || changed;
}

/* what there is for this place, seen on him; a click puts it on */
void WearingPanel::pieces(const PlaceRow &row, Document &document, Textures &textures)
{
    const BodyKind kind = document.figure().kind;
    std::vector<const Figure *> all = wardrobe.pieces(row.place, kind);
    Figure bare;

    bare.kind = kind;
    if (row.bare) {
        all.insert(all.begin(), &bare);
    }
    fittings.show(row.name, document, row.facing, all.size(),
                  [&](size_t i, Figure &figure) { put_on(figure, *all[i], row.place); });

    const Worn *worn = worn_at(document.figure(), row.place);
    const std::string wearing = worn ? worn->name : "";
    const Figure *chosen = nullptr;

    for (size_t i = 0; i < all.size(); i++) {
        const std::string &name = all[i]->name;
        const char *const nothing = is_limb(row.place) ? "Flesh" : "None";

        if (tile(i, name.empty() ? nothing : name, textures.in_place("tile " + std::to_string(i), fittings.at(i)),
                 cut_out(fittings.at(i), row.cut), name == wearing)) {
            chosen = all[i];
        }
    }
    if (chosen) {
        document.wear(*chosen, row.place);
    }
}

/* what he has, place by place, and below it what there is for the chosen place; true: an emblem is to be drawn */
bool WearingPanel::things(std::span<const PlaceRow> rows, Place &chosen, Document &document, Textures &textures)
{
    const BodyKind kind = document.figure().kind;
    const auto has = [&](const PlaceRow &r) {
        return fits(r.kind, kind, r.place) || !wardrobe.pieces(r.place, kind).empty() ||
               worn_at(document.figure(), r.place);
    };
    const auto found = std::ranges::find(rows, chosen, &PlaceRow::place);
    /* somebody of another kind may have been opened */
    const PlaceRow *row = found == rows.end() || !has(*found) ? &rows.front() : &*found;

    for (const PlaceRow &r : rows) {
        if (!has(r)) {
            continue;
        }
        const Worn *const worn = worn_at(document.figure(), r.place);

        if (ImGui::Selectable(r.name, r.place == row->place)) {
            row = &r;
        }
        ImGui::SameLine(100);
        if (worn) {
            ImGui::TextUnformatted(worn->name.c_str());
        } else {
            ImGui::TextDisabled("%s", is_limb(r.place) ? "Flesh" : "None");
        }
    }
    chosen = row->place;
    ImGui::Spacing();
    ImGui::SeparatorText(row->name);
    bool draw = false;

    if (is_emblem(chosen)) {
        emblem_sliders(document, chosen);
        draw = emblem_buttons(*row, document);
    } else {
        torn_slider(document, chosen);
    }
    pieces(*row, document, textures);
    return draw;
}

void WearingPanel::clothes(Document &document, Textures &textures)
{
    things(CLOTHES, chosen_clothes, document, textures);
}

void WearingPanel::limbs(Document &document, Textures &textures)
{
    ImGui::TextWrapped("Choose flesh, rotten flesh or bare bones for each limb. Clothes go on top.");
    ImGui::Spacing();
    things(LIMBS, chosen_limb, document, textures);
}

bool WearingPanel::emblems(Document &document, Textures &textures)
{
    const bool spider = document.figure().kind == BodyKind::Spider;

    ImGui::TextWrapped(spider ? "Markings on the abdomen and the legs. Change their colours on the right."
                              : "Small pictures on the clothes or the skin. Change their colours on the right.");
    ImGui::Spacing();
    return things(spider ? std::span<const PlaceRow>(MARKINGS) : EMBLEMS, chosen_emblem, document, textures);
}

bool WearingPanel::presets(Document &document, Textures &textures)
{
    std::vector<const Figure *> all;
    const Figure *chosen = nullptr;

    for (const Figure &look : wardrobe.presets()) {
        if (look.kind == document.figure().kind) {
            all.push_back(&look);
        }
    }

    ImGui::TextWrapped("Click a preset to apply it.");
    ImGui::Checkbox("Body shape", &preset_parts.shape);
    help("Also applies the preset's Shape sliders");
    ImGui::SameLine();
    ImGui::Checkbox("Clothes and colours", &preset_parts.clothes);
    ImGui::Checkbox("Flesh and bones", &preset_parts.limbs);
    help("Also applies the preset's limbs (flesh, rotten flesh or bones).\n"
         "Off: keeps the character's own limbs.");
    ImGui::Spacing();
    fittings.show("presets" + std::to_string(4 * preset_parts.limbs + 2 * preset_parts.shape + preset_parts.clothes),
                  document, DX_UP, all.size(), [&](size_t i, Figure &f) { take_look(f, *all[i], preset_parts); });
    for (size_t i = 0; i < all.size(); i++) {
        if (tile(i, all[i]->name, textures.in_place("tile " + std::to_string(i), fittings.at(i)),
                 cut_out(fittings.at(i), Cut::All), false)) {
            chosen = all[i];
        }
    }
    if (chosen) {
        document.take(*chosen, preset_parts);
    }
    ImGui::NewLine();
    return ImGui::Button("Save as preset...");
}
