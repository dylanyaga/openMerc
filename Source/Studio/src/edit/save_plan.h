/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Saving many files as one step with a backup: every file a save overwrites or deletes is first copied to
   <content>/.studio-backup/<time>/ (same relative paths, plus manifest.txt); if anything fails part way, what was
   already changed is put back. restore_last_backup undoes a whole finished save. */
#ifndef STUDIO_SAVE_PLAN_H
#define STUDIO_SAVE_PLAN_H

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

struct FileOp {
    std::filesystem::path path; /* inside the content folder */
    bool remove = false;        /* delete the file; else write text */
    std::string text;
};

constexpr int BACKUPS_KEPT = 20;

/* runs the operations: nothing is changed unless every file can be written. A remove of a path that is also
   written is ignored. err says what went wrong. */
bool apply_file_ops(const std::filesystem::path &content, const std::vector<FileOp> &ops, std::string &err);

/* puts back the files of the newest backup (and removes what that save created), then drops that backup
   so the next call goes one save further back; what = a line for the status bar. `fits` says of each of its files whether
   it can still be used: nothing is put back if one cannot. */
bool restore_last_backup(const std::filesystem::path &content,
                         const std::function<bool(const std::string &file, std::string &err)> &fits, std::string &what,
                         std::string &err);

/* how many backups exist */
int backup_count(const std::filesystem::path &content);

#endif
