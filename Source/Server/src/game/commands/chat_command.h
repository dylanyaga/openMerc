/*
 * The # commands (also typed with /): every command is a stateless
 * ChatCommand, found by Character::command() (game/commands.cpp), which
 * splits the typed line and runs the first command whose name the typed
 * word abbreviates and whose rank fits (Who, game/commands.h). The order
 * of chat_commands() decides what an abbreviation means; a StopCommand in
 * it ends the search ("Unknown command"), which keeps short forms like
 * #eras from meaning #erase.
 *
 * Each command also holds its #help text (game/command_help.cpp): the
 * section it is listed under (its section base class: PlayerCommand,
 * StaffCommand, ImpCommand, ...), its arguments, the one-line summary (the
 * list line is at most 48 columns) and the longer detail.
 *
 * Adding a command: a class in its own folder inside its section's
 * (game/commands/imp/kick/kick_command.h), its object and its place in
 * chat_commands() (game/commands/chat_command.cpp; among the names with
 * the same first letters).
 */
#ifndef OPENMERC_COMMANDS_CHAT_COMMAND_H
#define OPENMERC_COMMANDS_CHAT_COMMAND_H

#include <span>

#include "game/commands.h"

class Character;

/* a #help list heading */
class HelpSection {
  public:
    constexpr HelpSection(int order, const char *title, int font) : order_(order), title_(title), font_(font)
    {}
    /* the sections are listed in this order */
    constexpr int order() const
    {
        return order_;
    }
    /* nullptr: the everyday commands ("Commands:") */
    constexpr const char *title() const
    {
        return title_;
    }
    /* the log font of its lines */
    constexpr int font() const
    {
        return font_;
    }

  private:
    int order_;
    const char *title_;
    int font_;
};

class ChatCommand {
  public:
    virtual const char *name() const = 0;
    /* who may use it */
    virtual Who who() const = 0;
    virtual void run(Character c, CommandArgs &a) const = 0;

    /* #help: the section it is listed under (nullptr: not listed, no help) */
    virtual const HelpSection *section() const = 0;
    /* "" or e.g. "<player> <text>" */
    virtual const char *args() const
    {
        return "";
    }
    /* the #help list line, after the name and args */
    virtual const char *summary() const
    {
        return "";
    }
    /* #help <command> */
    virtual const char *detail() const
    {
        return "";
    }

  protected:
    ~ChatCommand() = default;
};

/* every command, in the order Character::command() tries them */
std::span<const ChatCommand *const> chat_commands();

#endif
