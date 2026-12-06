/*
 * MiscAction (game/actions/action.h).
 */
#ifndef OPENMERC_ACTIONS_MISC_MISC_ACTION_H
#define OPENMERC_ACTIONS_MISC_MISC_ACTION_H

#include "game/actions/action.h"

/* the misc actions that start the same way (act.cpp): not for a simple
   character, some not while it can't flee; each keeps its own order of the
   checks (can_flee() changes the character) */
class MiscAction : public Action {
  public:
    void start(Character cn) const final;

  protected:
    ~MiscAction() = default;
    /* its code (ACT_*) */
    virtual int code() const = 0;
    /* a simple character is refused before the error state is cleared */
    virtual bool simple_first() const
    {
        return true;
    }
    /* after clearing it, one that can't flee (or is simple) is refused */
    virtual bool needs_flee() const
    {
        return false;
    }
};

#endif
