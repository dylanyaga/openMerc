/*
 * The world's built content as text files (Phase 5, D1): merc-server
 * dump-content / load-content, for review and diffs in git, and what a
 * new world is made from (merc-server init). The database stays what the
 * server runs on; these are a copy that can be edited and loaded back
 * (server stopped, through the storage).
 *
 * <dir>/ (default content/):
 *   char_templates/NNNN-<name>.toml   every template in use (used != 0)
 *   item_templates/NNNN-<name>.toml
 *   items/NNNNNN-<name>.toml          the placed items: in use, not carried,
 *                                     on the map (doors, chests, torches,
 *                                     signs; also what players dropped)
 *   map/CC-RR.toml                    per 32x32 chunk: sprite, fsprite and
 *                                     flags (bits 0-31, the built-in ones;
 *                                     the effects' bits 32+ are not content)
 * A file's number is what counts; the name after it is for people. Every
 * field of a record is a key (TOML, toml.h); strings are written whole, so
 * the leftover bytes after the NUL show as \u0000... and survive.
 *
 * load-content takes the files as the content: a template without a file
 * is deleted (used = 0, as the web editor does), a new file creates one; a
 * placed item without a file is removed, a new or moved one is put on its
 * tile; map chunks without a file have empty built layers. Everything is
 * checked before anything changes. dump then load changes nothing.
 */
#ifndef OPENMERC_CONTENT_H
#define OPENMERC_CONTENT_H

/* merc-server dump-content [dir] / load-content [dir] */
int cmd_dump_content(const char *dir);
int cmd_load_content(const char *dir);

#endif
