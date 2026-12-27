/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/name_dialog.h"

#include "app/widgets.h"

void NameDialog::begin(const std::string &first)
{
    name = first;
    problem.clear();
}

bool NameDialog::show(const Wording &wording, const std::function<bool(const std::string &)> &is_taken,
                      const std::function<bool(const std::string &, std::string &)> &save)
{
    const bool appears = ImGui::IsWindowAppearing();
    bool saved = false;

    ImGui::TextUnformatted(wording.about);
    if (appears) {
        ImGui::SetKeyboardFocusHere();
    }
    const Typed typed = text_box("Name", nullptr, name, 260);

    if (appears || typed != Typed::Nothing) {
        taken = is_taken(name);
    }
    if (taken) {
        ImGui::TextColored(BAD, "%s", wording.taken);
    }
    show_problem(problem);
    /* Enter is not enough to replace something */
    if (ImGui::Button(taken ? wording.replace : wording.save) || (typed == Typed::Entered && !taken)) {
        problem.clear();
        saved = save(name, problem);
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || saved) {
        ImGui::CloseCurrentPopup();
    }
    return saved;
}
