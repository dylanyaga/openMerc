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
 * How the quests' marks look (merc_QuestMark): over an NPC's head and in its list.
 */
#ifndef OPENMERC_QUEST_MARKS_H
#define OPENMERC_QUEST_MARKS_H

#include "Common/envelope.h"
#include "Common/proto/gen/merc.pb.h"
#include "gfx/render.h"

/* a mark as the server sent it; one this client does not know is none */
inline merc_QuestMark quest_mark_sent(const merc_QuestMark &sent)
{
    const int mark = sent_value(sent);

    return mark >= _merc_QuestMark_MIN && mark <= _merc_QuestMark_MAX ? (merc_QuestMark)mark
                                                                      : merc_QuestMark_QUEST_NONE;
}

/* "!" = something to take, "?" = something to hand in */
constexpr const char *quest_mark_text(int mark)
{
    return mark == merc_QuestMark_QUEST_READY || mark == merc_QuestMark_QUEST_UNDERWAY ? "?" : "!";
}

constexpr color_t quest_mark_colour(int mark)
{
    return mark == merc_QuestMark_QUEST_UNDERWAY        ? rgb(170, 170, 170)
           : mark == merc_QuestMark_QUEST_OFFERED_AGAIN ? rgb(90, 160, 255)
                                                        : rgb(255, 210, 40);
}

#endif
