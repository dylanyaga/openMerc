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
 * NPC chat (conversation.cpp, was talk.cpp's npc_hear): what an NPC answers
 * when a player near it says something. Entered by `npc.hear(speaker,
 * text)` from the area-say loop (game/session/messages.cpp) for every NPC within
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
    static void hear(Npc npc, Character speaker, const char *text);
    /* row n of the keyword table: false past the end */
    static bool row(int n, Row &row);
    /* what c has earned with the Cityguard and not spent (player.bs_points counts what is spent) */
    static int stronghold_points(Character c);
    /* the experience a point is worth to him */
    static int stronghold_exp_per_pt(Character c);

  private:
    /* the text as words: at most 20, each at most 39 characters */
    struct Sentence {
        char word[20][40];
        int cnt = 0, exclam = 0, question = 0, name = 0;
    };
    struct Answer {
        int code;
        void (*run)(Npc npc, Character speaker, const char *text, int nr);
    };
    static const Answer answers[];

    static bool stop_keyword(Npc npc, const char *text);
    static bool refuses(Npc npc, Character speaker);
    static void parse(Npc npc, const char *text, Sentence &sentence);
    static int best_row(Npc npc, const Sentence &sentence, int &bestconf);
    static void reply(Npc npc, Character speaker, const char *text, int name, int bestnr, int bestconf);
    static void special_answer(Npc npc, Character speaker, int spec, const char *word, int nr);

    static int is_fillword(char *a);
    static void replace_synonym(char (&a)[40]);
    /* speaker is its master */
    static bool obeys(Npc npc, Character speaker);

    /* the special answers (text: what was said; nr: the row) */
    static void answer_spellinfo(Npc npc, Character speaker, const char *text, int nr);
    static void answer_transfer(Npc npc, Character speaker, const char *text, int nr);
    static void answer_follow(Npc npc, Character speaker, const char *text, int nr);
    static void answer_wait(Npc npc, Character speaker, const char *text, int nr);
    static void answer_stop(Npc npc, Character speaker, const char *text, int nr);
    static void answer_move(Npc npc, Character speaker, const char *text, int nr);
    static void answer_attack(Npc npc, Character speaker, const char *text, int nr);
    static void answer_quiet(Npc npc, Character speaker, const char *text, int nr);
    static void answer_health(Npc npc, Character speaker, const char *text, int nr);
    static void answer_shop(Npc npc, Character speaker, const char *text, int nr);
    static void answer_greeting(Npc npc, Character speaker, const char *text, int nr);
    static void answer_whoami(Npc npc, Character speaker, const char *text, int nr);
    static void answer_where(Npc npc, Character speaker, const char *text, int nr);
    static void answer_time(Npc npc, Character speaker, const char *text, int nr);
    static void answer_points(Npc npc, Character speaker, const char *text, int nr);
    static void answer_buygold(Npc npc, Character speaker, const char *text, int nr);
    static void answer_buyhealth(Npc npc, Character speaker, const char *text, int nr);
    static void answer_buymana(Npc npc, Character speaker, const char *text, int nr);
    static void answer_buyexp(Npc npc, Character speaker, const char *text, int nr);
};

/* (from the old funcs.h) */
void strlower(char *str);

#endif
