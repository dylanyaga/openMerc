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
 * Logging in and out: what a connection goes through from its first
 * packet until it plays, and back out.
 *
 * A client asks for a new character (CL_NEWLOGIN: ask_new) or to log one
 * in (CL_LOGIN with its number and passes: ask_existing); either gets a
 * challenge, and the client's answer (CL_CHALLENGE: answer) moves the
 * connection on. Each tick, step() (tick_logins) carries a waiting
 * connection on: it creates the new character or logs the old one in,
 * unless the server is full (the queue: a place by priority, again after
 * 10 seconds), closes a connection 15 seconds after it logged out, and
 * logs out one that said nothing for 60 seconds. check_idle() (after the
 * tick's commands) logs out a connection or player that has been idle
 * too long. log_out() takes a character out of the game for any reason
 * (LO_*); leave() marks its connection as done.
 *
 * One LoginFlow belongs to the Game (game().login); the queue's limit is
 * in game().world.globals (cap, GF_CAP), so it has no state of its own. Needs
 * net/connection.h and core/entity.h (via core/server.h) before it in the
 * files that call it.
 */
#ifndef OPENMERC_LOGIN_FLOW_H
#define OPENMERC_LOGIN_FLOW_H

#include "Common/proto/gen/merc.pb.h"

struct Connection;
class Character;
enum class LoginState : unsigned int; /* (net/connection.h) */

class LoginFlow {
  public:
    /* the login commands (CommandParser): a new character, an existing
	   one, the challenge's answer (were plr_challenge_newlogin,
	   plr_challenge_login, plr_challenge) */
    void ask_new(Connection &c) const;
    void ask_existing(Connection &c) const;
    void answer(Connection &c) const;
    /* the same, from the framed messages: a Hello (what CL_PASSWD, CL_NEWLOGIN
       or CL_LOGIN and CL_CMD_UNIQUE carry together) and the answer to the
       challenge */
    void hello(Connection &c, const merc_Hello &h) const;
    void answer_message(Connection &c, unsigned int answer) const;
    /* the character password (15 characters) and the client's unique id (0:
       assign one) */
    void set_password(Connection &c, const char *text15) const;
    void set_unique(Connection &c, unsigned long long unique) const;

    /* the tick's login step for a connection that isn't playing (was plr_state) */
    void step(Connection &c) const;
    /* after the tick's commands: idle too long? (was plr_idle) */
    void check_idle(Connection &c) const;

    /* take who out of the game (nobody: only the connection; the
	   character's part is Character::log_out); nr is the connection (0:
	   none), reason an LO_ code: the client is told why and the
	   connection closes (was plr_logout) */
    void log_out(Character who, int nr, int reason) const;
    /* connection nr is done: closed 15 s later (was player_exit) */
    void leave(int nr) const;

    /* the full-server queue: at most limit players (0: no limit); who
	   is told (was set_cap) */
    void set_limit(Character who, int limit) const;

    /* new character (was plr_newlogin), existing one (was plr_login): the
       login steps of those states */
    void create_character(Connection &c) const;
    void log_in(Connection &c) const;

  private:
    void ask_existing(Connection &c, int number, unsigned int pass1, unsigned int pass2) const;
    void answer(Connection &c, unsigned int answer, unsigned int version, unsigned int race) const;
    /* who's place in the queue, 0 = may come in (was cap) */
    int queue_place(Character who, Connection &c) const;
};

/* What a connection does in each LoginState (stored on the Connection:
   net/connection.h): one stateless LoginStep per state, found by it
   (login_step(); login_flow.cpp). */
class LoginStep {
  public:
    /* the challenge was answered right (LoginFlow::answer); by default
       logged as unexpected */
    virtual void answered(Connection &c) const;
    /* once a tick while the connection isn't playing, after the timeouts
       (LoginFlow::step); by default nothing */
    virtual void tick(Connection &c) const;

  protected:
    ~LoginStep() = default;
};

/* the step for state; nullptr for a number that is no state */
const LoginStep *login_step(LoginState state);

/* (from the old funcs.h) */
unsigned int xcrypt(unsigned int val);

#endif
