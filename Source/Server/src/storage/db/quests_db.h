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
 * The quests in world.db (schema version 28). Table quests, content: a row per quest with its file's text, so that a
 * new kind of objective or reward needs no new column (an EncodedTable). Table player_quests, the world's state: a row
 * per player and quest; what is written at once is all of one player's.
 */
#ifndef OPENMERC_QUESTS_DB_H
#define OPENMERC_QUESTS_DB_H

#include "game/quests/quest_log.h"
#include "storage/db/encoded_table.h"

class QuestBook;

EncodedTable quests_table(QuestBook &book);

class PlayerQuestsTable final : public SlotTable {
  public:
    explicit PlayerQuestsTable(QuestLog &log) : log_(log), copy_(log.players())
    {}
    const char *name() const override
    {
        return "player_quests";
    }
    bool save_all(Db &db) override;
    int load_all(Db &db, size_t *rows) override;
    size_t diff(std::vector<Change> &out) override;
    bool write(Db &db, const Change *begin, const Change *end) const override;

  private:
    QuestLog &log_;
    QuestLog::Players copy_; /* as last saved or loaded */
};

#endif
