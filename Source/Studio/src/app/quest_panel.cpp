/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/quest_panel.h"

#include <algorithm>
#include <functional>
#include "imgui.h"
#include "Common/itemdrivers.h"
#include "Common/ranks.h"
#include "Common/skill_table.h"
#include "app/colours.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/template_picker.h"
#include "world/text_search.h"

namespace {

constexpr double CHECK_AGAIN = 2; /* seconds */

/* ---- the types, as the form calls them ---- */

struct GoalWords {
    QuestGoal goal;
    const char *name, *what;
    bool counted; /* it can be wanted more than once */
};
constexpr GoalWords GOALS[] = {
        {QuestGoal::kill, "Kill", "Characters of a kind, one NPC, a monster class or a group.", true},
        {QuestGoal::bring, "Bring", "Ordinary items: taken out of the backpack when the quest is completed.", true},
        {QuestGoal::collect, "Collect",
         "Quest items: only players on the quest find them, in the graves of these characters or in chests.", true},
        {QuestGoal::deliver, "Deliver",
         "A quest item: the player gets it when the quest is accepted and takes it to the NPC the quest ends with.",
         true},
        {QuestGoal::talk, "Talk", "Looking at an NPC.", false},
        {QuestGoal::explore, "Explore", "Being in an area.", false},
        {QuestGoal::use, "Use", "Using things on the map, each of them once.", true},
        {QuestGoal::points, "Points", "Points earned with the Cityguard: spent when the quest is completed.", true},
};

struct GiftWords {
    QuestGift gift;
    const char *name, *amount, *what;
};
constexpr GiftWords GIFTS[] = {
        {QuestGift::exp, "Experience", "how much", "Experience points."},
        {QuestGift::gold, "Money", "in silver", "In silver pieces: 100 are one gold piece."},
        {QuestGift::item, "Item", "how many", "An ordinary item: scrolls and potions are items too."},
        {QuestGift::skill, "Skill", "", "A skill the player learns; who knows it already gets nothing for it."},
        {QuestGift::points, "Points", "how many", "Points with the Cityguard."},
        {QuestGift::lesson, "Lesson", "points",
         "Experience for so many points: a point is worth more to a higher rank."},
};

const char *const REPEATS[] = {"Once", "Again and again", "Again after a while", "Until the skill is learned",
                               "A trade, settled on the spot"}; /* by QuestRepeat */

template <class Row, size_t n, class Key> const Row &words_of(const Row (&rows)[n], Key Row::*key, Key value)
{
    return *std::find_if(std::begin(rows), std::end(rows), [key, value](const Row &r) { return r.*key == value; });
}

/* ---- the boxes: each says when its value is to be kept ---- */

bool number_box(const char *id, int &value, int lowest, int highest)
{
    ImGui::InputInt(id, &value, 0);
    value = std::clamp(value, lowest, highest);
    return ImGui::IsItemDeactivatedAfterEdit();
}

bool text_box(const char *id, std::string &value, size_t most, const char *hint)
{
    char buf[QUEST_TEXT_MAX + 1];

    snprintf(buf, std::min(sizeof(buf), most + 1), "%s", value.c_str());
    if (ImGui::InputTextWithHint(id, hint, buf, std::min(sizeof(buf), most + 1))) {
        value = buf;
    }
    return ImGui::IsItemDeactivatedAfterEdit();
}

bool long_text_box(const char *label, const char *help, std::string &value, float lines)
{
    char buf[QUEST_TEXT_MAX + 1];

    label_above(label, 0, help);
    snprintf(buf, sizeof(buf), "%s", value.c_str());
    if (ImGui::InputTextMultiline((std::string("##") + label).c_str(), buf, sizeof(buf),
                                  ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * lines + 8),
                                  ImGuiInputTextFlags_WordWrap)) {
        value = buf;
    }
    return ImGui::IsItemDeactivatedAfterEdit();
}

/* a combo of `count` names; true when another was chosen */
bool choice(const char *id, int &value, int count, const std::function<std::string(int)> &name)
{
    bool changed = false;

    if (ImGui::BeginCombo(id, name(value).c_str(), ImGuiComboFlags_HeightLarge)) {
        for (int i = 0; i < count; i++) {
            const std::string row = name(i);

            if (!row.empty() && ImGui::Selectable((row + "##" + std::to_string(i)).c_str(), i == value)) {
                changed = i != value;
                value = i;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

std::string rank_words(int rank)
{
    return std::to_string(rank) + "  " + rank_name[rank];
}

/* every number of the list with an "x", and a picker that adds one */
bool number_list(const char *id, std::vector<int> &list, const std::vector<PickEntry> &all, const char *add)
{
    bool changed = false;
    int gone = -1, more = 0;

    ImGui::PushID(id);
    for (size_t i = 0; i < list.size(); i++) {
        const auto e = std::find_if(all.begin(), all.end(), [&](const PickEntry &p) { return p.number == list[i]; });

        ImGui::PushID((int)i);
        if (ImGui::SmallButton("x")) {
            gone = (int)i;
        }
        ImGui::SameLine();
        if (e == all.end()) {
            ImGui::TextColored(BAD, "%d is not there", list[i]);
        } else {
            ImGui::Text("%s (%d)", e->name->c_str(), list[i]);
        }
        ImGui::PopID();
    }
    if (gone >= 0) {
        list.erase(list.begin() + gone);
        changed = true;
    }
    if (pick_template("##add", all, more, add) && more && std::find(list.begin(), list.end(), more) == list.end()) {
        list.push_back(more);
        changed = true;
    }
    ImGui::PopID();
    return changed;
}

/* a list's row can be moved up and down and taken out; true when it was, and `rows` is another then */
template <class Row> bool row_buttons(std::vector<Row> &rows, size_t i)
{
    if (ImGui::SmallButton("up") && i > 0) {
        std::swap(rows[i], rows[i - 1]);
        return true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("down") && i + 1 < rows.size()) {
        std::swap(rows[i], rows[i + 1]);
        return true;
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("remove")) {
        rows.erase(rows.begin() + (long)i);
        return true;
    }
    return false;
}

/* ---- what the pickers offer ---- */

struct Offers {
    std::vector<PickEntry> placed, kinds, items, quest_items, quests;

    explicit Offers(const MapData &map)
    {
        for (const Npc &n : map.npcs) {
            if (!n.deleted) {
                placed.push_back({n.number, &n.name, n.kind() != 0});
                kinds.push_back({n.number, &n.name, n.kind() == 0});
            }
        }
        for (const ItemTemplate &t : map.item_templates) {
            if (!t.deleted) {
                const bool of_quests = table_int(t.table, "driver") == IDR_QUESTITEM;

                items.push_back({t.number, &t.name, !of_quests});
                quest_items.push_back({t.number, &t.name, of_quests});
            }
        }
        for (const auto &[number, q] : map.quests) {
            quests.push_back({number, &q.title});
        }
    }
};

/* ---- the form's parts ---- */

bool head_form(Quest &q, const Offers &offers)
{
    bool keep = false;

    if (!begin_settings("##head")) {
        return false;
    }
    const auto rank = [](int r) {
        return rank_words(r);
    };
    int repeat = (int)q.repeat;

    setting_row("Title");
    keep |= text_box("##title", q.title, QUEST_TITLE_MAX, "as the quest log calls it");
    setting_row("Given by");
    const bool same = !q.ender || q.ender == q.giver;

    if (pick_template("##giver", offers.placed, q.giver, "(choose an NPC)")) {
        q.ender = same ? q.giver : q.ender; /* it mostly ends where it began */
        keep = true;
    }
    setting_row("Ends with");
    keep |= pick_template("##ender", offers.placed, q.ender, "(choose an NPC)");
    setting_row("Suggested rank");
    keep |= choice("##rank", q.rank, RANKS, rank);
    setting_row("Least rank");
    keep |= choice("##least", q.least_rank, RANKS, rank);
    cell_hint("Below it the quest is not offered.");
    setting_row("Can be done");
    if (choice("##repeat", repeat, (int)std::size(REPEATS), [](int r) { return std::string(REPEATS[r]); })) {
        q.repeat = (QuestRepeat)repeat;
        q.repeat_hours = q.repeat == QuestRepeat::hours ? 20 : 0;
        keep = true;
    }
    if (q.repeat == QuestRepeat::hours) {
        ImGui::SetNextItemWidth(70);
        keep |= number_box("hours after it was done##hours", q.repeat_hours, 1, 24 * 365);
    }
    setting_row("Only after");
    keep |= number_list("after", q.after, offers.quests, "(add a quest that must be done)");
    setting_row("Not together with");
    keep |= number_list("not", q.not_with, offers.quests, "(add a quest that rules it out)");
    end_list();
    return keep;
}

bool area_box(std::string &area, const MapData &map, bool can_be_none)
{
    bool changed = false;

    if (ImGui::BeginCombo("##area", area.empty() ? (can_be_none ? "(anywhere)" : "(choose an area)") : area.c_str(),
                          ImGuiComboFlags_HeightLarge)) {
        if (can_be_none && ImGui::Selectable("(anywhere)", area.empty())) {
            area.clear();
            changed = true;
        }
        for (size_t i = 0; i < map.areas.size(); i++) {
            if (ImGui::Selectable((map.areas[i].name + "##" + std::to_string(i)).c_str(), map.areas[i].name == area)) {
                area = map.areas[i].name;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

/* the things on the map it speaks of: by number, as the item's form shows it */
bool things_box(std::vector<int> &things, const MapData &map)
{
    bool changed = false;
    int gone = -1;

    for (size_t i = 0; i < things.size(); i++) {
        const auto it = std::find_if(map.items.begin(), map.items.end(),
                                     [&](const PlacedItem &p) { return p.number == things[i] && !p.deleted; });

        ImGui::PushID((int)i);
        if (ImGui::SmallButton("x")) {
            gone = (int)i;
        }
        ImGui::SameLine();
        if (it == map.items.end()) {
            ImGui::TextColored(BAD, "item %d is not there", things[i]);
        } else {
            ImGui::Text("%s (%d) at %d, %d", it->name.c_str(), it->number, it->x, it->y);
        }
        ImGui::PopID();
    }
    if (gone >= 0) {
        things.erase(things.begin() + gone);
        changed = true;
    }
    int more = 0;

    ImGui::SetNextItemWidth(110);
    ImGui::InputInt("add the item with this number##thing", &more, 0);
    if (ImGui::IsItemDeactivatedAfterEdit() && more > 0 &&
        std::find(things.begin(), things.end(), more) == things.end()) {
        things.push_back(more);
        changed = true;
    }
    return changed;
}

bool objective_form(QuestObjective &o, const MapData &map, const Offers &offers)
{
    const GoalWords &words = words_of(GOALS, &GoalWords::goal, o.goal);
    const auto takes = [&o](const char *key) {
        return quest_goal_takes(o.goal, key);
    };
    bool keep = false;

    if (!begin_settings("##objective")) {
        return false;
    }
    int type = (int)(&words - GOALS);

    setting_row("Type");
    if (choice("##type", type, (int)std::size(GOALS), [](int i) { return std::string(GOALS[i].name); })) {
        turn_into(o, GOALS[type].goal);
        end_list();
        return true;
    }
    cell_hint(words.what);
    setting_row("Line in the quest log");
    keep |= text_box("##line", o.text, QUEST_TITLE_MAX, "Thieves killed");
    if (words.counted) {
        setting_row("How many");
        keep |= number_box("##count", o.count, 1, 10000);
    }
    if (takes("item")) {
        setting_row("Item");
        keep |= pick_template("##item", is_quest_items(o.goal) ? offers.quest_items : offers.items, o.item,
                              is_quest_items(o.goal) ? "(choose a quest item)" : "(choose an item)");
    }
    if (takes("kind")) {
        setting_row("Any of these kinds");
        keep |= number_list("kinds", o.kinds, offers.kinds, "(add a kind)");
    }
    if (takes("npc")) {
        setting_row("Or these NPCs");
        keep |= number_list("npcs", o.npcs, offers.placed, "(add an NPC)");
    }
    if (takes("class")) {
        setting_row("Or a monster class");
        keep |= number_box("##class", o.monster_class, 0, 127);
        setting_row("Or a group");
        keep |= number_box("##group", o.group, 0, 65535);
        cell_hint("0 = none. An NPC's form shows its class and group.");
    }
    if (takes("area")) {
        setting_row(o.goal == QuestGoal::explore ? "Area" : "Only in the area");
        keep |= area_box(o.area, map, o.goal != QuestGoal::explore);
    }
    if (takes("chest") || takes("thing")) {
        setting_row(takes("chest") ? "Or in these chests" : "Things to use");
        keep |= things_box(o.things, map);
    }
    if (takes("with")) {
        setting_row("With this in the hand");
        keep |= pick_template("##with", offers.items, o.item, "(nothing)");
    }
    if (takes("chance")) {
        setting_row("Chance (percent)");
        keep |= number_box("##chance", o.chance, 1, 100);
    }
    end_list();
    return keep;
}

bool objectives_form(Quest &q, const MapData &map, const Offers &offers)
{
    bool keep = false;

    for (size_t i = 0; i < q.objectives.size(); i++) {
        ImGui::PushID((int)i);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(NOTE, "%d", (int)i + 1);
        ImGui::SameLine();
        if (row_buttons(q.objectives, i)) {
            ImGui::PopID();
            return true;
        }
        keep |= objective_form(q.objectives[i], map, offers);
        ImGui::PopID();
    }
    if (q.objectives.size() < QUEST_OBJECTIVES_MAX && ImGui::Button("Add an objective")) {
        q.objectives.emplace_back();
        keep = true;
    }
    return keep;
}

bool rewards_form(const char *id, std::vector<QuestReward> &rewards, const Offers &offers, const char *add)
{
    const auto skill = [](int n) {
        return std::string(skill_table[n].name);
    };
    bool keep = false;

    ImGui::PushID(id);
    if (!rewards.empty() && begin_list("##rewards", {{"Type", 110}, {"What", 0}, {"Amount", 0}, {"", 130}}, false)) {
        for (size_t i = 0; i < rewards.size(); i++) {
            QuestReward &r = rewards[i];
            const GiftWords &words = words_of(GIFTS, &GiftWords::gift, r.gift);
            int type = (int)(&words - GIFTS);

            ImGui::PushID((int)i);
            ImGui::TableNextRow();
            box_cell();
            if (choice("##type", type, (int)std::size(GIFTS), [](int g) { return std::string(GIFTS[g].name); })) {
                r = {GIFTS[type].gift, 0, GIFTS[type].gift == QuestGift::skill ? 0 : 1};
                keep = true;
            }
            box_cell();
            if (r.gift == QuestGift::item) {
                keep |= pick_template("##item", offers.items, r.what, "(choose an item)");
            } else if (r.gift == QuestGift::skill) {
                keep |= choice("##skill", r.what, MAXSKILL, skill);
            } else {
                cell_hint(words.what);
            }
            box_cell();
            if (r.gift == QuestGift::skill) {
                keep |= choice("##other", r.amount, MAXSKILL,
                               [&](int n) { return n ? "Templars learn " + skill(n) : "the same for templars"; });
            } else {
                ImGui::SetNextItemWidth(90);
                keep |= number_box((std::string(words.amount) + "##amount").c_str(), r.amount, 1,
                                   r.gift == QuestGift::item ? 40 : 100000000);
            }
            ImGui::TableNextColumn();
            if (row_buttons(rewards, i)) {
                keep = true;
                ImGui::PopID();
                break;
            }
            ImGui::PopID();
        }
        end_list();
    }
    if (rewards.size() < QUEST_OBJECTIVES_MAX && ImGui::Button(add)) {
        rewards.push_back({QuestGift::exp, 0, 100});
        keep = true;
    }
    ImGui::PopID();
    return keep;
}

void check(const MapData &map, QuestUi &ui)
{
    const double now = ImGui::GetTime();

    if (ui.checked_at < 0 || now > ui.checked_at + CHECK_AGAIN || ui.checked != map.quests) {
        ui.problems = quest_problems(map.quests, quest_world(map));
        ui.checked = map.quests;
        ui.checked_at = now;
    }
}

std::string name_of(const MapData &map, int npc)
{
    const int i = map.npc_index(npc);

    return i < 0 ? "" : map.npcs[(size_t)i].name;
}

} // namespace

std::string quest_list(Editor &ed, const MapData &map, QuestUi &ui)
{
    std::string said;

    check(map, ui);
    if (!map.quests.contains(ui.chosen) && !map.quests.empty()) {
        ui.chosen = map.quests.begin()->first;
    }
    if (ImGui::Button("New quest")) {
        Quest q;

        q.number = ui.chosen = free_quest_number(map.quests);
        q.title = "New quest";
        ed.put_quest(q);
    }
    const auto chosen = map.quests.find(ui.chosen);
    const bool none = chosen == map.quests.end();

    same_line_if_fits("Duplicate");
    ImGui::BeginDisabled(none);
    if (ImGui::Button("Duplicate") && !none) {
        Quest q = chosen->second;

        q.number = ui.chosen = free_quest_number(map.quests);
        ed.put_quest(q);
    } else {
        same_line_if_fits("Delete");
        if (ImGui::Button("Delete") && !none) {
            said = "deleted quest " + std::to_string(ui.chosen) + ", " + chosen->second.title +
                   " (Ctrl+Z brings it back)";
            ui.chosen = std::next(chosen) == map.quests.end() ? 0 : std::next(chosen)->first;
            ed.delete_quest(chosen->first);
        }
    }
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##find", "title, NPC or number", ui.find, sizeof(ui.find));
    const std::string want = lower_text(ui.find);

    if (begin_list("##quests", {{"No.", 34}, {"Title", -3}, {"From", -2}}, true)) {
        for (const auto &[number, q] : map.quests) {
            const std::string from = name_of(map, q.giver), no = std::to_string(number);
            const bool wrong = ui.problems.of.contains(number);

            if (!want.empty() && !has_text(q.title, want) && !has_text(from, want) && no != want) {
                continue;
            }
            if (wrong) {
                ImGui::PushStyleColor(ImGuiCol_Text, BAD);
            }
            if (list_row(no.c_str(), number == ui.chosen)) {
                ui.chosen = number;
            }
            list_cell(q.title.c_str());
            list_cell(from.c_str());
            if (wrong) {
                ImGui::PopStyleColor();
            }
        }
        end_list();
    }
    return said;
}

std::string quest_editor(Editor &ed, const MapData &map, QuestUi &ui)
{
    const auto it = map.quests.find(ui.chosen);
    std::string said;

    if (it == map.quests.end()) {
        dim_text("No quests yet: \"New quest\" on the left makes one.");
        return said;
    }
    if (ui.form.number != ui.chosen || !ImGui::IsAnyItemActive()) { /* follow undo, redo and loading, not the typing */
        ui.form = it->second;
    }
    const Offers offers(map);
    Quest &q = ui.form;
    bool keep = false;

    ImGui::PushID(ui.chosen);
    ImGui::BeginChild("##form");
    ImGui::SeparatorText(("Quest " + std::to_string(q.number)).c_str());
    keep |= head_form(q, offers);
    ImGui::SeparatorText("What the NPC says");
    keep |= long_text_box("Offering it", "What the player reads before accepting.", q.offer, 6);
    keep |= long_text_box("While it is under way", "Said when the player comes back too early.", q.underway, 3);
    keep |= long_text_box("When all is done", "The thanks, beside the rewards.", q.done, 4);
    ImGui::SeparatorText("What the player has to do");
    ImGui::PushID("objectives");
    keep |= objectives_form(q, map, offers);
    ImGui::PopID();
    if (std::any_of(q.objectives.begin(), q.objectives.end(),
                    [](const QuestObjective &o) { return is_quest_items(o.goal); }) &&
        ImGui::TreeNode("Make a new quest item")) {
        dim_text("Each quest item belongs to one quest. The new one takes its name, texts and picture from this item; "
                 "change them under Items.");
        ImGui::SetNextItemWidth(360);
        pick_template("##like", offers.items, ui.like, "(choose the item it looks like)");
        ImGui::BeginDisabled(!ui.like);
        if (ImGui::Button("Make it") && ui.like) {
            const int made = ed.make_quest_item(ui.like, said);

            if (made >= 0) {
                const ItemTemplate &t = map.item_templates[(size_t)made];

                said = "made quest item " + std::to_string(t.number) + ", " + t.name;
                ui.like = 0;
            }
        }
        ImGui::EndDisabled();
        ImGui::TreePop();
    }
    ImGui::SeparatorText("What the player gets");
    keep |= rewards_form("all", q.rewards, offers, "Add a reward");
    ImGui::SeparatorText("And one of these, as the player chooses");
    keep |= rewards_form("choice", q.choice, offers, "Add a choice");
    ImGui::EndChild();
    ImGui::PopID();
    if (keep) {
        ed.put_quest(ui.form);
    }
    return said;
}

int quest_details(const MapData &map, QuestUi &ui)
{
    const auto it = map.quests.find(ui.chosen);
    int show = -1;

    check(map, ui);
    if (it != map.quests.end()) {
        const Quest &q = it->second;
        const auto wrong = ui.problems.of.find(q.number);

        ImGui::TextWrapped("%d: %s", q.number, q.title.c_str());
        if (wrong == ui.problems.of.end()) {
            coloured_text(GOOD, "Nothing is wrong with it.");
        } else {
            coloured_text(BAD, wrong->second);
            dim_text("It is not saved until that is put right.");
        }
        const auto button = [&](const char *what, int npc) {
            const int i = npc ? map.npc_index(npc) : -1;

            if (i >= 0 && map.npcs[(size_t)i].on_map() &&
                ImGui::Button((std::string(what) + map.npcs[(size_t)i].name + " on the map").c_str())) {
                show = i;
            }
        };

        button("Show ", q.giver);
        if (q.ender != q.giver) {
            button("Show ", q.ender);
        }
        ImGui::Separator();
    }
    if (!ui.problems.together.empty()) {
        coloured_text(BAD, ui.problems.together);
        dim_text("No quest is saved until that is put right.");
        ImGui::Separator();
    }
    if (!ui.problems.none()) {
        dim_text("Quests in red: the server would refuse them.");
    }
    dim_text("Edits are saved with Ctrl+S into content/quests. The server reads them with merc-server load-content "
             "while "
             "it is stopped; quests already taken carry on.");
    return show;
}
