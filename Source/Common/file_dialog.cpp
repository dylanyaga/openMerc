/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "Common/file_dialog.h"

#include <algorithm>
#include <mutex>

struct FileDialog::Answer {
    std::mutex lock;
    std::vector<std::string> paths;
    bool fresh = false;
};

FileDialog::FileDialog() : answer(std::make_shared<Answer>())
{}

void *FileDialog::new_ticket() const
{
    return new std::shared_ptr<Answer>(answer);
}

void FileDialog::png_files(SDL_Window *window, bool many)
{
    static const SDL_DialogFileFilter png[] = {{"PNG pictures", "png"}};

    SDL_ShowOpenFileDialog(done, new_ticket(), window, png, 1, nullptr, many);
}

void FileDialog::folder(SDL_Window *window)
{
    SDL_ShowOpenFolderDialog(done, new_ticket(), window, nullptr, false);
}

void FileDialog::save(SDL_Window *window, const std::string &name)
{
    SDL_ShowSaveFileDialog(done, new_ticket(), window, nullptr, 0, name.c_str());
}

void SDLCALL FileDialog::done(void *ticket, const char *const *list, int)
{
    const std::unique_ptr<std::shared_ptr<Answer>> to(static_cast<std::shared_ptr<Answer> *>(ticket));

    if (!list || !list[0]) {
        return;
    }
    std::lock_guard<std::mutex> guard((*to)->lock);

    (*to)->paths.clear();
    for (int i = 0; list[i]; i++) {
        (*to)->paths.push_back(list[i]);
    }
    std::sort((*to)->paths.begin(), (*to)->paths.end());
    (*to)->fresh = true;
}

bool FileDialog::chosen(std::vector<std::string> &paths)
{
    std::lock_guard<std::mutex> guard(answer->lock);

    if (!answer->fresh) {
        return false;
    }
    answer->fresh = false;
    paths = answer->paths;
    return true;
}
