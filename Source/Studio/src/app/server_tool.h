/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* Asking the server: runs merc-server's commands on one world. merc-server passes them on to the server that runs on that
   world, or works on its database when none does, so Studio needs not know which. The answer comes some frames later. */
#ifndef STUDIO_SERVER_TOOL_H
#define STUDIO_SERVER_TOOL_H

#include <SDL3/SDL.h>
#include <deque>
#include <string>
#include <vector>

struct ServerAnswer {
    std::vector<std::string> asked; /* the command and its arguments */
    int status = 0;                 /* merc-server's exit status: 0 = done; -1 = it could not be started */
    std::string text;               /* what it said: the answer, or why not */
};

class ServerTool {
  public:
    ServerTool() = default;
    ~ServerTool();
    ServerTool(const ServerTool &) = delete;
    ServerTool &operator=(const ServerTool &) = delete;

    /* merc-server's path, or a command that leads to one: "ssh me@example.org /srv/merc/merc-server" */
    std::string program;
    /* the folder with world.db, as that machine names it */
    std::string world;

    /* one command after the other, each with `input` on its stdin */
    void ask(std::vector<std::string> command, std::string input = "");
    bool busy() const
    {
        return process || !waiting.empty();
    }
    /* each frame: true when an answer has come */
    bool answered(ServerAnswer &answer);

    /* the words of a command line, taken apart at spaces; a part in "quotes" is one word */
    static std::vector<std::string> words(const std::string &line);

  private:
    struct Question {
        std::vector<std::string> command;
        std::string input;
    };
    std::deque<Question> waiting; /* the first one is running when `process` is */
    SDL_Process *process = nullptr;
    std::string out, err;

    bool start(const Question &q);
};

/* what load-content says it loaded, without the kinds of which nothing changed */
std::string what_was_loaded(const std::string &answer);

#endif
