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

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "doctest.h"
#include "core/compat.h"
#include "core/common.h"
#include "core/client.h"
#include "Common/packet.h"
#include "Common/protocol_codes.h"
#include "Common/envelope.h"
#include "net/commands.h"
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
    bool visible = false; /* draw_frame draws only on a visible window */
    int isvisible(void) override
    {
        return visible;
    }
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
    std::vector<std::vector<int>> sprites;   /* icon: sprite, x, y, effect */
    std::vector<std::vector<int>> portraits; /* the larger ones: sprite, x, y, scale */
    void icon(int nr, int x, int y, unsigned int effect, int scale) override
    {
        if (scale == 1) {
            sprites.push_back({nr, x, y, (int)effect});
        } else {
            portraits.push_back({nr, x, y, scale});
        }
    }
    struct Styled {
        int x, y, next;
        std::string text;
        TextStyle style;
    };
    std::vector<Styled> styled; /* styled_text, put together again from its glyphs */
    void styled_char(int x, int y, int, int c, const TextStyle &style) override
    {
        if (styled.empty() || styled.back().y != y || styled.back().next != x) {
            styled.push_back({x, y, x, "", style});
        }
        styled.back().text += (char)c;
        styled.back().next = x + 6 * style.scale;
    }
    std::vector<std::vector<int>> bars, boxes; /* showbar, showbox: x, y, w, h, colour */
    void showbar(int x, int y, int w, int h, color_t col) override
    {
        bars.push_back({x, y, w, h, (int)col});
    }
    void showbox(int x, int y, int w, int h, color_t col) override
    {
        boxes.push_back({x, y, w, h, (int)col});
    }
    void forget()
    {
        const bool was_visible = visible;

        static_cast<RecRenderer &>(*this) = RecRenderer();
        visible = was_visible;
    }
    /* the text is somewhere on the screen, in either kind of writing */
    bool shows(const std::string &text) const
    {
        for (const std::string &t : texts) {
            if (t.substr(t.find(' ') + 1) == text) {
                return true;
            }
        }
        for (const Styled &t : styled) {
            if (t.text == text) {
                return true;
            }
        }
        return false;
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

/* a message the client sent, decoded; the frame's header is checked too */
inline merc_Envelope opened(const std::vector<unsigned char> &frame)
{
    merc_Envelope e = merc_Envelope_init_zero;

    REQUIRE(frame.size() > ENVELOPE_HEADER);
    CHECK(frame[0] == CL_PROTO);
    CHECK(envelope_frame_size(frame.data(), (int)frame.size()) == (int)frame.size());
    REQUIRE(envelope_decode(frame.data() + ENVELOPE_HEADER, frame.size() - ENVELOPE_HEADER, e));
    return e;
}

/* what a message asks for, in words: "move 1010,2017" */
inline std::string in_words(const merc_Envelope &e)
{
    auto numbers = [](std::initializer_list<unsigned> list) {
        std::string all;
        for (unsigned n : list) {
            all += (all.empty() ? "" : ",") + std::to_string(n);
        }
        return all;
    };
    auto who = [](unsigned cn, bool depot) {
        return (depot ? "depot of " : "") + std::to_string(cn);
    };
    const auto &b = e.body;

    switch (e.which_body) {
    case merc_Envelope_move_tag:
        return "move " + numbers({b.move.x, b.move.y});
    case merc_Envelope_turn_tag:
        return "turn " + numbers({b.turn.x, b.turn.y});
    case merc_Envelope_pickup_tag:
        return "take " + numbers({b.pickup.x, b.pickup.y});
    case merc_Envelope_drop_tag:
        return "drop " + numbers({b.drop.x, b.drop.y});
    case merc_Envelope_use_tag:
        return "use " + numbers({b.use.x, b.use.y});
    case merc_Envelope_look_item_tag:
        return "look at " + numbers({b.look_item.x, b.look_item.y});
    case merc_Envelope_attack_tag:
        return "attack " + numbers({b.attack.cn});
    case merc_Envelope_give_tag:
        return "give " + numbers({b.give.cn});
    case merc_Envelope_look_tag:
        return (b.look.refresh ? "refresh " : "look ") + who(b.look.cn, b.look.depot);
    case merc_Envelope_auto_look_tag:
        return "ask the name of " + who(b.auto_look.cn, b.auto_look.depot);
    case merc_Envelope_shop_tag:
        return "shop " + who(b.shop.cn, b.shop.depot) + " slot " + numbers({b.shop.slot});
    case merc_Envelope_inv_look_tag:
        return "look in slot " + numbers({b.inv_look.slot});
    case merc_Envelope_inv_tag: {
        const std::string rest = numbers({b.inv.slot}) + " for " + numbers({b.inv.cn});
        switch ((InvAction)b.inv.action) {
        case InvAction::BackpackUse:
            return "use slot " + rest;
        case InvAction::BackpackSwap:
            return "swap slot " + rest;
        case InvAction::WornUse:
            return "use worn " + rest;
        case InvAction::WornSwap:
            return "swap worn " + rest;
        case InvAction::WornLook:
            return "look at worn " + rest;
        case InvAction::BackpackLook:
            return "look at slot " + rest;
        case InvAction::TakeMoney:
            return "take money " + numbers({b.inv.slot});
        }
        break;
    }
    case merc_Envelope_stat_tag:
        return "raise " + numbers({b.stat.which}) + " x " + numbers({b.stat.times});
    case merc_Envelope_skill_tag:
        return "skill " + numbers({b.skill.skill}) + " on " + numbers({b.skill.cn});
    case merc_Envelope_mode_tag:
        return "speed " + numbers({b.mode.speed});
    case merc_Envelope_reset_tag:
        return "stop";
    case merc_Envelope_exit_tag:
        return "leave";
    case merc_Envelope_tick_reply_tag:
        return "tick " + numbers({b.tick_reply.ticker});
    case merc_Envelope_say_tag:
        return std::string("say ") + b.say.text;
    case merc_Envelope_quest_act_tag: {
        static const char *const does[] = {"read", "accept", "complete", "abandon"};
        const auto &q = b.quest_act;
        if (q.action == merc_QuestAct_Action_SHOP) {
            return "shop at " + numbers({q.cn});
        }
        return std::string(does[q.action]) + " quest " + numbers({q.quest}) + " at " + numbers({q.cn}) +
               (q.choice ? " choosing " + numbers({q.choice}) : "");
    }
    case merc_Envelope_user_data_tag:
        return std::string("I am ") + b.user_data.name + ": " + b.user_data.description;
    default:
        break;
    }
    return "message " + std::to_string(e.which_body);
}

/* the connection while it lives: keeps what the client sends, hands out what the test has the server say */
struct WithSocket final : Socket {
    std::vector<std::vector<unsigned char>> raw; /* the bytes as sent */
    std::string inbound;                         /* what recv hands out, in order */
    size_t inbound_at = 0;
    bool closes = false; /* the server closes the connection after inbound */
    bool reached = true; /* connect finds the server */
    int close_count = 0;
    WithSocket()
    {
        app().socket = this;
        client().net.closed = false; /* whatever an earlier case left */
    }
    ~WithSocket() override
    {
        app().socket = nullptr;
    }
    /* the messages sent since the last call */
    std::vector<merc_Envelope> messages()
    {
        std::vector<merc_Envelope> all;

        for (const auto &frame : raw) {
            all.push_back(opened(frame));
        }
        raw.clear();
        return all;
    }
    /* the same in words, one a line; "" for none */
    std::string sent()
    {
        std::string all;

        for (const merc_Envelope &e : messages()) {
            all += (all.empty() ? "" : "\n") + in_words(e);
        }
        return all;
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
        return reached ? 0 : -1;
    }
    int send(const void *buf, int len) override
    {
        const unsigned char *b = (const unsigned char *)buf;
        raw.emplace_back(b, b + len);
        return len;
    }
    int recv(void *buf, int len) override
    {
        if (inbound_at >= inbound.size()) {
            return closes ? 0 : again;
        }
        const size_t n = std::min((size_t)len, inbound.size() - inbound_at);

        memcpy(buf, inbound.data() + inbound_at, n);
        inbound_at += n;
        return (int)n;
    }
    int last_error(void) override
    {
        return 0;
    }
    void set_nonblocking(void) override
    {}
    void close(void) override
    {
        close_count++;
    }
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

/* the world as before the first message (4 MB: made on the heap, not on a sanitizer build's stack) */
[[maybe_unused]] void fresh_world()
{
    client().world = *std::make_unique<WorldCopy>();
}

[[maybe_unused]] void modern(int w = 1920, int h = 1080)
{
    client().layout = Layout{};
    layout_modern(w, h);
}

} // namespace

#endif
