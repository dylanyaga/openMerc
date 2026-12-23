/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "core/compat.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "platform/keys.h"
#include "core/common.h"
#include "core/client.h"
#include "game/chat.h"
#include "game/log_scroll.h"
#include "app/client_root.h"

/* ---- the log ---- */

void Chat::add(const char *text, char font)
{
    if (!*text) {
        return;
    }
    memmove(logtext[1], logtext[0], sizeof(logtext) - sizeof(logtext[0]));
    memmove(&logfont[1], &logfont[0], sizeof(logfont) - 1);
    snprintf(logtext[0], sizeof(logtext[0]), "%s", text);
    logfont[0] = font;
    wrapped_width = 0;
}

void xlog(char font, const char *format, ...)
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    client().chat.add(buf, font);
}

void Chat::scroll(int lines)
{
    logstart = max(0, min(log_scroll_max(), logstart + lines));
    logtimer = TICKS * 30;
}

void Chat::tick(void)
{
    if (logtimer) {
        logtimer--;
    } else {
        logstart = 0;
    }
}

/* ---- the words typed so far, the newest first (Tab completes with them) ---- */

/* #commands are words too */
static bool word_letter(char c)
{
    return c == '#' || isalpha((unsigned char)c);
}

static void remember_word(const char (&word)[40])
{
    auto &words = client().settings.words;
    int n = 0;

    while (n < MWORD - 1 && strcmp(words[n], word) != 0) { /* a known word moves to the front, else the last goes */
        n++;
    }
    memmove(words[1], words[0], (size_t)n * sizeof(words[0]));
    memcpy(words[0], word, sizeof(words[0]));
}

static void remember_words(const char *line)
{
    while (*line) {
        char word[40] = {};
        size_t n = 0;

        while (word_letter(*line) && n < sizeof(word) - 1) {
            word[n++] = *line++;
        }
        if (n) {
            remember_word(word);
        }
        while (*line && !word_letter(*line)) {
            line++;
        }
    }
}

/* ---- the line being typed ---- */

void Chat::open(void)
{
    chat_open = 1;
}

void Chat::close(void)
{
    chat_open = 0;
    in_len = cur_pos = view_pos = 0;
    input[0] = 0;
    hist_nr = 0;
    tabmode = tabstart = 0;
    logstart = logtimer = 0;
}

/* a word offered by Tab ends at the caret unless it is kept */
void Chat::end_completion(bool keep_word)
{
    if (tabmode && !keep_word) {
        in_len = cur_pos;
    }
    tabmode = tabstart = 0;
}

void Chat::insert(char c)
{
    cur_pos = min(cur_pos, in_len);
    memmove(input + cur_pos + 1, input + cur_pos, (size_t)(120 - cur_pos));
    input[cur_pos] = c;
    in_len++;
    cur_pos++;
}

void Chat::erase_at(int pos)
{
    memmove(input + pos, input + pos + 1, (size_t)(120 - pos));
    in_len--;
}

void Chat::type(int c)
{
    if (c <= 31 || c >= 128 || in_len >= MAX_TYPED) {
        return;
    }
    if (tabmode) { /* the offered word is taken: with its blank before a letter, without it before a sign */
        if (!isalnum(c)) {
            in_len--;
        }
        cur_pos = in_len;
        end_completion(true);
    }
    insert((char)c);
}

/* Tab: the word before the caret is completed from the words typed before; again, with the next one that fits */
void Chat::complete_word(void)
{
    const auto &words = client().settings.words;
    char start[40];
    int n = 0, from = min(cur_pos, in_len);

    if (cur_pos < 1) {
        return;
    }
    while (from > 0 && word_letter(input[from - 1])) {
        from--;
    }
    while (from < cur_pos && n < 39) {
        start[n++] = input[from++];
    }
    if (n < 1) {
        return;
    }
    for (int w = tabstart; w < MWORD; w++) {
        if (strncmp(start, words[w], (size_t)n) != 0 || !words[w][n]) {
            continue;
        }
        in_len = cur_pos;
        for (const char *rest = words[w] + n; *rest && in_len < MAX_TYPED; rest++) {
            input[in_len++] = *rest;
        }
        if (in_len < MAX_TYPED) {
            input[in_len++] = ' ';
        }
        tabmode = 1;
        tabstart = w + 1;
        return;
    }
    tabmode = tabstart = 0;
    in_len = cur_pos;
}

/* up and down: line nr of the history instead of the one shown, which is kept in its place */
void Chat::show_history(int nr)
{
    Settings &s = client().settings;

    if (nr < 0 || nr > 19) {
        return;
    }
    memcpy(s.history[hist_nr], input, sizeof(input));
    s.hist_len[hist_nr] = in_len;
    hist_nr = nr;
    memcpy(input, s.history[hist_nr], sizeof(input));
    in_len = cur_pos = s.hist_len[hist_nr];
    end_completion(true);
}

bool Chat::edit_key(int vk)
{
    switch (vk) {
    case VK_TAB:
    case VK_BACK:
    case VK_DELETE:
    case VK_HOME:
    case VK_END:
    case VK_LEFT:
    case VK_RIGHT:
    case VK_UP:
    case VK_DOWN:
        break;
    default:
        return false;
    }
    if (!chat_open) { /* the line takes its keys only once Enter has opened it */
        return true;
    }

    switch (vk) {
    case VK_TAB:
        complete_word();
        break;
    case VK_BACK:
        if (cur_pos && in_len) {
            end_completion(false);
            cur_pos = min(cur_pos, in_len);
            erase_at(--cur_pos);
        }
        break;
    case VK_DELETE:
        if (tabmode) {
            end_completion(false);
        } else if (cur_pos < in_len) {
            erase_at(cur_pos);
        }
        break;
    case VK_HOME:
        cur_pos = 0;
        end_completion(true);
        break;
    case VK_END:
        cur_pos = in_len;
        end_completion(true);
        break;
    case VK_LEFT:
        cur_pos = max(0, cur_pos - 1);
        end_completion(true);
        break;
    case VK_RIGHT:
        cur_pos = min(cur_pos + 1, in_len);
        end_completion(true);
        break;
    case VK_UP:
        show_history(hist_nr + 1);
        break;
    case VK_DOWN:
        show_history(hist_nr - 1);
        break;
    }
    return true;
}

void Chat::send(void)
{
    Settings &s = client().settings;

    chat_open = 0; /* sent (or nothing to send): the next Enter opens it again */
    if (!in_len) {
        return;
    }
    if (tabmode) { /* without the blank after the offered word */
        in_len--;
        end_completion(true);
    }
    input[in_len] = 0;

    memmove(s.history[2], s.history[1], 18 * sizeof(s.history[0]));
    memmove(&s.hist_len[2], &s.hist_len[1], 18 * sizeof(s.hist_len[0]));
    memcpy(s.history[1], input, sizeof(input));
    s.hist_len[1] = in_len;

    in_len = cur_pos = view_pos = hist_nr = 0;
    remember_words(input);
    client().commands.say(input);
}
