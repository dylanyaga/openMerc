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
 * Steps several # commands share (game/commands/chat_command.h): the
 * emote line, ignoring someone, listing the characters with a flag, the
 * bank transfers (deposit, withdraw) and the hearing toggles (noshout,
 * nostaff, notell).
 */
#ifndef OPENMERC_COMMANDS_COMMAND_STEPS_H
#define OPENMERC_COMMANDS_COMMAND_STEPS_H

class Character;

/* #deposit, #withdraw: money between the hand and the bank account, said in a bank */
struct BankTransfer {
    /* the answers outside a bank, to a negative amount, to more than there is */
    const char *where_text;
    const char *negative_text;
    const char *short_text;
    /* "deposited": the answer's verb */
    const char *verb;
    /* the money there is to move */
    int (*available)(Character cn);
    void (*move)(Character cn, int v);

    /* g gold and s silver */
    void run(Character cn, int g, int s) const;
};

void do_emote(Character cn, char *text);

void do_ignore(Character cn, char *name, int flag);

void do_list_all_flagged(Character cn, unsigned long long flag);

/* #noshout, #nostaff, #notell: stop or start hearing one kind of talk */
struct HearingToggle {
    unsigned long long flag;
    /* what the speaker is told when the flag is now on (no longer hears) or off */
    const char *on_text;
    const char *off_text;
    /* the command's name in the log line */
    const char *name;

    void toggle(Character cn) const;
};

#endif
