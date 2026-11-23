/*
 * Panels of the modern layout that the classic interface does not have:
 * the active spells with the time they have left, and the autowalk compass.
 */
#ifndef OPENMERC_PANELS_H
#define OPENMERC_PANELS_H

void spells_draw(void);                      /* the active spells (modern) */
void autowalk_draw(void);                    /* the compass's arrows (modern) */
int autowalk_mouse(int x, int y, int state); /* 1 = the click was the compass's */

/* the estimated time left of spell slot n in ticks, -1 = not known yet */
int spell_ticks_left(int n);

#endif
