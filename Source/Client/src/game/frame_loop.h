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
 * The client's frame loop: one frame = the named
 * steps below in this order. Everything but `draw` is logic: timers, the
 * commands that are due, the packets received and applied to the world copy.
 * `draw` is the only step that touches the renderer (draw_frame, show_frame). The counters are
 * members, so a
 * test can run single frames on a fake clock (tests/test_frame_loop.cpp).
 */
#ifndef OPENMERC_CLIENT_FRAME_LOOP_H
#define OPENMERC_CLIENT_FRAME_LOOP_H

struct FrameLoop {
    unsigned int t = 0; /* the time the next frame is due (ms) */
    int init = 0;       /* a tick has been applied: the world may be drawn */
    int step = 0;       /* frames since the skip and idle percentages were worked out */
    int skip = 0;       /* frames skipped in that span */
    int skipinrow = 0;  /* frames skipped one after the other (100 in a row force a draw) */
    int lookstep = 0;   /* frames since the last look request */
    int optstep = 0;    /* frames since the user data was sent */
    int xtimer = 0;     /* frames until the autowalk may send its next move */
    int tick_ms = 55;   /* the length of the tick being shown (the clock's step) */
    float pace = 55.0f; /* the same, eased: what the queue asks for changes from tick to tick */
    bool fresh = false; /* a tick was applied in this frame: there is something to move towards */

    void run(void);   /* start(), then frames until the program quits */
    void start(void); /* the skill order, init_done, the clock */
    void frame(void); /* one frame */

    /* the steps of frame(), in order */
    void pump(void);         /* the window's events; the exit countdown */
    void heartbeat(void);    /* every 16th tick: tell the server the tick count */
    void statistics(void);   /* every 17th frame: skip and idle percentages */
    void look_timers(void);  /* the look request, the look text's life, the open shop's refresh */
    void user_data(void);    /* the user data, piece by piece, when it has changed */
    void autowalk(void);     /* the compass squares: a move towards the edge every 4 frames */
    void receive(void);      /* the server's packets; one tick applied to the world copy */
    void shop_timer(void);   /* the shop stays shut for a while after Esc */
    void draw(void);         /* draw and show the frame, or skip it when the clock is behind or nobody sees it */
    void draw_between(void); /* draw() on a display that paces the frames: several, the world moving on in each */
    void clock(void);        /* the next frame's time */

    void send_options(void); /* the character's name and description, in one message */
};

#endif
