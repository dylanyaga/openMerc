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
 * NPC chat: what an NPC answers when a player near it says something.
 * Entered by `npc.hear(speaker, text)` from the area-say loop
 * (game/session/messages.cpp) for every NPC within radius 6 that sees the
 * speaker. The steps: the NPC's stop keyword, no talk with enemies, the
 * answer that fits best among those the NPC knows (game().knowledge,
 * content; Common/knowledge_talk.h finds it) and the reply: the answer's text, or for some what the code here does
 * (`deeds[]`). The labyrinth's riddlers hear separately (npc/lab9.h).
 */
#ifndef OPENMERC_GAME_NPC_CONVERSATION_H
#define OPENMERC_GAME_NPC_CONVERSATION_H

#include "Common/knowledge_data.h"

class Character;

class Conversation {
  public:
    /* what npc answers speaker (was npc_hear) */
    static void hear(Npc npc, Character speaker, const char *text);
    /* what c has earned with the Cityguard and not spent (player.bs_points counts what is spent) */
    static int stronghold_points(Character c);
    /* the experience a point is worth to him */
    static int stronghold_exp_per_pt(Character c);

  private:
    struct Deed {
        const char *name;
        void (*run)(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    };
    static const Deed deeds[];

    static bool stop_keyword(Npc npc, const char *text);
    static bool refuses(Npc npc, Character speaker);
    static void reply(Npc npc, Character speaker, const char *text, bool named, const KnowledgeAnswer *answer);

    /* speaker is its master */
    static bool obeys(Npc npc, Character speaker);

    /* the deeds (text: what was said) */
    static void answer_spellinfo(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_transfer(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_follow(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_wait(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_stop(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_move(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_attack(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_quiet(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_health(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_shop(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_greeting(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_whoami(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_where(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_time(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
    static void answer_points(Npc npc, Character speaker, const char *text, const KnowledgeAnswer &answer);
};

/* (from the old funcs.h) */
void strlower(char *str);

#endif
