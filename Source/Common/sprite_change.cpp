/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/sprite_change.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

SpriteChange::~SpriteChange()
{
    std::error_code ec;

    for (const std::string &file : waiting_) {
        fs::remove(file, ec);
    }
}

bool SpriteChange::write(const std::string &file, const Save &save)
{
    const std::string path = folder_ + "/" + file, waiting = path + ".tmp";
    std::error_code ec;

    if (!err_.empty() || !fits(file)) {
        return false;
    }
    fs::create_directories(fs::path(path).parent_path(), ec);
    waiting_.push_back(waiting);
    if (!save(waiting, err_)) {
        err_ = err_.empty() ? path + ": it cannot be written" : err_;
        return false;
    }
    steps_.push_back({waiting, path, true});
    return true;
}

bool SpriteChange::write(const std::string &file, const std::string &text)
{
    return write(file, [&text](const std::string &path, std::string &) {
        std::ofstream out(path, std::ios::binary);

        out << text;
        return (bool)out.flush();
    });
}

bool SpriteChange::write_lines(const std::string &sprite, const TomlTable &lines)
{
    const std::string file = sprite_text_file(sprite), path = folder_ + "/" + file;

    if (!lines.empty()) {
        return write(file, sprite_text(lines));
    }
    if (fs::exists(path)) {
        old_.push_back(path + ".old");
        steps_.push_back({path, old_.back(), true});
    }
    return true;
}

/* a folder with a longer name could not be read any more */
bool SpriteChange::fits(const std::string &file)
{
    const std::string name = name_in_file(file.substr(0, file.rfind('.')));

    if (name.size() > SPRITE_NAME_MAX) {
        err_ = name + ": the name is longer than " + std::to_string(SPRITE_NAME_MAX) + " letters";
        return false;
    }
    return true;
}

void SpriteChange::move(const std::string &file, const std::string &to)
{
    fits(to);
    steps_.push_back({folder_ + "/" + file, folder_ + "/" + to, false});
}

std::string SpriteChange::free_path_in_removed(const std::string &file) const
{
    const std::string path = folder_ + "/.removed/" + file;
    std::string free = path;

    for (int n = 2; fs::exists(free); n++) {
        free = path + "." + std::to_string(n);
    }
    return free;
}

void SpriteChange::remove(const std::string &file)
{
    steps_.push_back({folder_ + "/" + file, free_path_in_removed(file), false});
}

bool SpriteChange::rename(const std::string &from, const std::string &to)
{
    std::error_code ec;

    fs::create_directories(fs::path(to).parent_path(), ec);
    fs::rename(from, to, ec);
    if (ec) {
        err_ = to + ": " + ec.message();
        return false;
    }
    done_.push_back({to, from, false});
    return true;
}

bool SpriteChange::finish(std::string &err)
{
    std::error_code ec;
    bool made = err_.empty();

    for (const Step &step : steps_) {
        const bool there = made && fs::exists(step.to, ec);

        if (there && !step.replaces) {
            err_ = step.to + ": there is such a file already";
            made = false;
        }
        if (there && step.replaces) {
            old_.push_back(step.to + ".old");
            made = rename(step.to, old_.back());
        }
        made = made && rename(step.from, step.to);
    }
    if (!made) {
        for (auto back = done_.rbegin(); back != done_.rend(); ++back) {
            fs::rename(back->from, back->to, ec);
        }
        err = err_;
        return false;
    }
    for (const std::string &file : old_) {
        fs::remove(file, ec);
    }
    for (const Step &step : steps_) { /* a folder that has nothing in it any more */
        for (fs::path at = fs::path(step.from).parent_path(); at != fs::path(folder_) && fs::is_empty(at, ec) && !ec;
             at = at.parent_path()) {
            fs::remove(at, ec);
        }
    }
    waiting_.clear();
    return true;
}

std::string sprite_word(const std::string &typed)
{
    std::string word;

    for (const char c : typed) {
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');

        if (letter) {
            word += c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
        } else if (!word.empty() && word.back() != '_' && c != '\'') {
            word += '_';
        }
    }
    while (word.ends_with('_')) {
        word.pop_back();
    }
    return word;
}

std::string sprite_path(const std::string &kind, const std::string &typed)
{
    std::stringstream words(typed);
    std::string path, word;

    while (std::getline(words, word, '/')) {
        word = sprite_word(word);
        path += (path.empty() || word.empty() ? "" : "/") + word;
    }
    return path.empty() ? "" : kind + path;
}

static bool is_sprite(const SpriteBook &book, const std::string &name)
{
    return std::ranges::find(book.sprites(), name, &NamedSprite::name) != book.sprites().end();
}

std::string free_sprite_name(const SpriteBook &book, const std::string &name)
{
    std::string free = name;

    for (int n = 2; is_sprite(book, free); n++) {
        free = name + "_" + std::to_string(n);
    }
    return free;
}

bool is_picture_of(const std::string &picture, const std::string &sprite)
{
    return picture == sprite || picture.starts_with(sprite + ".");
}

namespace {

/* the files of its own, with their endings: what it takes from its base is not among them */
std::vector<std::string> files_of(const NumberedSprites &sprites, const NamedSprite &s)
{
    std::vector<std::string> files;

    for (int i = s.first; i < s.first + s.count && s.set.empty(); i++) {
        files.push_back(sprites.book().pictures()[(size_t)i].file);
    }
    files.insert(files.end(), s.set.begin(), s.set.end());
    std::erase_if(files,
                  [&s](const std::string &f) { return !is_picture_of(f, s.name) && !f.starts_with(s.name + "/"); });
    for (std::string &f : files) {
        f += ".png";
    }
    if (fs::exists(sprites.folder() + "/" + sprite_text_file(s.name))) {
        files.push_back(sprite_text_file(s.name));
    }
    return files;
}

/* the lines of a sprite that name another one or its pictures */
bool names_a_sprite(const std::string &key, const std::string &value, const std::string &sprite)
{
    return key == "variant_of" ? value == sprite
                               : (key == "low" || key.ends_with(".low")) && is_picture_of(value, sprite);
}

} // namespace

bool rename_sprite(const NumberedSprites &sprites, const std::string &from, const std::string &to, std::string &err)
{
    const std::vector<NamedSprite> &all = sprites.book().sprites();
    const auto sprite = std::ranges::find(all, from, &NamedSprite::name);
    const std::string kind = from.substr(0, from.find('/') + 1);

    if (sprite == all.end() || is_sprite(sprites.book(), to)) {
        err = sprite == all.end() ? "There is no sprite " + from : "There is a sprite " + to + " already";
        return false;
    }
    if (!to.starts_with(kind) || sprite_text_file(to) == kind + ".toml" ||
        !std::ranges::all_of(
                to, [](char c) { return c == '/' || c == '_' || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }) ||
        to.find("//") != std::string::npos || to.ends_with('/')) {
        err = "A name has small letters, digits and _, with / between folders";
        return false;
    }
    if (kind == "characters/" && to.find('/', kind.size()) != std::string::npos) {
        err = "A character's folder lies in no other";
        return false;
    }
    SpriteChange change(sprites.folder());

    for (const std::string &file : files_of(sprites, *sprite)) {
        change.move(file, file == sprite_text_file(from) ? sprite_text_file(to) : to + file.substr(from.size()));
    }
    for (const NamedSprite &other : all) {
        TomlTable lines = other.own;
        bool changed = false;

        for (auto &[key, value] : lines) {
            if (names_a_sprite(key, value.string, from)) {
                value.string = to + value.string.substr(from.size());
                changed = true;
            }
        }
        if (changed && !change.write(sprite_text_file(other.name == from ? to : other.name), sprite_text(lines))) {
            break;
        }
    }
    std::map<int, std::string> names = sprites.names();

    for (auto &[number, name] : names) {
        if (is_picture_of(name, from)) {
            name = to + name.substr(from.size());
        }
    }
    change.write(SPRITE_NUMBERS_FILE, sprite_numbers_text(names));
    return change.finish(err);
}

bool remove_sprite(const NumberedSprites &sprites, const std::string &name, std::string &err)
{
    const std::vector<NamedSprite> &all = sprites.book().sprites();
    const auto sprite = std::ranges::find(all, name, &NamedSprite::name);

    if (sprite == all.end()) {
        err = "There is no sprite " + name;
        return false;
    }
    for (const NamedSprite &other : all) {
        for (const auto &[key, value] : other.own) {
            if (other.name != name && names_a_sprite(key, value.string, name)) {
                err = other.name + " needs it";
                return false;
            }
        }
    }
    std::map<int, std::string> names = sprites.names();
    SpriteChange change(sprites.folder());

    std::erase_if(names, [&name](const auto &line) { return is_picture_of(line.second, name); });
    change.write(SPRITE_NUMBERS_FILE, sprite_numbers_text(names));
    for (const std::string &file : files_of(sprites, *sprite)) {
        change.remove(file);
    }
    return change.finish(err);
}
