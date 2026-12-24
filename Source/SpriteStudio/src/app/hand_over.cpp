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

#include "app/colours.h"
#include "imgui.h"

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

void HandOver::begin(const Document &document)
{
    problem.clear();
    done = false;
    find_in_game(graphics, figure_of(document), place, problem);
    set.draw(document);
}

const PictureSet *HandOver::drawn()
{
    const PictureSet *pictures = set.ready();

    if (!pictures) {
        ImGui::TextDisabled("Drawing all its pictures...");
    } else {
        ImGui::TextDisabled("%d pictures are ready.", (int)pictures->size());
        if (!set.cut_off().empty()) {
            ImGui::TextUnformatted("A picture of the game is 64 by 64 pixels. What reaches over its edge is lost:");
            ImGui::TextColored(BAD, "%s", set.cut_off().c_str());
            ImGui::TextUnformatted(
                    "A pixel or two does no harm. For more, make the character smaller or the weapon shorter.");
        }
    }
    if (!problem.empty()) {
        ImGui::TextColored(BAD, "%s", problem.c_str());
    }
    return pictures;
}

void HandOver::close_button(const char *name)
{
    if (ImGui::Button(name)) {
        ImGui::CloseCurrentPopup();
    }
}

bool HandOver::game(Document &document)
{
    const std::string name = place.first ? place.name : document.figure().name;

    if (done) {
        ImGui::TextColored(GOOD, "%s is in the game.", name.c_str());
        ImGui::TextUnformatted("In Studio, choose it as the look of a character: it is in the list by this name.\n"
                               "The client has it from its next start with \"make run\" in Source/Client.");
        close_button("OK");
        return false;
    }
    if (place.first) {
        ImGui::Text("%s is in the game already. It is drawn anew there,\n"
                    "and everyone in the game who looks like this changes too.",
                    name.c_str());
    } else {
        ImGui::Text("%s becomes one of the game's characters.\nThere is room for %d more.", name.c_str(), place.places);
    }
    if (document.dirty()) {
        ImGui::TextUnformatted("Your changes are saved as well.");
    }
    const PictureSet *pictures = drawn();
    bool put = false;

    ImGui::BeginDisabled(!pictures || (!place.first && !place.places));
    if (ImGui::Button(place.first ? "Update it" : "Put it in the game")) {
        problem.clear();
        put = done = (!document.dirty() || document.save(problem)) &&
                     put_in_game(*pictures, graphics, figure_of(document), name, place, problem);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    close_button("Cancel");
    return put;
}

void HandOver::folder(const Document &document)
{
    char text[1024];

    if (std::vector<std::string> chosen; dialog.chosen(chosen)) { /* they are many: they get a folder of their own */
        into = (fs::path(chosen[0]) / figure_of(document)).string();
    }
    if (done) {
        ImGui::TextColored(GOOD, "The pictures are in");
        ImGui::TextUnformatted(into.c_str());
        close_button("OK");
        return;
    }
    ImGui::TextUnformatted("All pictures of the character, each a file: to paint on them, to give them to someone,\n"
                           "or for \"Add new art\" in Studio.");
    snprintf(text, sizeof(text), "%s", into.c_str());
    ImGui::SetNextItemWidth(420);
    if (ImGui::InputText("##folder", text, sizeof(text))) {
        into = text;
    }
    ImGui::SameLine();
    if (ImGui::Button("Browse...")) {
        dialog.folder(SDL_GetRenderWindow(renderer));
    }
    const PictureSet *pictures = drawn();
    std::error_code ec;
    const bool there = !into.empty() && fs::exists(fs::path(into) / "000.png", ec);

    if (there) {
        ImGui::TextColored(BAD, "There are pictures of a character in this folder.");
    }
    ImGui::BeginDisabled(!pictures || into.empty());
    if (ImGui::Button(there ? "Replace them" : "Save them")) {
        problem.clear();
        done = save_set(*pictures, into, there, problem);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    close_button("Cancel");
}
