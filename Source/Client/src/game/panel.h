/*
 * A panel of the game screen, as two parts that never mix: what a click on it
 * means (state and commands, no drawing) and how it looks (reads the state,
 * draws through app().renderer). Each panel is one const object; its place is
 * client().layout.panels[id], not part of the object. A later renderer that
 * draws on a GPU replaces only the draw parts.
 */
#ifndef OPENMERC_PANEL_H
#define OPENMERC_PANEL_H

struct Panel {
    int id;                                /* UI_* of layout.h: whose rectangle it uses */
    int (*mouse)(int x, int y, int state); /* 1 = the click was this panel's; sets the cursor and highlight */
    void (*draw)(void);                    /* the panel's picture on the world's canvas */
};

#endif
