/*
 * Things players do by command (do.cpp): the Character methods say, shout,
 * speak, toggle_afk, ... are declared in core/entity/character/character.h; this is
 * the one free function.
 */
#ifndef OPENMERC_DO_H
#define OPENMERC_DO_H

/* a character number from a command argument: digits are the number, else
   the character so named (Character::find), none 0 */
int dbatoi(const char *text);

#endif
