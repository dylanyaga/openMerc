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
#include "Common/protocol_codes.h"
#include "Common/envelope.h"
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
#include "Common/legacy_codes.h"

namespace {

/* a renderer that remembers the text and the filled rectangles */
struct RecRenderer : NullRenderer {
    std::vector<std::string> texts;
    std::vector<std::vector<int>> fills; /* x, y, w, h, colour */
    void puttext(int x, int y, int font, const char *text) override
    {
        texts.push_back(std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(font) + " " + text);
    }
    std::vector<std::string> glyphs; /* put_char: "x,y c" */
    void put_char(int x, int y, char, int c) override
    {
        glyphs.push_back(std::to_string(x) + "," + std::to_string(y) + " " + (char)c);
    }
    void fillrect(int x, int y, int w, int h, color_t col) override
    {
        fills.push_back({x, y, w, h, (int)col});
    }
    std::vector<std::vector<int>> stones;  /* stone_rect: stone, x, y, w, h */
    std::vector<std::vector<int>> borders; /* border_rect: border, x, y, w, h */
    void stone_rect(Stone stone, int x, int y, int w, int h) override
    {
        stones.push_back({(int)stone, x, y, w, h});
    }
    void border_rect(Border border, int x, int y, int w, int h) override
    {
        borders.push_back({(int)border, x, y, w, h});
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

/* a framed message as the 16-byte packet it replaced (the commands' tests
   read what the client asked for, whatever the wire form); other bytes stay */
inline std::vector<unsigned char> legacy_form(const unsigned char *b, int len)
{
    std::vector<unsigned char> out(b, b + len);
    merc_Envelope e;

    if (len < (int)ENVELOPE_HEADER || b[0] != CL_PROTO ||
        !envelope_decode(b + ENVELOPE_HEADER, len - ENVELOPE_HEADER, e)) {
        return out;
    }
    out.assign(16, 0);
    auto at = [&](int code, uint32_t x, uint32_t y) {
        out[0] = (unsigned char)code;
        put_u16(out.data() + 1, (short)x);
        put_u32(out.data() + 3, y);
    };
    auto one = [&](int code, uint32_t v) {
        out[0] = (unsigned char)code;
        put_u32(out.data() + 1, v);
    };
    switch (e.which_body) {
    case merc_Envelope_move_tag:
        at(CL_CMD_MOVE, e.body.move.x, e.body.move.y);
        break;
    case merc_Envelope_pickup_tag:
        at(CL_CMD_PICKUP, e.body.pickup.x, e.body.pickup.y);
        break;
    case merc_Envelope_drop_tag:
        at(CL_CMD_DROP, e.body.drop.x, e.body.drop.y);
        break;
    case merc_Envelope_use_tag:
        at(CL_CMD_USE, e.body.use.x, e.body.use.y);
        break;
    case merc_Envelope_turn_tag:
        at(CL_CMD_TURN, e.body.turn.x, e.body.turn.y);
        break;
    case merc_Envelope_look_item_tag:
        at(CL_CMD_LOOK_ITEM, e.body.look_item.x, e.body.look_item.y);
        break;
    case merc_Envelope_attack_tag:
        one(CL_CMD_ATTACK, e.body.attack.cn);
        break;
    case merc_Envelope_give_tag:
        one(CL_CMD_GIVE, e.body.give.cn);
        break;
    case merc_Envelope_look_tag:
        one(CL_CMD_LOOK, e.body.look.cn | (e.body.look.depot ? 0x8000 : 0));
        break;
    case merc_Envelope_auto_look_tag:
        one(CL_CMD_AUTOLOOK, e.body.auto_look.cn | (e.body.auto_look.depot ? 0x8000 : 0));
        break;
    case merc_Envelope_inv_tag:
        out[0] = CL_CMD_INV;
        put_u32(out.data() + 1, e.body.inv.action);
        put_u32(out.data() + 5, e.body.inv.slot);
        put_u32(out.data() + 9, e.body.inv.cn);
        break;
    case merc_Envelope_inv_look_tag:
        at(CL_CMD_INV_LOOK, e.body.inv_look.slot, 0);
        break;
    case merc_Envelope_shop_tag:
        at(CL_CMD_SHOP, e.body.shop.cn | (e.body.shop.depot ? 0x8000 : 0), e.body.shop.slot);
        break;
    case merc_Envelope_stat_tag:
        at(CL_CMD_STAT, e.body.stat.which, e.body.stat.times);
        break;
    case merc_Envelope_skill_tag:
        out[0] = CL_CMD_SKILL;
        put_u32(out.data() + 1, e.body.skill.skill);
        put_u32(out.data() + 5, e.body.skill.cn);
        break;
    case merc_Envelope_mode_tag:
        at(CL_CMD_MODE, e.body.mode.speed, 0);
        break;
    case merc_Envelope_reset_tag:
        at(CL_CMD_RESET, 0, 0);
        break;
    case merc_Envelope_exit_tag:
        one(CL_CMD_EXIT, 0);
        break;
    case merc_Envelope_tick_reply_tag:
        one(CL_CMD_CTICK, e.body.tick_reply.ticker);
        break;
    default:
        return std::vector<unsigned char>(b, b + len);
    }
    return out;
}

struct WithSocket final : Socket {
    std::vector<std::vector<unsigned char>> raw;  /* the bytes as sent */
    std::vector<std::vector<unsigned char>> sent; /* each send, a framed command as its 16-byte form */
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
        raw.emplace_back(b, b + len);
        sent.push_back(legacy_form(b, len));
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
}

} // namespace

#endif
