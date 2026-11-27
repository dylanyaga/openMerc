/*
 * The message of the day: up to 130 bytes of mod.txt in the server's
 * directory ("Live long and prosper!" without one), re-read at start-up
 * and every 4096 ticks; every player gets its first 120 bytes at login
 * (SV_MOD1..SV_MOD8). A shorter file leaves the end of a longer one after
 * the NUL, and that is sent too (kept: the client shows up to the NUL).
 *
 * One MessageOfTheDay belongs to the Game (game().motd).
 */
#ifndef OPENMERC_MOTD_H
#define OPENMERC_MOTD_H

class MessageOfTheDay {
  public:
    void load(void);
    /* to player nr's connection */
    void send(int nr) const;

  private:
    char text[256] = {};
};

#endif
