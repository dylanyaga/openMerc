/*
 * merc-server dump-content [dir] / load-content [dir]
 * (content_commands.cpp; the files and the work: storage/content.h).
 */
#ifndef OPENMERC_CONTENT_COMMANDS_H
#define OPENMERC_CONTENT_COMMANDS_H

int cmd_dump_content(const char *dir);
int cmd_load_content(const char *dir);

#endif
