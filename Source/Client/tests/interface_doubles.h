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
 * Test doubles for the interface tests: a renderer that remembers what it was
 * asked to draw, a socket and a sound that record, and the modern layout set
 * up as the main loop does.
 */
#ifndef OPENMERC_INTERFACE_DOUBLES_H
#define OPENMERC_INTERFACE_DOUBLES_H

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core/compat.h"
#include "core/common.h"
#include "core/client.h"
#include "Common/packet.h"
#include "platform/platform.h"
#include "platform/socket.h"
#include "platform/sound.h"
#include "gfx/render.h"
#include "null_renderer.h"
#include "game/layout.h"
#include "game/spells.h"
#include "game/autowalk.h"
#include "game/log_scroll.h"
#include "game/purse.h"
#include "game/panel.h"
#include "app/app.h"
#include "app/client_root.h"

namespace {

/* a renderer that remembers the text and the filled rectangles */
struct RecRenderer : NullRenderer {
    std::vector<std::string> texts;
    std::vector<std::vector<int>> fills; /* x, y, w, h, colour */
    void puttext(int x, int y, int font, const char *text) override
    {
        texts.push_back(std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(font) + " " + text);
    }
    void fillrect(int x, int y, int w, int h, unsigned short col) override
    {
        fills.push_back({x, y, w, h, col});
    }
    std::vector<std::vector<int>> sprites; /* copyspritex: sprite, x, y, effect */
    void copyspritex(int nr, int x, int y, int effect) override
    {
        sprites.push_back({nr, x, y, effect});
    }
    bool filled_with(int col) const
    {
        for (const auto &f : fills) {
            if (f[4] == col) {
                return true;
            }
        }
        return false;
    }
    bool said(const std::string &s) const
    {
        for (const std::string &t : texts) {
            if (t == s) {
                return true;
            }
        }
        return false;
    }
};

/* installs a RecRenderer as the app's renderer, puts the old one back */
struct WithRenderer : RecRenderer {
    Renderer *old = app().renderer;
    WithRenderer()
    {
        app().renderer = this;
    }
    ~WithRenderer()
    {
        app().renderer = old;
    }
};

struct WithSocket final : Socket {
    std::vector<std::vector<unsigned char>> sent;
    WithSocket()
    {
        app().socket = this;
    }
    ~WithSocket() override
    {
        app().socket = nullptr;
    }
    int init(void) override
    {
        return 0;
    }
    int parse_ip(const char *, uint32_t *a) override
    {
        *a = 0;
        return 0;
    }
    int lookup(const char *, uint32_t *a) override
    {
        *a = 0;
        return 0;
    }
    int connect(uint32_t, int) override
    {
        return 0;
    }
    int send(const void *buf, int len) override
    {
        const unsigned char *b = (const unsigned char *)buf;
        sent.emplace_back(b, b + len);
        return len;
    }
    int recv(void *, int) override
    {
        return again;
    }
    int last_error(void) override
    {
        return 0;
    }
    void set_nonblocking(void) override
    {}
    void close(void) override
    {}
};

struct WithSound final : Sound {
    int played = 0;
    WithSound()
    {
        app().sound = this;
    }
    ~WithSound() override
    {
        app().sound = nullptr;
    }
    int init(void) override
    {
        return 0;
    }
    int play(const char *, int, int) override
    {
        played++;
        return 0;
    }
};

[[maybe_unused]] void modern(int w = 1920, int h = 1080)
{
    client().layout = Layout{};
    layout_modern(w, h);
    client().layout.world = {300, 0, w - 330 - 300, h - 280}; /* the main loop sets this from the layout */
}

} // namespace

#endif
