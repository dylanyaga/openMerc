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
 * The name filter: the bad names (badnames.txt: parts no character name may
 * contain) and bad words (badwords.txt: parts of what players say that count
 * against them, Character::player_analyser() in do.cpp). One entry per line, every
 * white space removed, entries shorter than 3 characters skipped.
 *
 * One NameFilter belongs to the Game (game().names). Loaded at start-up and
 * by the god command #init.
 */
#ifndef OPENMERC_NAME_FILTER_H
#define OPENMERC_NAME_FILTER_H

#include <string>
#include <vector>

class NameFilter {
  public:
    /* badnames.txt from the current directory; when it is missing, the names
       loaded before stay */
    void load_names(void);
    /* badwords.txt from the current directory; when it is missing, there are
       no bad words */
    void load_words(void);

    /* longer than 15 characters, or contains a bad name (as written: names
       are checked in lower case) */
    bool is_bad_name(const char *name) const;
    /* contains a bad word, in any case; sentences over 250 characters are
       never checked */
    bool is_bad_word(const char *sentence) const;

  private:
    std::vector<std::string> names_;
    std::vector<std::string> words_;
};

#endif
