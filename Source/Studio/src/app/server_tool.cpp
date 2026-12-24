/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/server_tool.h"

#include <algorithm>
#include <csignal>

namespace {

/* what has come on one of the process's pipes; false when it was closed */
bool read_all(SDL_Process *p, const char *pipe, std::string &into)
{
    auto *stream = static_cast<SDL_IOStream *>(SDL_GetPointerProperty(SDL_GetProcessProperties(p), pipe, nullptr));
    char buf[4096];
    size_t n;

    while (stream && (n = SDL_ReadIO(stream, buf, sizeof(buf))) > 0) {
        into.append(buf, n);
    }
    return stream && SDL_GetIOStatus(stream) == SDL_IO_STATUS_NOT_READY;
}

void drop_last_newline(std::string &s)
{
    if (!s.empty() && s.back() == '\n') {
        s.pop_back();
    }
}

} // namespace

ServerTool::~ServerTool()
{
    if (process) { /* it is left to finish: a change that was asked for is made */
        SDL_DestroyProcess(process);
    }
}

std::vector<std::string> ServerTool::words(const std::string &line)
{
    std::vector<std::string> out;
    bool quoted = false, in_word = false;

    for (char c : line) {
        if (c == '"') {
            quoted = !quoted;
            if (!in_word) {
                out.emplace_back();
            }
            in_word = true;
        } else if (c == ' ' && !quoted) {
            in_word = false;
        } else {
            if (!in_word) {
                out.emplace_back();
            }
            in_word = true;
            out.back() += c;
        }
    }
    return out;
}

void ServerTool::ask(std::vector<std::string> command, std::string input)
{
    waiting.push_back({std::move(command), std::move(input)});
}

bool ServerTool::start(const Question &q)
{
    std::vector<std::string> all = words(program);

    all.insert(all.end(), {"--data-dir", world});
    all.insert(all.end(), q.command.begin(), q.command.end());

    std::vector<const char *> args;

    for (const std::string &a : all) {
        args.push_back(a.c_str());
    }
    args.push_back(nullptr);

    const SDL_PropertiesID props = SDL_CreateProperties();

    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args.data());
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_APP);
    process = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    out.clear();
    err.clear();
    if (!process) {
        return false;
    }
#ifndef _WIN32
    signal(SIGPIPE, SIG_IGN); /* a program that ends without reading must not end Studio */
#endif
    if (SDL_IOStream *in = SDL_GetProcessInput(process)) {
        SDL_WriteIO(in, q.input.data(), q.input.size());
        SDL_CloseIO(in);
    }
    return true;
}

bool ServerTool::answered(ServerAnswer &answer)
{
    if (waiting.empty()) {
        return false;
    }
    if (!process && !start(waiting.front())) {
        answer = {waiting.front().command, -1, "cannot start " + program + ": " + SDL_GetError()};
        waiting.pop_front();
        return true;
    }
    const bool more_out = read_all(process, SDL_PROP_PROCESS_STDOUT_POINTER, out);
    const bool more_err = read_all(process, SDL_PROP_PROCESS_STDERR_POINTER, err);
    int status = 0;

    if (more_out || more_err || !SDL_WaitProcess(process, false, &status)) {
        return false;
    }
    SDL_DestroyProcess(process);
    process = nullptr;
    drop_last_newline(out);
    drop_last_newline(err);
    /* the loading of a world is told on stderr too: the last line there is the reason */
    const size_t line = err.rfind('\n');

    answer = {waiting.front().command, status,
              status == 0 || err.empty() ? out : err.substr(line == std::string::npos ? 0 : line + 1)};
    waiting.pop_front();
    return true;
}

std::string what_was_loaded(const std::string &answer)
{
    /* "Loaded <folder>: 2 templates changed or added, 0 deleted; 0 zones changed; ... changed." */
    const size_t start = answer.rfind(": ");
    std::string out;

    if (start == std::string::npos) {
        return answer;
    }
    for (size_t at = start + 2; at < answer.size();) {
        const size_t end = std::min(answer.find_first_of(";.", at), answer.size());
        const std::string kind = answer.substr(at, end - at);

        if (!(kind.rfind("0 ", 0) == 0 &&
              (kind.find(", ") == std::string::npos || kind.find(", 0 ") != std::string::npos))) {
            out += (out.empty() ? "" : "; ") + kind;
        }
        at = end + 2;
    }
    return out.empty() ? "nothing had changed" : out;
}
