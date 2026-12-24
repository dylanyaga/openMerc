/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The riddlers and the rows of switches of the labyrinth (game/npc/lab9.h). */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "core/server.h"
#include "game/items/item_data.h"
#include "core/helper.h"
#include "core/entity.h"
#include "app/game.h"
#include "game/items/items.h"
#include "app/game_log.h"

/* where the rows of switches stand, one switch below the other, and their doors */
static const struct bank {
    int x1;
    int y1;
    int temp;
    int doorx;
    int doory;
} banks[SWITCH_ROWS] = {{23, 707, 1047, 23, 720},
                        {23, 727, 1069, 23, 741},
                        {23, 747, 1076, 23, 761},
                        {23, 767, 1084, 31, 781},
                        {23, 787, 1088, 19, 803}};

bool is_riddler(Character npc)
{
    return npc->npc.know_area >= RIDDLER_FIRST && npc->npc.know_area < RIDDLER_FIRST + RIDDLER_COUNT;
}

/* Called by Character::say() to check for a spoken riddle answer.
   This does not fit in very well with Character::hear() (game/npc/conversation.cpp). */
bool Riddles::hear(Character speaker, const char *text)
{
    int m;
    char word[41]; /* was [40]: a word of 40 letters wrote its NUL past the end */
    int riddler, idx, found;

    // is the speaker a player?
    if (!Character(speaker.nr()).is_player()) {
        return false;
    }

    // does the riddler exist?
    riddler = speaker->player.riddler;
    if (!(Character(riddler).sane() && !Character(riddler).is_player())) {
        speaker->player.riddler = 0;
        return false;
    }

    // is the riddler a certified riddler?
    if (!is_riddler(Character(riddler))) {
        speaker->player.riddler = 0;
        return false;
    }

    // does the riddler remember the guesser?
    idx = Character(riddler)->npc.know_area - RIDDLER_FIRST;
    if (guesser_[idx] != speaker.nr()) {
        speaker->player.riddler = 0;
        return false;
    }

    // does the player see the riddler?
    if (!speaker.sees(Character(riddler))) {
        return false;
    }

    const Riddler &place = game().knowledge.riddlers[idx];
    const Riddle &riddle = place.riddles[(size_t)riddle_no_[idx] - 1];
    found = 0;

    // break his saying into words (copied from Character::say())
    while (1) {
        m = 0;
        while (isalnum((unsigned char)*text) && m < 40) {
            word[m++] = *text++;
        }
        word[m] = 0;
        // check if the word matches any solution text
        if (std::any_of(riddle.solutions.begin(), riddle.solutions.end(),
                        [&word](const std::string &s) { return !strcasecmp(word, s.c_str()); })) {
            found = 1;
            break;
        }
        while (*text && !isalnum((unsigned char)*text)) {
            text++;
        }
        if (!*text) {
            break;
        }
    }

    if (found) {
        Character(riddler).speak("That's absolutely correct, %s! "
                                 "For solving my riddle, I will advance you in your quest. "
                                 "Close your eyes and...\n",
                                 speaker->name);
        if (speaker.transfer_to(place.x, place.y)) {
            guesser_[idx] = 0;
            speaker->player.riddler = 0;
        } else {
            Character(riddler).speak("Oops! Something went wrong. Please try again a bit later.\n");
        }
        return true;
    } else {
        attempts_[idx]--;
        if (attempts_[idx] > 0) {
            Character(riddler).speak("Sorry, that's not right. You have %d more attempt%s!", attempts_[idx],
                                     (attempts_[idx] == 1) ? "" : "s");
        } else {
            Character(riddler).speak(
                    "Sorry, that's not right. Now you'll have to bring me the book again to start over!\n");
            guesser_[idx] = 0;
            speaker->player.riddler = 0;
        }
        return false;
    }
}

/* the riddler asks the player a question chosen at random from his
   area of knowledge. */
void Riddles::pose(Character riddler_ch, Character guesser_ch)
{
    int riddler = riddler_ch.nr(), co = guesser_ch.nr();
    int idx;
    int rno; // riddle number

    idx = riddler_ch->npc.know_area - RIDDLER_FIRST;
    const std::vector<Riddle> &riddles = game().knowledge.riddlers[idx].riddles;

    if (riddles.empty()) {
        riddler_ch.speak("I know no riddle.");
        return;
    }
    rno = 1 + RANDOM((int)riddles.size());
    guesser_[idx] = co;
    riddle_no_[idx] = rno;
    timeout_[idx] = RIDDLE_TIMEOUT;
    attempts_[idx] = RIDDLE_ATTEMPTS;
    Character(riddler).speak("Here is a riddle. You have 3 minutes and %d attempts to say the correct answer.\n",
                             attempts_[idx]);
    for (const std::string &line : riddles[(size_t)rno - 1].lines) {
        riddler_ch.speak("%s", line.c_str());
    }
    Character(co)->player.riddler = riddler;
}

Character Riddles::guesser(Character riddler) const
{
    return Character(guesser_[riddler->npc.know_area - RIDDLER_FIRST]);
}

void Riddles::count_down(Character riddler)
{
    if (!is_riddler(riddler)) {
        return;
    }

    int idx = riddler->npc.know_area - RIDDLER_FIRST;

    if (timeout_[idx] > 0) {
        if (--timeout_[idx] <= 0) {
            // Guesser forgets riddler
            Character guesser(guesser_[idx]);
            if (guesser.sane() && guesser.is_player()) {
                guesser->player.riddler = 0;
                guesser.log(1, "%s tells you: Too late! Too late! Try again some time.\n", riddler->name);
            }
            guesser_[idx] = 0;
        }
    }
}

bool Riddles::check_door(int bankno)
{
    int bankidx, n, x, y, t, m, q, in, correct, temp, flags;

    if ((bankno < 1) || (bankno > SWITCH_ROWS)) {
        xlog("lab9_check_door(): panic: bad bank number!!");
        return false;
    }
    bankidx = bankno - 1;

    x = banks[bankidx].x1;
    y = banks[bankidx].y1;
    t = banks[bankidx].temp;

    const std::vector<SwitchNote> &notes = game().knowledge.notes[bankidx];

    // Check all switches in bank for correct setting
    correct = 1;
    for (n = 0; n < SWITCHES_IN_ROW; n++) {
        m = XY2M(x, y);
        in = Tile(m)->it;
        if (!in || (Item(in)->temp != t)) {
            xlog("lab9_check_door(): panic: no switch at %d!!", m);
            return false;
        }
        q = questions_[bankidx][n];
        if (q < 1 || q > (int)notes.size() || (Lab9SwitchData(Item(in)).state() == 0) != notes[(size_t)q - 1].is_true) {
            correct = 0;
        }
        y++;
    }
    m = XY2M(banks[bankidx].doorx, banks[bankidx].doory);
    in = Tile(m)->it;
    if (!in) {
        xlog("lab9_check_door(): panic: no door at %d!!", m);
        return false;
    }
    if (correct) {
        if (!Item(in)->active) // open door
        {
            Lab9DoorData(Item(in)).set_closed(0);
            Item(in)->active = Item(in)->duration;
            Item(in)->flags &= ~(IF_MOVEBLOCK | IF_SIGHTBLOCK);
            game().map.area_sound(Character(), Character(), Item(in)->x, Item(in)->y, 10);
            game().visibility.reset_go(Item(in)->x, Item(in)->y);
            game().map.add_lights(Item(in)->x, Item(in)->y);
        }
        return true;
    } else {
        if (!correct && Item(in)->active) // close door
        {
            Lab9DoorData(Item(in)).set_closed(1);
            Item(in)->active = 0;
            temp = Item(in)->temp;
            flags = ItemTemplate(temp)->flags & IF_SIGHTBLOCK;
            Item(in)->flags |= IF_MOVEBLOCK | flags;
            game().map.area_sound(Character(), Character(), Item(in)->x, Item(in)->y, 10);
            game().visibility.reset_go(Item(in)->x, Item(in)->y);
            game().map.add_lights(Item(in)->x, Item(in)->y);
        }
        return false;
    }
}

/* Reset a given numbered switch bank */
void Riddles::reset_bank(int bankno, bool closedoor)
{
    int bankidx, x, y, t, n, q, m, in, unique, j, door;

    xlog("lab9: reset bank #%d", bankno);
    if ((bankno < 1) || (bankno > SWITCH_ROWS)) {
        xlog("lab9_reset_bank(): panic: bad bank number!!");
        return;
    }

    bankidx = bankno - 1;
    x = banks[bankidx].x1;
    y = banks[bankidx].y1;
    t = banks[bankidx].temp;

    const std::vector<SwitchNote> &notes = game().knowledge.notes[bankidx];

    if (notes.size() < SWITCHES_IN_ROW) {
        xlog("lab9: there are no notes for the switches of row %d", bankno); /* a world without content/knowledge */
        return;
    }

    // Reset switches and build description from random question
    for (n = 0; n < SWITCHES_IN_ROW; n++) {
        m = XY2M(x, y);
        in = Tile(m)->it;
        if (!in || (Item(in)->temp != t)) {
            xlog("reset_bank_at(): panic: no switch at %d!!", m);
            return;
        }
        Lab9SwitchData(Item(in)).set_state(1);
        Item(in)->active = 0;
        do {
            q = 1 + RANDOM((int)notes.size());
            questions_[bankidx][n] = q;
            unique = 1;
            for (j = 0; j < n; j++) {
                if (questions_[bankidx][j] == q) {
                    unique = 0;
                }
            }
        } while (!unique);
        format_text(Item(in)->description,
                    "It looks like a switch. Attached near the bottom is a note that reads: %s\n",
                    notes[(size_t)q - 1].text.c_str());
        y++;
    }
    m = XY2M(banks[bankidx].doorx, banks[bankidx].doory);
    door = Tile(m)->it;
    if (closedoor) {
        (void)item_kind(IDR_LAB9DOOR).use(Character(), Item(door));
    }
}

/* initialize things with a reset of all switch banks */
void Riddles::init(void)
{
    int n;

    for (n = 1; n <= SWITCH_ROWS; n++) {
        reset_bank(n, true);
    }
}
