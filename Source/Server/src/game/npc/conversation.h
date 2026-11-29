/*
 * NPC chat (conversation.cpp, was talk.cpp's npc_hear): what an NPC answers
 * when a player near it says something. Entered by `npc.hear(speaker,
 * text)` from the area-say loop (game/messages.cpp) for every NPC within
 * radius 6 that sees the speaker. The steps: the NPC's stop keyword, no
 * talk with enemies, the sentence as words, the best row of the keyword
 * table (know[] in conversation.cpp: words, knowledge level, area,
 * template, an answer text or a special code) and the reply; the special
 * codes' answers are a table like the # commands (`answers[]`). Lab 9's
 * riddles hear separately (npc/lab9.h).
 */
#ifndef OPENMERC_GAME_NPC_CONVERSATION_H
#define OPENMERC_GAME_NPC_CONVERSATION_H

class Character;

class Conversation {
  public:
    /* a row of the keyword table, for the tests */
    struct Row {
        const char *const *words; /* NULL-terminated */
        int value, area, temp;
        const char *answer;
        int special;
    };

    /* what npc answers speaker (was npc_hear) */
    static void hear(Character npc, Character speaker, const char *text);
    /* row n of the keyword table: false past the end */
    static bool row(int n, Row &row);

  private:
    /* the text as words: at most 20, each at most 39 characters */
    struct Sentence {
        char word[20][40];
        int cnt = 0, exclam = 0, question = 0, name = 0;
    };
    struct Answer {
        int code;
        void (*run)(Character npc, Character speaker, const char *text, int nr);
    };
    static const Answer answers[];

    static bool stop_keyword(Character npc, const char *text);
    static bool refuses(Character npc, Character speaker);
    static void parse(Character npc, const char *text, Sentence &sentence);
    static int best_row(Character npc, const Sentence &sentence, int &bestconf);
    static void reply(Character npc, Character speaker, const char *text, int name, int bestnr, int bestconf);
    static void special_answer(Character npc, Character speaker, int spec, const char *word, int nr);

    static int is_fillword(char *a);
    static void replace_synonym(char *a);
    /* 1: speaker is npc's master, 2: of a kindred npc obeys (slots 26/28, numeric on purpose), else 0 */
    static int obey(Character npc, Character speaker);
    static int stronghold_points(Character c);
    static int stronghold_exp_per_pt(Character c);

    /* the special answers (text: what was said; nr: the row) */
    static void answer_spellinfo(Character npc, Character speaker, const char *text, int nr);
    static void answer_transfer(Character npc, Character speaker, const char *text, int nr);
    static void answer_follow(Character npc, Character speaker, const char *text, int nr);
    static void answer_wait(Character npc, Character speaker, const char *text, int nr);
    static void answer_stop(Character npc, Character speaker, const char *text, int nr);
    static void answer_move(Character npc, Character speaker, const char *text, int nr);
    static void answer_attack(Character npc, Character speaker, const char *text, int nr);
    static void answer_quiet(Character npc, Character speaker, const char *text, int nr);
    static void answer_health(Character npc, Character speaker, const char *text, int nr);
    static void answer_shop(Character npc, Character speaker, const char *text, int nr);
    static void answer_greeting(Character npc, Character speaker, const char *text, int nr);
    static void answer_whoami(Character npc, Character speaker, const char *text, int nr);
    static void answer_where(Character npc, Character speaker, const char *text, int nr);
    static void answer_time(Character npc, Character speaker, const char *text, int nr);
    static void answer_points(Character npc, Character speaker, const char *text, int nr);
    static void answer_buygold(Character npc, Character speaker, const char *text, int nr);
    static void answer_buyhealth(Character npc, Character speaker, const char *text, int nr);
    static void answer_buymana(Character npc, Character speaker, const char *text, int nr);
    static void answer_buyexp(Character npc, Character speaker, const char *text, int nr);
};

/* (from the old funcs.h) */
void strlower(char *str);

#endif
