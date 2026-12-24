/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/knowledge_panel.h"

#include <algorithm>
#include "imgui.h"
#include "Common/knowledge_talk.h"
#include "app/colours.h"
#include "app/form_widgets.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/template_picker.h"
#include "world/text_search.h"

namespace {

constexpr double CHECK_AGAIN = 2;    /* seconds */
constexpr int LEVEL_MAX = 9999;      /* of an answer */
constexpr size_t WORDS_TEXT = 900;   /* a box of words */
constexpr size_t RIDDLE_TEXT = 2000; /* a riddle's lines */

struct Page {
    int number;
    const char *name, *file;
};
constexpr Page PAGES[] = {{KnowledgeUi::WORDS, "Words", "words"},
                          {KnowledgeUi::RIDDLES, "Riddles", "riddles"},
                          {KnowledgeUi::SWITCHES, "Switch notes", "switches"}};

/* the file of what is chosen; "" = the topic is gone */
std::string chosen_file(const Knowledge &k, int chosen)
{
    for (const Page &p : PAGES) {
        if (p.number == chosen) {
            return p.file;
        }
    }
    const KnowledgeTopic *topic = k.topic(chosen);

    return topic ? knowledge_topic_file(*topic) : "";
}

void check(const MapData &map, KnowledgeUi &ui)
{
    const double now = ImGui::GetTime();

    if (ui.checked_at >= 0 && now - ui.checked_at < CHECK_AGAIN && ui.checked_for == ui.chosen &&
        ui.checked == map.knowledge) {
        return;
    }
    ui.problems = knowledge_problems(map.knowledge, knowledge_names(map));
    ui.knowers.clear();
    if (ui.chosen > KNOWN_BY_ALL) {
        for (const PickEntry &e : char_entries(map)) {
            const Npc &n = map.npcs[(size_t)map.npc_index(e.number)];

            if (e.offered && table_int(n.table, "npc_know_area") == ui.chosen) {
                ui.knowers.push_back(e.number);
            }
        }
    }
    ui.checked = map.knowledge;
    ui.checked_for = ui.chosen;
    ui.checked_at = now;
}

/* a box of words separated by spaces */
bool words_box(const char *id, std::vector<std::string> &words, const char *hint)
{
    std::string text = join_words(words);
    const std::string before = text;
    const bool keep = text_box(id, text, WORDS_TEXT, hint);

    if (text != before) {
        words = split_words(lower_text(text));
    }
    return keep;
}

/* ---- the pages ---- */

bool answer_row(KnowledgeAnswer &a, const std::vector<PickEntry> &chars)
{
    std::string needed = needed_words(a), others = other_words(a);
    const std::string needed_before = needed, others_before = others;
    bool keep = false;

    box_cell();
    keep |= text_box("##needed", needed, WORDS_TEXT, "words");
    box_cell();
    keep |= text_box("##others", others, WORDS_TEXT, "words ? ! $");
    if (needed != needed_before || others != others_before) {
        set_words(a, needed, others);
    }
    box_cell();
    keep |= lines_box("##text", a.text, KNOWLEDGE_TEXT, 2);
    box_cell();
    keep |= number_box("##level", a.level, 0, LEVEL_MAX);
    box_cell();
    keep |= pick_template("##npc", chars, a.npc, "(any)");
    box_cell();
    int deed = 0;

    for (int i = 0; i < (int)std::size(KNOWLEDGE_DEEDS); i++) {
        if (a.deed == KNOWLEDGE_DEEDS[i].name) {
            deed = i + 1;
        }
    }
    if (choice("##does", deed, (int)std::size(KNOWLEDGE_DEEDS) + 1, [](int i) {
            return i ? std::string(KNOWLEDGE_DEEDS[i - 1].name) + ": " + KNOWLEDGE_DEEDS[i - 1].what
                     : std::string("says the text");
        })) {
        a.deed = deed ? KNOWLEDGE_DEEDS[deed - 1].name : "";
        keep = true;
    }
    return keep;
}

bool topic_form(KnowledgeTopic &topic, const MapData &map)
{
    const std::vector<PickEntry> chars = char_entries(map);
    bool keep = false;

    ImGui::SeparatorText(topic.number == KNOWN_BY_ALL ? "What every NPC can answer"
                                                      : ("Topic " + std::to_string(topic.number)).c_str());
    keep |= text_box(label_above("Name", 360, "For you: players never see it."), topic.name, 60, "what it is about");
    if (begin_list(
                "##answers",
                {{"Must be said", -2, "All of these words have to be in the sentence, or the answer hardly ever fits."},
                 {"May be said", -2,
                  "Words that make the answer fit better. ? and ! are the marks, $ is the NPC's own name."},
                 {"It says", -5, "%s is the name of who asks."},
                 {"Level", 44, "Only an NPC with at least this much \"Knows how much\" gives the answer."},
                 {"Only", -2, "Only this NPC, or this kind of NPC, gives the answer."},
                 {"Does", -2, "What the answer does besides the text, or in place of it."},
                 {"", 132}},
                false)) {
        for (size_t i = 0; i < topic.answers.size(); i++) {
            ImGui::PushID((int)i);
            ImGui::TableNextRow();
            keep |= answer_row(topic.answers[i], chars);
            ImGui::TableNextColumn();
            const bool moved = row_buttons(topic.answers, i);

            ImGui::PopID();
            if (moved) {
                keep = true;
                break;
            }
        }
        end_list();
    }
    if (ImGui::Button("Add an answer")) {
        topic.answers.push_back({.level = topic.answers.empty() ? 0 : topic.answers.back().level});
        keep = true;
    }
    return keep;
}

bool words_form(Knowledge &k)
{
    bool keep = false;

    ImGui::SeparatorText("Words that are not read");
    dim_text("An NPC goes over them as if they had not been said, so no answer may ask for one.");
    std::string ignored = join_words(k.ignored);
    const std::string before = ignored;

    keep |= lines_box("##ignored", ignored, WORDS_TEXT, 4);
    if (ignored != before) {
        k.ignored = split_words(lower_text(ignored));
    }
    ImGui::SeparatorText("Words that are read as another");
    dim_text("The answers use the first word only: the others count as if it had been said.");
    if (begin_list("##same", {{"Is read", -1}, {"For any of", -4}, {"", 132}}, false)) {
        for (size_t i = 0; i < k.same.size(); i++) {
            ImGui::PushID((int)i);
            ImGui::TableNextRow();
            box_cell();
            if (text_box("##meaning", k.same[i].meaning, KNOWLEDGE_WORD_LETTERS, "word")) {
                k.same[i].meaning = lower_text(k.same[i].meaning);
                keep = true;
            }
            box_cell();
            keep |= words_box("##words", k.same[i].words, "words");
            ImGui::TableNextColumn();
            const bool moved = row_buttons(k.same, i);

            ImGui::PopID();
            if (moved) {
                keep = true;
                break;
            }
        }
        end_list();
    }
    if (ImGui::Button("Add a word")) {
        k.same.emplace_back();
        keep = true;
    }
    return keep;
}

std::string riddler_name(const Knowledge &k, int n)
{
    const KnowledgeTopic *topic = k.topic(RIDDLER_FIRST + n);

    return std::to_string(RIDDLER_FIRST + n) + "  " + (topic ? topic->name : "Riddler " + std::to_string(n + 1));
}

bool riddles_form(Knowledge &k, KnowledgeUi &ui)
{
    bool keep = false;

    ImGui::SeparatorText("The riddles of the labyrinth's riddlers");
    choice(label_above("Riddler", 360, "The NPC whose topic has this number asks them."), ui.riddler, RIDDLER_COUNT,
           [&k](int n) { return riddler_name(k, n); });
    ImGui::PushID(ui.riddler);
    Riddler &r = k.riddlers[ui.riddler];

    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Who solves one is brought to");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(60);
    keep |= number_box("##x", r.x, 0, MAP_SIZE - 1);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(60);
    keep |= number_box("##y", r.y, 0, MAP_SIZE - 1);
    if (begin_list("##riddles", {{"The riddle, line by line", -3}, {"Any of these words is right", -2}, {"", 132}},
                   false)) {
        for (size_t i = 0; i < r.riddles.size(); i++) {
            Riddle &riddle = r.riddles[i];
            std::string text;

            for (size_t n = 0; n < riddle.lines.size(); n++) {
                text += (n ? "\n" : "") + riddle.lines[n];
            }
            const std::string before = text;

            ImGui::PushID((int)i);
            ImGui::TableNextRow();
            box_cell();
            keep |= lines_box("##lines", text, RIDDLE_TEXT, (float)std::clamp<size_t>(riddle.lines.size(), 2, 12));
            if (text != before) {
                riddle.lines.clear();
                for (size_t at = 0; at <= text.size();) {
                    const size_t end = std::min(text.find('\n', at), text.size());

                    riddle.lines.push_back(text.substr(at, end - at));
                    at = end + 1;
                }
            }
            box_cell();
            keep |= words_box("##solutions", riddle.solutions, "words");
            ImGui::TableNextColumn();
            const bool moved = row_buttons(r.riddles, i);

            ImGui::PopID();
            if (moved) {
                keep = true;
                break;
            }
        }
        end_list();
    }
    if (ImGui::Button("Add a riddle")) {
        r.riddles.push_back({{""}, {}});
        keep = true;
    }
    ImGui::PopID();
    return keep;
}

bool switches_form(Knowledge &k, KnowledgeUi &ui)
{
    bool keep = false;

    ImGui::SeparatorText("The notes on the labyrinth's switches");
    dim_text("Each switch of a row gets one of the row's notes: it has to be on when the note is true. A row needs at "
             "least " +
             std::to_string(SWITCHES_IN_ROW) + ".");
    choice(label_above("Row", 200), ui.row, SWITCH_ROWS, [](int n) { return "Row " + std::to_string(n + 1); });
    ImGui::PushID(ui.row);
    std::vector<SwitchNote> &notes = k.notes[ui.row];

    if (begin_list("##notes", {{"True", 40}, {"The note", -1}, {"", 132}}, false)) {
        for (size_t i = 0; i < notes.size(); i++) {
            ImGui::PushID((int)i);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            keep |= ImGui::Checkbox("##true", &notes[i].is_true);
            box_cell();
            keep |= text_box("##text", notes[i].text, SWITCH_NOTE_TEXT, "what it says");
            ImGui::TableNextColumn();
            const bool moved = row_buttons(notes, i);

            ImGui::PopID();
            if (moved) {
                keep = true;
                break;
            }
        }
        end_list();
    }
    if (ImGui::Button("Add a note")) {
        notes.emplace_back();
        keep = true;
    }
    ImGui::PopID();
    return keep;
}

/* ---- a sentence to try ---- */

void try_it(const MapData &map, KnowledgeUi &ui)
{
    const int at = ui.asked ? map.npc_index(ui.asked) : -1;
    const Npc *npc = at >= 0 && !map.npcs[(size_t)at].deleted ? &map.npcs[(size_t)at] : nullptr;
    const Knower who = npc ? Knower{ui.chosen, (int)table_int(npc->table, "npc_knowledge"), npc->number}
                           : Knower{std::max(ui.chosen, KNOWN_BY_ALL), LEVEL_MAX, -1};

    ImGui::SeparatorText("Try it");
    ImGui::InputTextWithHint(label_above(npc ? ("Say to " + npc->name).c_str() : "Say to an NPC who knows all of it"),
                             "Where is the bank?", ui.say, sizeof(ui.say));
    if (!ui.say[0]) {
        return;
    }
    const KnowledgeAnswer *a =
            best_answer(map.knowledge, who, read_sentence(map.knowledge, ui.say, npc ? npc->name : ""));

    if (!a) {
        dim_text("It knows nothing about that.");
        return;
    }
    if (!a->text.empty()) {
        coloured_text(GOOD, "\"" + a->text + "\"");
    }
    for (const KnowledgeDeed &d : KNOWLEDGE_DEEDS) {
        if (a->deed == d.name) {
            coloured_text(GOOD, std::string("(") + d.what + ")");
        }
    }
    dim_text("for: " + join_words(a->words));
}

} // namespace

std::string knowledge_list(Editor &ed, const MapData &map, KnowledgeUi &ui)
{
    const Knowledge &k = map.knowledge;
    std::string said;

    if (chosen_file(k, ui.chosen).empty()) {
        ui.chosen = k.topics.empty() ? KnowledgeUi::WORDS : k.topics.front().number;
    }
    check(map, ui);
    if (ImGui::Button("New topic")) {
        Knowledge after = k;
        KnowledgeTopic topic;

        topic.number = ui.chosen = free_topic_number(k);
        topic.name = "New topic";
        after.topics.insert(std::find_if(after.topics.begin(), after.topics.end(),
                                         [&](const KnowledgeTopic &t) { return t.number > topic.number; }),
                            topic);
        ed.put_knowledge(after);
    }
    same_line_if_fits("Delete");
    const KnowledgeTopic *chosen = k.topic(ui.chosen);

    ImGui::BeginDisabled(!chosen);
    if (ImGui::Button("Delete") && chosen) {
        Knowledge after = k;

        said = "deleted topic " + std::to_string(chosen->number) + ", " + chosen->name + " (Ctrl+Z brings it back)";
        std::erase_if(after.topics, [&](const KnowledgeTopic &t) { return t.number == ui.chosen; });
        ed.put_knowledge(after);
    }
    ImGui::EndDisabled();
    for (const Page &p : PAGES) {
        const bool wrong = ui.problems.contains(p.file);

        if (wrong) {
            ImGui::PushStyleColor(ImGuiCol_Text, BAD);
        }
        if (ImGui::Selectable(p.name, ui.chosen == p.number)) {
            ui.chosen = p.number;
        }
        if (wrong) {
            ImGui::PopStyleColor();
        }
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##find", "topic, word or number", ui.find, sizeof(ui.find));
    const std::string want = lower_text(ui.find);

    if (begin_list("##topics", {{"No.", 34}, {"Topic", -3}, {"Answers", 60}}, true)) {
        for (const KnowledgeTopic &topic : k.topics) {
            const std::string no = std::to_string(topic.number);
            const bool wrong = ui.problems.contains(knowledge_topic_file(topic));

            if (!want.empty() && no != want && !has_text(topic.name, want) &&
                std::none_of(topic.answers.begin(), topic.answers.end(), [&want](const KnowledgeAnswer &a) {
                    return has_text(a.text, want) || has_text(join_words(a.words), want);
                })) {
                continue;
            }
            if (wrong) {
                ImGui::PushStyleColor(ImGuiCol_Text, BAD);
            }
            if (list_row(no.c_str(), topic.number == ui.chosen)) {
                ui.chosen = topic.number;
            }
            list_cell(topic.name.c_str());
            list_cell(std::to_string(topic.answers.size()).c_str());
            if (wrong) {
                ImGui::PopStyleColor();
            }
        }
        end_list();
    }
    return said;
}

void knowledge_editor(Editor &ed, const MapData &map, KnowledgeUi &ui)
{
    bool keep = false;

    if (!ImGui::IsAnyItemActive() && !(ui.form == map.knowledge)) { /* follow undo, redo and loading, not the typing */
        ui.form = map.knowledge;
    }
    ImGui::PushID(ui.chosen);
    ImGui::BeginChild("##form");
    if (ui.chosen == KnowledgeUi::WORDS) {
        keep = words_form(ui.form);
    } else if (ui.chosen == KnowledgeUi::RIDDLES) {
        keep = riddles_form(ui.form, ui);
    } else if (ui.chosen == KnowledgeUi::SWITCHES) {
        keep = switches_form(ui.form, ui);
    } else {
        for (KnowledgeTopic &topic : ui.form.topics) {
            if (topic.number == ui.chosen) {
                keep = topic_form(topic, map);
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopID();
    if (keep) {
        ed.put_knowledge(ui.form);
    }
}

int knowledge_details(const MapData &map, KnowledgeUi &ui)
{
    int show = -1;

    check(map, ui);
    if (const auto wrong = ui.problems.find(chosen_file(map.knowledge, ui.chosen)); wrong != ui.problems.end()) {
        coloured_text(BAD, wrong->second);
        dim_text("It is not saved until that is put right.");
    } else {
        coloured_text(GOOD, "Nothing is wrong with it.");
    }
    if (std::find(ui.knowers.begin(), ui.knowers.end(), ui.asked) == ui.knowers.end()) {
        ui.asked = ui.knowers.empty() ? 0 : ui.knowers.front();
    }
    if (ui.chosen > KNOWN_BY_ALL) {
        ImGui::SeparatorText("Who knows it");
        if (ui.knowers.empty()) {
            dim_text("Nobody: choose the topic under \"What it knows about\" in an NPC's form.");
        } else if (begin_list("##knowers", {{"No.", 44}, {"NPC", -1}, {"Level", 60}}, false)) {
            for (const int number : ui.knowers) {
                const int i = map.npc_index(number);

                if (i < 0) {
                    continue;
                }
                const Npc &n = map.npcs[(size_t)i];

                if (list_row(std::to_string(number).c_str(), number == ui.asked)) {
                    ui.asked = number;
                }
                list_cell(n.name.c_str());
                list_cell(std::to_string(table_int(n.table, "npc_knowledge")).c_str());
            }
            end_list();
        }
        const int i = ui.asked ? map.npc_index(ui.asked) : -1;

        if (i >= 0 && map.npcs[(size_t)i].on_map() &&
            ImGui::Button(("Show " + map.npcs[(size_t)i].name + " on the map").c_str())) {
            show = i;
        }
    }
    try_it(map, ui);
    ImGui::Separator();
    if (!ui.problems.empty()) {
        dim_text("Topics and pages in red: the server would refuse them.");
    }
    dim_text("Edits are saved with Ctrl+S into content/knowledge. The server reads them with merc-server load-content "
             "while it is stopped.");
    return show;
}
