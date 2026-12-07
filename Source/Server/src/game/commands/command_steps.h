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
class BankTransfer {
  public:
    void run(Character cn, int g, int s) const;

  protected:
    ~BankTransfer() = default;
    /* the answers outside a bank, to a negative amount, to more than there is */
    virtual const char *where_text() const = 0;
    virtual const char *negative_text() const = 0;
    virtual const char *short_text() const = 0;
    /* "deposited": the answer's verb */
    virtual const char *verb() const = 0;
    /* the money there is to move */
    virtual int available(Character cn) const = 0;
    virtual void move(Character cn, int v) const = 0;
};

void do_emote(Character cn, char *text);

void do_ignore(Character cn, char *name, int flag);

void do_list_all_flagged(Character cn, unsigned long long flag);

/* #noshout, #nostaff, #notell: stop or start hearing one kind of talk */
class HearingToggle {
  public:
    void toggle(Character cn) const;

  protected:
    ~HearingToggle() = default;
    virtual unsigned long long flag() const = 0;
    /* what the speaker is told when the flag is now on (no longer hears) or off */
    virtual const char *on_text() const = 0;
    virtual const char *off_text() const = 0;
    /* the command's name in the log line */
    virtual const char *name() const = 0;
};

#endif
