/*
 * The purse (modern layout): a table with a pile of gold and a pile of
 * silver and the amounts the character has. Clicking a pile opens a small
 * window to take an amount of gold and silver onto the mouse cursor, never
 * more than the character has (the server checks too: CL_CMD_INV 2).
 * The classic interface keeps the original coin buttons.
 */
#ifndef OPENMERC_PURSE_H
#define OPENMERC_PURSE_H

void purse_draw(void);                            /* the table (modern) */
int purse_mouse(int x, int y, int state);         /* 1 = the click was the purse's */
void purse_draw_dialog(void);                     /* the window, if open */
int purse_active(void);                           /* the window is open: it takes all input */
void purse_dialog_mouse(int x, int y, int state); /* while open */
void purse_char(int c);                           /* typed characters while open (Enter takes) */
void purse_key(int vk);                           /* keys while open: Esc, Tab, Backspace */

#endif
