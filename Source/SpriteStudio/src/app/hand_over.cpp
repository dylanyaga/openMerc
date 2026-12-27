/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/hand_over.h"

#include <filesystem>

#include "app/widgets.h"

namespace fs = std::filesystem;

namespace {

/* the figure's name in the list of art */
std::string figure_of(const Document &document)
{
    return fs::path(document.path()).stem().string();
}

} // namespace

HandOver::HandOver(SDL_Renderer *r, std::string graphics_folder) : renderer(r), graphics(std::move(graphics_folder))
{}

void HandOver::begin(const Document &document, CastAs cast)
{
    as = cast;
    problem.clear();
    done = false;
    set.draw(document, as);
}

void HandOver::begin_game(const Document &document, CastAs cast)
{
    begin(document, cast);
    find_in_game(graphics, figure_of(document), as, place, problem);
}

void HandOver::begin_folder(const Document &document)
{
    begin(document, CastAs::Character);
}

const PictureSet *HandOver::drawn()
{
    const PictureSet *pictures = set.ready();

    if (!pictures) {
        ImGui::TextDisabled("Drawing pictures...");
    } else {
        ImGui::TextDisabled("%d pictures are ready.", (int)pictures->size());
        if (!set.cut_off().empty()) {
            ImGui::TextUnformatted("Game pictures are 64 x 64 pixels. Anything outside the picture is cut off:");
            ImGui::TextColored(BAD, "%s", set.cut_off().c_str());
            ImGui::TextUnformatted(
                    "A pixel or two is fine. If it is more, make the character smaller or the weapon shorter.");
        }
    }
    show_problem(problem);
    return pictures;
}

void HandOver::close_button(const char *name)
{
    if (ImGui::Button(name)) {
        ImGui::CloseCurrentPopup();
    }
}

void HandOver::what_will_happen(const std::string &name) const
{
    const bool character = as == CastAs::Character;

    if (place.first) {
        ImGui::Text("%s is already in the game. Its pictures will be replaced,\n"
                    "and every %s that uses them will change.",
                    name.c_str(), character ? "character" : "object");
    } else if (character) {
        ImGui::Text("%s will be added to the game as a character.\nThere is room for %d more.", name.c_str(),
                    place.places);
    } else {
        ImGui::Text("%s will be added to the game as an object with two pictures:\n"
                    "one for a wall to the north and one for a wall to the east.",
                    name.c_str());
    }
}

void HandOver::what_now() const
{
    if (as == CastAs::Character) {
        ImGui::TextUnformatted("In Studio, choose this name as the look of a character.\n"
                               "Run \"make run\" in Source/Client to see it in the game.");
    } else {
        ImGui::TextUnformatted(
                "In Studio, find it among the objects on the Art page. \"Use it in a new item\" creates the item\n"
                "to put on the map: picture 0 is for a wall to the north, picture 1 for a wall to the east.\n"
                "Run \"make run\" in Source/Client to see it in the game.");
    }
}

bool HandOver::game(Document &document)
{
    const std::string name = place.first ? place.name : cast_name(document.figure(), as);

    if (done) {
        ImGui::TextColored(GOOD, "%s is in the game.", name.c_str());
        what_now();
        close_button("OK");
        return false;
    }
    what_will_happen(name);
    if (document.dirty()) {
        ImGui::TextUnformatted("Your unsaved changes will be saved too.");
    }
    const PictureSet *pictures = drawn();
    bool put = false;

    ImGui::BeginDisabled(!pictures || (!place.first && !place.places));
    if (ImGui::Button(place.first ? "Update" : "Export")) {
        problem.clear();
        put = done = (!document.dirty() || document.save(problem)) &&
                     put_in_game(*pictures, graphics, figure_of(document), as, name, place, problem);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    close_button("Cancel");
    return put;
}

void HandOver::folder(const Document &document)
{
    if (std::vector<std::string> chosen; dialog.chosen(chosen)) { /* they are many: they get a folder of their own */
        into = (fs::path(chosen[0]) / figure_of(document)).string();
    }
    if (done) {
        ImGui::TextColored(GOOD, "The pictures were saved in");
        ImGui::TextUnformatted(into.c_str());
        close_button("OK");
        return;
    }
    ImGui::TextUnformatted("Saves each picture of the character as a file, to edit, to share,\n"
                           "or to import into Studio with \"Add new art\".");
    text_box("##folder", nullptr, into, 420, 1024);
    ImGui::SameLine();
    if (ImGui::Button("Browse...")) {
        dialog.folder(SDL_GetRenderWindow(renderer));
    }
    const PictureSet *pictures = drawn();
    std::error_code ec;
    const bool replaces = !into.empty() && fs::exists(fs::path(into) / "000.png", ec);

    if (replaces) {
        ImGui::TextColored(BAD, "This folder already contains character pictures.");
    }
    ImGui::BeginDisabled(!pictures || into.empty());
    if (ImGui::Button(replaces ? "Replace" : "Export")) {
        problem.clear();
        done = save_set(*pictures, into, replaces, problem);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    close_button("Cancel");
}
