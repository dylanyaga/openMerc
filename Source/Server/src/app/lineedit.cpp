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
 * The console line editor (see lineedit.h).
 */
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

#include "app/lineedit.h"

#define HISTORY_MAX 200

static void put(const std::string &s)
{
    size_t off = 0;

    while (off < s.size()) {
        ssize_t n = write(1, s.data() + off, s.size() - off);

        if (n <= 0) {
            return;
        }
        off += (size_t)n;
    }
}

bool LineEditor::start(const std::string &prompt, bool colour)
{
    struct termios raw;

    if (active_ || !isatty(0) || !isatty(1) || tcgetattr(0, &orig_)) {
        return active_;
    }
    raw = orig_;
    raw.c_lflag &= ~(ICANON | ECHO | IEXTEN); /* ISIG stays: Ctrl+C still stops the server */
    raw.c_iflag &= ~(IXON | ICRNL);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(0, TCSAFLUSH, &raw)) {
        return false;
    }
    prompt_ = prompt;
    colour_ = colour;
    active_ = true;
    redraw();
    return true;
}

void LineEditor::stop()
{
    if (!active_) {
        return;
    }
    hide();
    tcsetattr(0, TCSAFLUSH, &orig_);
    active_ = false;
}

void LineEditor::hide() const
{
    put("\r\x1b[K");
}

void LineEditor::redraw() const
{
    std::string s = "\r";

    s += colour_ ? "\x1b[1m" + prompt_ + "\x1b[0m" : prompt_;
    s += buf_ + "\x1b[K\r";
    if (prompt_.size() + pos_) {
        s += "\x1b[" + std::to_string(prompt_.size() + pos_) + "C";
    }
    put(s);
}

void LineEditor::print(const std::string &text)
{
    if (!active_) {
        put(text);
        return;
    }
    hide();
    put(text);
    redraw();
}

void LineEditor::load_history(const std::string &file)
{
    FILE *f = fopen(file.c_str(), "r");
    char line[1024];

    history_file_ = file;
    history_.clear();
    if (f) {
        while (fgets(line, sizeof(line), f)) {
            line[strcspn(line, "\r\n")] = 0;
            if (*line) {
                history_.push_back(line);
            }
        }
        fclose(f);
    }
    if (history_.size() > HISTORY_MAX) {
        history_.erase(history_.begin(), history_.end() - HISTORY_MAX);
    }
    hist_ = history_.size();
}

void LineEditor::save_history(void) const
{
    int fd;
    FILE *f;

    if (history_file_.empty()) {
        return;
    }
    fd = open(history_file_.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd == -1 || !(f = fdopen(fd, "w"))) {
        if (fd != -1) {
            close(fd);
        }
        return;
    }
    for (const std::string &l : history_) {
        fprintf(f, "%s\n", l.c_str());
    }
    fclose(f);
}

void LineEditor::history_move(int dir)
{
    if (history_.empty()) {
        return;
    }
    if (hist_ == history_.size()) {
        saved_ = buf_;
    }
    if (dir < 0 && hist_ > 0) {
        hist_--;
    } else if (dir > 0 && hist_ < history_.size()) {
        hist_++;
    }
    buf_ = hist_ == history_.size() ? saved_ : history_[hist_];
    pos_ = buf_.size();
}

void LineEditor::complete(void)
{
    std::vector<std::string> all;
    size_t start = pos_;
    std::string common, list;

    if (!completer_) {
        return;
    }
    while (start > 0 && buf_[start - 1] != ' ') {
        start--; /* the word being completed */
    }
    all = completer_(buf_.substr(0, pos_));
    if (all.empty()) {
        return;
    }
    if (all.size() == 1) {
        buf_.replace(start, pos_ - start, all[0] + " ");
        pos_ = start + all[0].size() + 1;
        return;
    }
    /* several: extend to what they share, and show them */
    common = all[0];
    for (const std::string &a : all) {
        size_t n = 0;

        while (n < common.size() && n < a.size() && tolower((unsigned char)common[n]) == tolower((unsigned char)a[n])) {
            n++;
        }
        common.resize(n);
        list += a + "  ";
    }
    if (common.size() > pos_ - start) {
        buf_.replace(start, pos_ - start, common);
        pos_ = start + common.size();
    }
    hide();
    put(list + "\n");
}

void LineEditor::key(unsigned char c, std::vector<std::string> &lines, bool &eof)
{
    /* escape sequences: ESC [ X, ESC [ n ~, ESC O X */
    if (esc_) {
        esc_buf_ += (char)c;
        if (esc_ == 1) {
            esc_ = (c == '[' || c == 'O') ? 2 : 0;
            return;
        }
        if (c >= '0' && c <= '9') {
            return;
        }
        esc_ = 0;
        if (esc_buf_ == "[A" || esc_buf_ == "OA") {
            history_move(-1);
        } else if (esc_buf_ == "[B" || esc_buf_ == "OB") {
            history_move(1);
        } else if ((esc_buf_ == "[C" || esc_buf_ == "OC") && pos_ < buf_.size()) {
            pos_++;
        } else if ((esc_buf_ == "[D" || esc_buf_ == "OD") && pos_ > 0) {
            pos_--;
        } else if (esc_buf_ == "[H" || esc_buf_ == "OH" || esc_buf_ == "[1~") {
            pos_ = 0;
        } else if (esc_buf_ == "[F" || esc_buf_ == "OF" || esc_buf_ == "[4~") {
            pos_ = buf_.size();
        } else if (esc_buf_ == "[3~" && pos_ < buf_.size()) {
            buf_.erase(pos_, 1);
        }
        return;
    }

    switch (c) {
    case 27:
        esc_ = 1;
        esc_buf_.clear();
        return;
    case '\r':
    case '\n':
        hide();
        put((colour_ ? "\x1b[2m" + prompt_ + buf_ + "\x1b[0m" : prompt_ + buf_) + "\n");
        lines.push_back(buf_);
        while (!buf_.empty() && buf_.back() == ' ') {
            buf_.pop_back(); /* "help " after Tab: history keeps "help" */
        }
        if (!buf_.empty() && (history_.empty() || history_.back() != buf_)) {
            history_.push_back(buf_);
            if (history_.size() > HISTORY_MAX) {
                history_.erase(history_.begin());
            }
            save_history();
        }
        hist_ = history_.size();
        buf_.clear();
        pos_ = 0;
        return;
    case 127:
    case 8:
        if (pos_ > 0) {
            buf_.erase(--pos_, 1);
        }
        return;
    case 1:
        pos_ = 0;
        return; /* Ctrl+A */
    case 5:
        pos_ = buf_.size();
        return; /* Ctrl+E */
    case 2:
        if (pos_ > 0) {
            pos_--;
        }
        return; /* Ctrl+B */
    case 6:
        if (pos_ < buf_.size()) {
            pos_++;
        }
        return; /* Ctrl+F */
    case 21:
        buf_.erase(0, pos_);
        pos_ = 0;
        return; /* Ctrl+U */
    case 11:
        buf_.erase(pos_);
        return; /* Ctrl+K */
    case 16:
        history_move(-1);
        return; /* Ctrl+P */
    case 14:
        history_move(1);
        return; /* Ctrl+N */
    case 12:
        put("\x1b[H\x1b[2J");
        return; /* Ctrl+L */
    case 9:
        complete();
        return;
    case 23: /* Ctrl+W */
    {
        size_t p = pos_;

        while (p > 0 && buf_[p - 1] == ' ') {
            p--;
        }
        while (p > 0 && buf_[p - 1] != ' ') {
            p--;
        }
        buf_.erase(p, pos_ - p);
        pos_ = p;
        return;
    }
    case 4: /* Ctrl+D */
        if (buf_.empty()) {
            eof = true;
        } else if (pos_ < buf_.size()) {
            buf_.erase(pos_, 1);
        }
        return;
    default:
        if (c >= 32) {
            buf_.insert(pos_++, 1, (char)c);
        }
    }
}

bool LineEditor::feed(const char *buf, size_t n, std::vector<std::string> &lines)
{
    bool eof = false;

    for (size_t i = 0; i < n; i++) {
        key((unsigned char)buf[i], lines, eof);
    }
    if (active_) {
        redraw();
    }
    return !eof;
}
