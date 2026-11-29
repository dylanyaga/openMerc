/*
 * NPC chat (talk.cpp): the keyword table's rows, read by the tests.
 */
#ifndef OPENMERC_GAME_NPC_TALK_H
#define OPENMERC_GAME_NPC_TALK_H

struct TalkRow {
    const char *const *words; /* NULL-terminated */
    int value, area, temp;
    const char *answer;
    int special;
};

/* row n of the keyword table: false past the end */
bool talk_row(int n, TalkRow &row);

#endif
