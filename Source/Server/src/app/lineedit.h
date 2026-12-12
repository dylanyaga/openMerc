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
 * A small line editor for the server console and merc-server attach: the
 * input line stays at the bottom of the terminal while other output
 * (warnings, command replies) is printed above it.
 *
 * Keys: Left/Right, Home/End (also Ctrl+A/E), Backspace/Delete, Ctrl+U/K
 * (delete to start/end), Ctrl+W (word), Ctrl+L (redraw), Up/Down (also
 * Ctrl+P/N) history, Tab completion, Enter, Ctrl+D on an empty line (EOF).
 * Ctrl+C stays a signal. Bytes are edited as single characters (fine for
 * the ASCII the commands use).
 *
 * Not thread safe: the caller serialises feed() and print().
 */
#ifndef OPENMERC_LINEEDIT_H
#define OPENMERC_LINEEDIT_H

#include <functional>
#include <string>
#include <termios.h>
#include <vector>

class LineEditor {
  public:
    /* completions for the word being typed: the whole line so far */
    using Completer = std::function<std::vector<std::string>(const std::string &line)>;

    ~LineEditor()
    {
        stop();
    }

    /* raw mode on the terminal (stdin and stdout must be ttys); false if not */
    bool start(const std::string &prompt, bool colour);
    void stop(); /* restore the terminal */
    bool active() const
    {
        return active_;
    }

    /* typed bytes: complete lines are appended to <lines>; returns false on
	   Ctrl+D on an empty line */
    bool feed(const char *buf, size_t n, std::vector<std::string> &lines);

    /* print <text> (lines, '\n'-terminated) above the input line */
    void print(const std::string &text);

    void set_completer(Completer c)
    {
        completer_ = std::move(c);
    }
    void load_history(const std::string &file);
    void save_history(void) const;

  private:
    void redraw(void) const;
    void hide(void) const;
    void complete(void);
    void history_move(int dir);
    void key(unsigned char c, std::vector<std::string> &lines, bool &eof);

    bool active_ = false;
    bool colour_ = false;
    struct termios orig_{};
    std::string prompt_, buf_;
    size_t pos_ = 0;
    std::vector<std::string> history_;
    size_t hist_ = 0;   /* == history_.size(): the line being typed */
    std::string saved_; /* the line being typed while browsing the history */
    std::string history_file_;
    int esc_ = 0; /* escape sequence state */
    std::string esc_buf_;
    Completer completer_;
};

#endif
