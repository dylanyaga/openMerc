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
 * The item tooltip's waiting, asking and remembering, and the layout of its
 * box (game/item_tip.h).
 */
#include "core/compat.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

#include "core/common.h"
#include "core/client.h"
#include "Common/sizes.h"
#include "game/item_tip.h"
#include "game/mouse.h"
#include "app/client_root.h"

namespace {

constexpr size_t cache_max = 64;

constexpr int glyph_w = 6;     /* the font's advance */
constexpr int line_h = 11;     /* a line of text */
constexpr int pad = 6;         /* between the text and the frame */
constexpr int wrap_chars = 44; /* the description's line */
constexpr int max_chars = 52;  /* the longest line of the box */
constexpr int offset = 16;     /* the box's distance to the mouse */

/* the fonts: 0 red, 1 yellow, 2 green, 3 blue */
constexpr int red = 0, yellow = 1, green = 2, blue = 3;

std::string cut(const std::string &s, size_t n)
{
    return s.size() <= n ? s : s.substr(0, n - 2) + "..";
}

/* the text in lines of up to n characters, broken at spaces */
std::vector<std::string> wrap(const std::string &text, size_t n)
{
    std::vector<std::string> lines;
    std::string line, word;

    for (size_t k = 0; k <= text.size(); k++) {
        if (k < text.size() && text[k] != ' ') {
            word += text[k];
            continue;
        }
        if (word.empty()) {
            continue;
        }
        if (!line.empty() && line.size() + 1 + word.size() > n) {
            lines.push_back(line);
            line.clear();
        }
        while (word.size() > n) { /* a word longer than a line is cut */
            lines.push_back(word.substr(0, n));
            word.erase(0, n);
        }
        line += (line.empty() ? "" : " ") + word;
        word.clear();
    }
    if (!line.empty()) {
        lines.push_back(line);
    }
    return lines;
}

std::string number(int v, bool signed_form)
{
    char buf[16];

    snprintf(buf, sizeof(buf), signed_form ? "%+d" : "%d", v);
    return buf;
}

} // namespace

const ItemTip::Entry *ItemTip::find(const TipTarget &target) const
{
    for (const Entry &e : cache_) {
        if (e.target == target) {
            return &e;
        }
    }
    return nullptr;
}

void ItemTip::hover(const TipTarget &target, unsigned now)
{
    if (!(target == current_)) {
        current_ = target;
        since_ = now;
    }
    const Entry *known = find(current_);

    const bool answered = known && !known->stale && (known->text.found || now - known->asked < ask_again);
    const bool waiting = pending_ && pending_target_ == current_ && now - asked_ < ask_again;

    if (!current_.valid() || answered || waiting || now - since_ < send_after) {
        return;
    }
    request_++;
    pending_ = true;
    pending_target_ = current_;
    asked_ = now;
    client().commands.describe(current_.place, current_.slot, current_.x, current_.y, current_.cn, current_.depot,
                               request_);
}

void ItemTip::received(const merc_ItemInfo &info)
{
    Entry e;

    if (!pending_ || info.request != request_) {
        return;
    }
    pending_ = false;
    e.target = pending_target_;
    e.asked = asked_;
    e.text.found = info.found;
    if (info.found) {
        e.text.name = info.name;
        e.text.description = info.description;
        e.text.condition = info.condition;
        for (unsigned k = 0; k < info.compare_with_count; k++) {
            e.text.compare_with.push_back(info.compare_with[k]);
        }
        for (unsigned k = 0; k < info.row_count; k++) {
            const merc_InfoRow &r = info.row[k];
            TipRow row;

            row.label = r.label;
            row.required = r.required;
            row.modifier = r.modifier;
            row.active = r.active;
            row.unmet = r.unmet;
            for (unsigned c = 0; c < r.diff_count && c < 2; c++) {
                row.diff[c] = r.diff[c];
            }
            e.text.rows.push_back(row);
        }
    }
    std::erase_if(cache_, [&](const Entry &old) { return old.target == e.target; });
    if (cache_.size() >= cache_max) {
        cache_.clear();
    }
    cache_.push_back(e);
}

void ItemTip::forget(void)
{
    for (Entry &e : cache_) {
        e.stale = true;
    }
    pending_ = false; /* the answer to the question out is dropped; the next frame asks again */
}

const TipText *ItemTip::shown(unsigned now) const
{
    const Entry *e;

    if (!current_.valid() || now - since_ < show_after || !(e = find(current_)) || !e->text.found) {
        return nullptr;
    }
    return &e->text;
}

TipTarget tip_target(void)
{
    const InputState &in = client().input;
    const WorldCopy &w = client().world;
    int n = in.hightlight_sub;
    TipTarget t;

    switch (in.hightlight) {
    case HL_BACKPACK:
        if (n >= 0 && n < MAXINV && w.pl.item[n]) {
            t.place = merc_Describe_Place_BACKPACK;
            t.slot = n;
            t.sprite = (unsigned short)w.pl.item[n];
        }
        break;
    case HL_EQUIPMENT:
        if (n >= 0 && n < MAXWORN && w.pl.worn[n]) {
            t.place = merc_Describe_Place_WORN;
            t.slot = n;
            t.sprite = (unsigned short)w.pl.worn[n];
        }
        break;
    case HL_SHOP:
        if (w.show_shop && n >= 0 && n < MAXSHOP && w.shop.item[n]) {
            t.place = merc_Describe_Place_TRADE;
            t.slot = n;
            t.cn = w.shop.nr & 0x7fff;
            t.depot = (w.shop.nr & 0x8000) != 0;
            t.sprite = w.shop.item[n];
        }
        break;
    case HL_MAP:
        if (const int m = world_item_under(in.mx, in.my); m >= 0) {
            t.place = merc_Describe_Place_GROUND;
            t.x = w.map[m].x;
            t.y = w.map[m].y;
            t.sprite = w.map[m].it_sprite;
        }
        break;
    default:
        break;
    }
    return t;
}

TipLayout tip_layout(const TipText &text, int mx, int my, int cw, int ch)
{
    TipLayout box;
    size_t widest = 0;
    int y = pad;

    auto line = [&](int font, const std::string &s) {
        std::string t = cut(s, max_chars);

        box.ops.push_back({pad, y, font, t});
        widest = std::max(widest, t.size());
        y += line_h;
    };

    line(yellow, text.name);
    for (const std::string &d : wrap(text.description, wrap_chars)) {
        line(blue, d);
    }
    if (!text.condition.empty()) {
        line(green, text.condition);
    }

    if (!text.rows.empty()) {
        size_t columns = std::min<size_t>(text.compare_with.size(), 2);
        bool active = false;
        size_t label_w = 4; /* "Stat" */

        for (const TipRow &r : text.rows) {
            active = active || r.active;
            label_w = std::max(label_w, r.label.size());
        }
        /* the columns in characters: the label, then each number right-aligned in its width */
        const int req_w = 8, mod_w = 8, act_w = 6, diff_w = 5;
        int req_at = (int)label_w + 2, mod_at = req_at + req_w + 1, act_at = mod_at + mod_w + 1;
        int diff_at = active ? act_at + act_w + 1 : act_at;
        int total = diff_at + (int)columns * (diff_w + 1);

        y += line_h / 2;
        auto cell = [&](int at, int width, int font, const std::string &s) {
            box.ops.push_back({pad + (at + width - (int)s.size()) * glyph_w, y, font, s});
        };
        box.ops.push_back({pad, y, blue, "Stat"});
        cell(req_at, req_w, blue, "Required");
        cell(mod_at, mod_w, blue, "Modifier");
        if (active) {
            cell(act_at, act_w, blue, "Active");
        }
        for (size_t c = 0; c < columns; c++) {
            cell(diff_at + (int)c * (diff_w + 1), diff_w, blue, columns == 1 ? "+/-" : (c == 0 ? "+/-L" : "+/-R"));
        }
        y += line_h;
        for (const TipRow &r : text.rows) {
            box.ops.push_back({pad, y, yellow, r.label});
            if (r.required) {
                cell(req_at, req_w, r.unmet ? red : yellow, number(r.required, false));
            }
            if (r.modifier) {
                cell(mod_at, mod_w, r.modifier > 0 ? green : red, number(r.modifier, true));
            }
            if (active && r.active) {
                cell(act_at, act_w, r.active > 0 ? green : red, number(r.active, true));
            }
            for (size_t c = 0; c < columns; c++) {
                cell(diff_at + (int)c * (diff_w + 1), diff_w,
                     r.diff[c] > 0   ? green
                     : r.diff[c] < 0 ? red
                                     : blue,
                     r.diff[c] ? number(r.diff[c], true) : "0");
            }
            y += line_h;
        }
        widest = std::max(widest, (size_t)total);
        for (size_t c = 0; c < columns; c++) { /* what the +/- is against */
            const std::string &name = text.compare_with[c];
            std::string tag = columns == 1 ? "+/-" : (c == 0 ? "+/-L" : "+/-R");

            line(blue, tag + " against " + (name.empty() ? "nothing" : name));
        }
    }

    box.w = 2 * pad + (int)widest * glyph_w;
    box.h = y + pad - (y > pad ? 2 : 0);
    box.x = mx + offset;
    box.y = my + offset + 8;
    if (box.x + box.w > cw) {
        box.x = mx - offset - box.w;
    }
    if (box.y + box.h > ch) {
        box.y = my - offset - box.h;
    }
    box.x = std::max(0, std::min(box.x, cw - box.w));
    box.y = std::max(0, std::min(box.y, ch - box.h));
    for (TipOp &op : box.ops) {
        op.x += box.x;
        op.y += box.y;
    }
    return box;
}
