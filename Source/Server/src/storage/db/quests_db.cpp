/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The quests in world.db (quests_db.h).
 */
#include "storage/db/quests_db.h"

#include "Common/quest_text.h"
#include "app/game_log.h"
#include "game/quests/quest_book.h"
#include "storage/db/db.h"

namespace {

/* what is in the database was checked when it was loaded from the files */
QuestWorld anything_goes()
{
    const auto yes = [](int) {
        return true;
    };

    return {.npc = yes,
            .kind = yes,
            .item = yes,
            .quest_item = yes,
            .placed_item = yes,
            .area = [](const std::string &) { return true; },
            .character_name = nullptr,
            .item_name = nullptr};
}

void encode(const QuestBook &book, ByteWriter &out)
{
    const QuestWorld world = anything_goes();

    out.integer((int64_t)book.all().size());
    for (const Quest &q : book.all()) {
        out.integer(q.number);
        out.text(quest_toml(q, world));
    }
}

bool write_quests(Db &db, ByteReader in)
{
    if (!db.exec("DELETE FROM quests")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO quests (id, toml) VALUES (?, ?)");

    for (int64_t n = in.integer(); n > 0; n--) {
        const int64_t id = in.integer();

        ins.reset();
        ins.bind(1, id).bind(2, in.text());
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

int load(QuestBook &book, Db &db, size_t &rows)
{
    std::vector<Quest> quests;
    Stmt st(db, "SELECT id, toml FROM quests ORDER BY id");

    while (st.step()) {
        TomlTable t;
        std::string err;

        quests.emplace_back();
        if (!toml_parse(st.text(1), t, err) ||
            !quest_from_toml(t, st.integer(0), anything_goes(), quests.back(), err)) {
            xlog("world.db: quest %d: %s", st.integer(0), err.c_str());
            return -1;
        }
    }
    if (st.failed()) {
        return -1;
    }
    if (quests.empty()) {
        return 0;
    }
    rows = quests.size();
    book = QuestBook(std::move(quests));
    return 1;
}

/* ---- the players' ---- */

std::vector<unsigned char> encoded(const std::vector<QuestState> &list)
{
    ByteWriter out;

    out.integer((int64_t)list.size());
    for (const QuestState &s : list) {
        out.integer(s.quest);
        out.integer(s.underway);
        out.integer(s.times_done);
        out.integer(s.last_done);
        out.integer((int64_t)s.counts.size());
        for (int n : s.counts) {
            out.integer(n);
        }
    }
    return out.take();
}

bool insert(Db &db, int64_t player, ByteReader in)
{
    Stmt ins(db, "INSERT INTO player_quests (player, quest, underway, times_done, last_done, counts) "
                 "VALUES (?, ?, ?, ?, ?, ?)");

    for (int64_t n = in.integer(); n > 0; n--) {
        const int64_t quest = in.integer(), underway = in.integer(), times = in.integer(), last = in.integer();
        std::string counts;

        for (int64_t k = in.integer(); k > 0; k--) {
            counts += (counts.empty() ? "" : " ") + std::to_string(in.integer());
        }
        ins.reset();
        ins.bind(1, player).bind(2, quest).bind(3, underway).bind(4, times).bind(5, last).bind(6, counts);
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

/* "3 0 12" */
std::vector<int> counts_of(const std::string &text)
{
    std::vector<int> counts;

    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find(' ', at), text.size());

        counts.push_back(atoi(text.substr(at, end - at).c_str()));
        at = end + 1;
    }
    return counts;
}

} // namespace

EncodedTable quests_table(QuestBook &book)
{
    return EncodedTable({.name = "quests",
                         .encode = [&book](ByteWriter &out) { encode(book, out); },
                         .write = write_quests,
                         .load = [&book](Db &db, size_t &rows) { return load(book, db, rows); }});
}

bool PlayerQuestsTable::save_all(Db &db)
{
    if (!db.exec("DELETE FROM player_quests")) {
        return false;
    }
    copy_ = log_.players();
    for (const auto &[player, list] : copy_) {
        const std::vector<unsigned char> bytes = encoded(list);

        if (!insert(db, player, ByteReader(bytes))) {
            return false;
        }
    }
    return true;
}

int PlayerQuestsTable::load_all(Db &db, size_t *rows)
{
    QuestLog::Players players;
    size_t n = 0;
    Stmt st(db, "SELECT player, quest, underway, times_done, last_done, counts FROM player_quests "
                "ORDER BY player, quest");

    for (; st.step(); n++) {
        players[st.integer(0)].push_back({.quest = st.integer(1),
                                          .underway = st.integer(2) != 0,
                                          .counts = counts_of(st.text(5)),
                                          .times_done = st.integer(3),
                                          .last_done = st.int64(4)});
    }
    if (st.failed()) {
        return -1;
    }
    if (!n) {
        return 0;
    }
    log_.set_players(std::move(players));
    copy_ = log_.players();
    if (rows) {
        *rows = n;
    }
    return 1;
}

size_t PlayerQuestsTable::diff(std::vector<Change> &out)
{
    const QuestLog::Players &now = log_.players();
    const size_t before = out.size();

    if (now == copy_) {
        return 0;
    }
    for (const auto &[player, list] : now) {
        const auto old = copy_.find(player);

        if (old == copy_.end() || old->second != list) {
            out.push_back({this, (size_t)player, encoded(list)});
        }
    }
    for (const auto &old : copy_) {
        if (!now.count(old.first)) {
            out.push_back({this, (size_t)old.first, {}});
        }
    }
    copy_ = now;
    return out.size() - before;
}

bool PlayerQuestsTable::write(Db &db, const Change *begin, const Change *end) const
{
    Stmt del(db, "DELETE FROM player_quests WHERE player = ?");

    for (const Change *c = begin; c < end; c++) {
        del.reset();
        del.bind(1, (int64_t)c->id);
        if (!del.run() || (!c->bytes.empty() && !insert(db, (int64_t)c->id, ByteReader(c->bytes)))) {
            return false;
        }
    }
    return true;
}
