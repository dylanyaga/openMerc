/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/player_panel.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include "imgui.h"
#include "Common/content_text.h"
#include "Common/login_file.h"
#include "Common/player_fields.h"
#include "Common/ranks.h"
#include "app/colours.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "world/record_file.h"
#include "world/text_search.h"

namespace {

const PlayerRow *chosen(const PlayerUi &ui)
{
    for (const PlayerRow &r : ui.rows) {
        if (r.number == ui.selected) {
            return &r;
        }
    }
    return nullptr;
}

std::string day(long long seconds)
{
    const time_t t = (time_t)seconds;
    char buf[32] = "never";

    if (seconds > 0) {
        strftime(buf, sizeof(buf), "%Y-%m-%d", gmtime(&t));
    }
    return buf;
}

void ask_list(PlayerUi &ui, ServerTool &server)
{
    ui.listed = true;
    server.ask({"players"});
}

/* the record as the server told it: the form has every field that can be set, a zero one too */
void take_record(const MapData &map, PlayerUi &ui, const std::string &text)
{
    std::string err;

    ui.record.clear();
    if (!toml_parse(text, ui.record, err)) {
        ui.note = "the server's answer cannot be read: " + err;
        ui.note_bad = true;
        return;
    }
    ui.base.clear();
    for (const std::string &key : map.npc_schema.order) {
        if (is_player_field(key)) {
            const TomlValue *v = table_find(ui.record, key);

            ui.base.emplace_back(key, v ? *v : map.npc_schema.zero_for(key));
        }
    }
    ui.form = ui.base;
}

/* a text box for a setting; true when it was changed */
bool setting(const char *label, std::string &value, const char *help)
{
    char text[512];

    snprintf(text, sizeof(text), "%s", value.c_str());
    ImGui::InputText(label_above(label, 0, help), text, sizeof(text));
    value = text;
    return ImGui::IsItemDeactivatedAfterEdit();
}

void write_login_file(PlayerUi &ui, const std::string &path)
{
    const std::string file = login_file((uint32_t)ui.selected, (uint32_t)table_int(ui.record, "pass1"),
                                        (uint32_t)table_int(ui.record, "pass2"), table_string(ui.record, "name"),
                                        (uint32_t)table_int(ui.record, "temp"));
    std::ofstream out(path, std::ios::binary | std::ios::trunc);

    out.write(file.data(), (std::streamsize)file.size());
    out.close();
    ui.note_bad = !out;
    ui.note = (ui.note_bad ? "cannot write " : "saved the login file as ") + path;
}

} // namespace

std::vector<PlayerRow> player_rows(const std::string &text)
{
    std::vector<PlayerRow> out;
    std::istringstream lines(text);
    std::string line;

    while (std::getline(lines, line)) {
        std::istringstream parts(line);
        std::string number, experience, online, logout;
        PlayerRow r;

        if (std::getline(parts, number, '\t') && std::getline(parts, r.name, '\t') &&
            std::getline(parts, experience, '\t') && std::getline(parts, online, '\t') &&
            std::getline(parts, logout, '\t') && atoi(number.c_str()) > 0) {
            r.number = atoi(number.c_str());
            r.experience = atoll(experience.c_str());
            r.online = online == "1";
            r.last_logout = atoll(logout.c_str());
            out.push_back(r);
        }
    }
    return out;
}

std::string player_changes(const TomlTable &form, const TomlTable &base)
{
    std::string out;

    for (const auto &[key, value] : form) {
        const TomlValue *was = table_find(base, key);
        const std::string text = toml_value_text(value);

        if (!was || toml_value_text(*was) != text) {
            out += key + " = " + text + "\n"; /* a zero too: record_toml would leave it out */
        }
    }
    return out;
}

void choose_player(PlayerUi &ui, ServerTool &server, int number)
{
    ui.selected = number;
    ui.record.clear();
    ui.form.clear();
    ui.base.clear();
    server.ask({"player", std::to_string(number)});
}

void player_answers(const MapData &map, PlayerUi &ui, ServerTool &server)
{
    ServerAnswer a;

    if (!server.answered(a)) {
        return;
    }
    const std::string &command = a.asked[0];

    if (a.status != 0) {
        ui.note = a.text;
        ui.note_bad = true;
    } else if (command == "players") {
        ui.rows = player_rows(a.text);
        if (ui.rows.empty() && !a.text.empty()) { /* a server from before these commands says so and calls it done */
            ui.note = "the server that runs on this world does not know this (an older one? restart it): " + a.text;
            ui.note_bad = true;
        }
    } else if (command == "player") {
        if (a.asked[1] == std::to_string(ui.selected)) { /* else another was chosen meanwhile */
            take_record(map, ui, a.text);
        }
    } else { /* a change: said, and the record as it is now is asked for */
        ui.note = a.text;
        ui.note_bad = false;
        choose_player(ui, server, ui.selected);
        ask_list(ui, server);
    }
}

void player_list(PlayerUi &ui, ServerTool &server)
{
    if (!ui.listed && !server.program.empty()) {
        ask_list(ui, server);
    }
    if (ImGui::CollapsingHeader("Which server")) {
        bool changed = setting("merc-server", server.program,
                               "The server's program on this machine, or a command that leads to one on another: "
                               "ssh me@example.org /srv/merc/merc-server");

        changed |= setting("its world", server.world,
                           "The folder with world.db, as the machine names it that merc-server runs on.");
        if (changed) {
            ui = PlayerUi(); /* another server's players */
        }
        dim_text("A running server is asked; else its database is opened for each question.");
    }
    ImGui::BeginDisabled(server.busy());
    if (ImGui::Button("Read the list again")) {
        ui.note.clear();
        ask_list(ui, server);
    }
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##playerfilter", "filter by name or number", ui.filter, sizeof(ui.filter));

    const std::string want = lower_text(ui.filter);
    std::vector<const PlayerRow *> shown;

    for (const PlayerRow &r : ui.rows) {
        if (want.empty() || has_text(r.name, want) || std::to_string(r.number) == want) {
            shown.push_back(&r);
        }
    }
    std::stable_sort(shown.begin(), shown.end(), [](const PlayerRow *a, const PlayerRow *b) {
        return a->online != b->online ? a->online : lower_text(a->name) < lower_text(b->name);
    });
    ImGui::TextDisabled("%zu of %zu players%s", shown.size(), ui.rows.size(), server.busy() ? ", asking..." : "");
    if (!begin_list("##players", {{"Name", 0}, {"No.", 52}, {"Last seen", 78}}, true)) {
        return;
    }
    int ask_for = 0;
    ImGuiListClipper clip;

    clip.Begin((int)shown.size());
    while (clip.Step()) {
        for (int n = clip.DisplayStart; n < clip.DisplayEnd; n++) {
            const PlayerRow &r = *shown[(size_t)n];

            ImGui::PushID(r.number);
            if (list_row(r.name.c_str(), ui.selected == r.number)) {
                ask_for = r.number;
            }
            list_cell(std::to_string(r.number).c_str());
            ImGui::TableNextColumn();
            if (r.online) {
                ImGui::TextColored(GOOD, "online");
            } else {
                ImGui::TextUnformatted(day(r.last_logout).c_str());
            }
            ImGui::PopID();
        }
    }
    end_list();
    if (ask_for) {
        ui.note.clear();
        choose_player(ui, server, ask_for);
    }
}

void player_form(const MapData &map, PlayerUi &ui, ServerTool &server, const SpriteChoice &choice)
{
    if (!ui.selected) {
        ImGui::TextWrapped("Choose a player in the list.");
        return;
    }
    if (ui.form.empty()) {
        ImGui::TextDisabled(server.busy() ? "asking the server..." : "no answer");
        return;
    }
    ImGui::BeginChild("##playerform", ImVec2(std::min(ImGui::GetContentRegionAvail().x, 720.f), 0));
    if (player_fields(map, ui.form, ui.base, choice)) {
        server.ask({"player-set", std::to_string(ui.selected)}, player_changes(ui.form, ui.base));
    }
    ImGui::EndChild();
}

void player_details(PlayerUi &ui, ServerTool &server, SDL_Window *window)
{
    if (std::vector<std::string> path; ui.save_dialog.chosen(path)) {
        write_login_file(ui, path[0]);
    }
    if (!ui.note.empty()) {
        coloured_text(ui.note_bad ? BAD : GOOD, ui.note);
        ImGui::Separator();
    }
    const PlayerRow *who = chosen(ui);

    if (!who || ui.record.empty()) {
        dim_text("Players live in the server's world, not in the content files: a change goes straight to the server, "
                 "and undo and Save have nothing to do with it. The server writes down what was changed.");
        return;
    }
    const std::string name = table_string(ui.record, "name");

    ImGui::Text("%s", name.c_str());
    ImGui::TextDisabled("player %d, %s", who->number, who->online ? "online" : "offline");
    ImGui::Text("Rank: %s", rank_name[Ranks::rank_of((int)table_int(ui.record, "points_tot"))]);
    ImGui::Text("Experience: %lld", (long long)table_int(ui.record, "points_tot"));
    ImGui::Text("Last seen: %s", day(table_int(ui.record, "logout_date")).c_str());
    ImGui::Separator();
    if (ImGui::Button("Save the login file...")) {
        ui.save_dialog.save(window, name + ".moa");
    }
    dim_text("The file a client needs to play this character. Whoever has it can.");
    ImGui::Spacing();
    if (ImGui::Button("New login keys...")) {
        ImGui::OpenPopup("New login keys");
    }
    if (ImGui::BeginPopupModal("New login keys", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s can no longer log in with the file they have.\nThey need the new one from you.", name.c_str());
        if (ImGui::Button("Make new keys")) {
            server.ask({"reset-password", name});
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
