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
 * Helpers for the characterisation tests (test_characterize*.cpp): a
 * digest to fold results into, a setup RNG independent of the game's
 * random(), and ways to pick and make up characters and items. Include
 * after testutil.h and the server headers.
 */
#ifndef OPENMERC_TESTS_CHARACTERIZE_H
#define OPENMERC_TESTS_CHARACTERIZE_H

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "app/game.h"
#include "storage/db/globals_db.h"
#include "storage/db/map_db.h"
#include "storage/db/record_fields.h"
#include "Common/envelope.h"
#include "Common/packet.h"
#include "game/commands/command_parser.h"
#include "net/connection.h"
#include "Common/legacy_codes.h"

/* FNV-1a over ints */
struct Digest {
    unsigned long long h = 0xcbf29ce484222325ULL;

    void add(long long x)
    {
        for (int i = 0; i < 8; i++) {
            h = (h ^ ((unsigned long long)x >> (8 * i) & 0xff)) * 0x100000001b3ULL;
        }
    }
};

/* the characters of a kind in the test world, in number order */
inline std::vector<int> chars_where(bool (*pred)(int cn), size_t limit)
{
    std::vector<int> out;

    for (int cn = 1; cn < MAXCHARS && out.size() < limit; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && pred(cn)) {
            out.push_back(cn);
        }
    }
    return out;
}

/* the sight maps, which init_world() sets up in the server */
inline void ensure_see_map(void)
{
    game().visibility.init();
}

inline bool is_npc(int cn)
{
    return !(world.chars[cn].flags & (CF_PLAYER | CF_BODY));
}

inline std::vector<int> items_in_world(size_t limit)
{
    std::vector<int> out;

    for (int in = 1; in < MAXITEM && out.size() < limit; in++) {
        if (world.items[in].used == USE_ACTIVE) {
            out.push_back(in);
        }
    }
    return out;
}

/* setup values for the stats tests, independent of the game's random() */
struct Rng {
    unsigned long long s;

    explicit Rng(unsigned long long seed) : s(seed)
    {}
    int next(int n) /* 0..n-1 */
    {
        s ^= s << 13;
        s ^= s >> 7;
        s ^= s << 17;
        return (int)(s % (unsigned long long)n);
    }
    int range(int lo, int hi)
    {
        return lo + next(hi - lo + 1);
    }
};

inline void fold_bytes(Digest &d, const void *p, size_t n)
{
    const unsigned char *b = (const unsigned char *)p;

    for (size_t i = 0; i < n; i++) {
        d.h = (d.h ^ b[i]) * 0x100000001b3ULL;
    }
}

/* a record (or a run of them: n bytes) as its stored fields, in table order: the
   digest does not depend on how the records are laid out in memory */
template <class T, class F> inline void fold_stored(Digest &d, const T *p, size_t n, F stored)
{
    for (size_t k = 0; k < n / sizeof(T); k++) {
        std::string s;

        stored(p[k], s);
        fold_bytes(d, s.data(), s.size());
    }
}

inline void fold_bytes(Digest &d, const struct character *p, size_t n)
{
    fold_stored(d, p, n, [](const struct character &r, std::string &s) {
        stored_bytes((const unsigned char *)&r, character_fields, character_field_count, s);
    });
}
inline void fold_bytes(Digest &d, const struct item *p, size_t n)
{
    fold_stored(d, p, n, [](const struct item &r, std::string &s) {
        stored_bytes((const unsigned char *)&r, item_record_fields, item_record_field_count, s);
    });
}
inline void fold_bytes(Digest &d, const struct effect *p, size_t n)
{
    fold_stored(d, p, n, [](const struct effect &r, std::string &s) {
        stored_bytes((const unsigned char *)&r, effect_record_fields, effect_record_field_count, s);
    });
}
inline void fold_bytes(Digest &d, const struct global *p, size_t n)
{
    fold_stored(d, p, n, [](const struct global &r, std::string &s) { global_stored_bytes(r, s); });
}
inline void fold_bytes(Digest &d, const struct map *p, size_t n)
{
    fold_stored(d, p, n, [](const struct map &r, std::string &s) { map_stored_bytes(r, s); });
}

/* a made-up item in slot in: a worn item or a spell, with random modifiers */
inline void craft_item(int in, Rng &r, int temp, unsigned long long flags)
{
    struct item &it = world.items[in];

    memset(&it, 0, sizeof(it));
    it.used = USE_ACTIVE;
    it.temp = temp;
    it.flags = flags;
    snprintf(it.name, sizeof(it.name), "Thing %d", in);
    for (int z = 0; z < 5; z++) {
        it.attrib[z][0] = r.range(-20, 20);
        it.attrib[z][1] = r.range(-20, 20);
    }
    for (int k = 0; k < 2; k++) {
        it.hp[k] = r.range(-150, 150);
        it.end[k] = r.range(-150, 150);
        it.mana[k] = r.range(-150, 150);
        it.armor[k] = r.range(-40, 60);
        it.weapon[k] = r.range(-40, 60);
        it.light[k] = r.next(4) ? r.range(-60, 120) : 0;
        it.gethit_dam[k] = r.range(-20, 30);
    }
    for (int z = 0; z < 50; z++) {
        if (r.next(5) == 0) {
            it.skill[z][0] = r.range(-30, 30);
            it.skill[z][1] = r.range(-30, 30);
        }
    }
    it.active = r.next(2) ? r.range(1, 5000) : 0;
    it.sprite_override = r.next(6) == 0 ? r.range(1, 30000) : 0;
}

/* item slots far above anything the item pool hands out */
constexpr int STATS_ITEM1 = MAXITEM - 2000;

/* ---- characters on the map, and what they are told ---- */

/* What a connection was told this tick (c.tbuf) in the form the old 16-byte side sent the parts that
   kept their meaning: each log line as log packets (a kind byte and 15 characters each, the last
   padded with zeros), each sound as its 13-byte packet; every other message as its own bytes. */
inline std::string legacy_bytes(const Connection &c)
{
    std::string out, line;
    int p = 0;

    while (p < c.tptr) {
        int size = c.tbuf[p] == SV_PROTO ? envelope_frame_size(c.tbuf + p, c.tptr - p) : 0;
        merc_Envelope e;
        bool decoded = size > 0 && envelope_decode(c.tbuf + p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e);

        if (decoded && e.which_body == merc_Envelope_log_tag) {
            line += e.body.log.text;
            if (!e.body.log.more) {
                for (size_t n = 0; n < line.size(); n += 15) {
                    out += (char)(SV_LOG + e.body.log.font);
                    for (size_t k = 0; k < 15; k++) {
                        out += n + k < line.size() ? line[n + k] : '\0';
                    }
                }
                line.clear();
            }
        } else if (decoded && e.which_body == merc_Envelope_play_sound_tag) {
            unsigned char old[13] = {SV_PLAYSOUND};
            put_s32(old + 1, e.body.play_sound.sample);
            put_s32(old + 5, e.body.play_sound.volume);
            put_s32(old + 9, e.body.play_sound.pan);
            out.append((const char *)old, sizeof(old));
        } else {
            if (size <= 0) {
                size = c.tptr - p;
            }
            out.append((const char *)c.tbuf + p, size);
        }
        p += size;
    }
    return out;
}

/* a fake connection on game().net.connection(nr) that collects what its character is told */
/* the whole 16-byte units of legacy_bytes (the old tests hashed what was told in units of 16
   bytes and ignored a rest) */
inline void fold_whole_units(Digest &d, const Connection &c)
{
    std::string s = legacy_bytes(c);

    for (size_t i = 0; i < s.size() / 16 * 16; i++) {
        d.add((unsigned char)s[i]);
    }
}

struct Listener {
    int nr;
    Connection &c;
    bool own;
    int cn = 0;

    explicit Listener(int n) : nr(n), c(game().net.connection(n)), own(!game().net.connection(n).tbuf)
    {
        if (own) {
            c.allocate();
        }
        c.sock = 1000000; /* "connected": nothing here reads or writes it */
        c.tptr = 0;
        c.iptr = c.optr = 0;
    }
    void attach(int who)
    {
        cn = who;
        c.usnr = who;
        world.chars[who].connection = nr;
    }
    /* what he was told, folded in and forgotten (legacy_bytes) */
    void fold(Digest &d)
    {
        for (unsigned char b : legacy_bytes(c)) {
            d.add(b);
        }
        c.tptr = 0;
        c.iptr = c.optr = 0;
    }
    /* the text he was told (each log line, padded with zeros to a multiple of 15 characters),
       then forgotten */
    std::string text()
    {
        std::string t, line;
        int p = 0;

        while (p < c.tptr) {
            int size = c.tbuf[p] == SV_PROTO ? envelope_frame_size(c.tbuf + p, c.tptr - p) : 0;
            merc_Envelope e;

            if (size <= 0) {
                break;
            }
            if (envelope_decode(c.tbuf + p + ENVELOPE_HEADER, size - ENVELOPE_HEADER, e) &&
                e.which_body == merc_Envelope_log_tag) {
                line += e.body.log.text;
                if (!e.body.log.more) {
                    line.resize((line.size() + 14) / 15 * 15, '\0');
                    t += line;
                    line.clear();
                }
            }
            p += size;
        }
        c.tptr = 0;
        c.iptr = c.optr = 0;
        return t;
    }
    ~Listener()
    {
        if (cn) {
            world.chars[cn].connection = 0;
        }
        c.usnr = 0;
        c.sock = 0;
        c.tptr = 0;
        c.iptr = c.optr = 0;
        if (own) {
            free(c.tbuf);
            free(c.obuf);
            c.tbuf = c.obuf = nullptr;
        }
    }
};

inline bool free_tile(int m)
{
    return !world.map[m].ch && !world.map[m].to_ch && !world.map[m].it &&
           !(world.map[m].flags & (MF_MOVEBLOCK | MF_NOFIGHT | MF_ARENA | MF_TAVERN | MF_DEATHTRAP | MF_NOMAGIC));
}

/* put cn (a logged-out player, say) on a free tile near (x, y), by hand */
inline void stand(int cn, int x, int y)
{
    for (int r = 0; r < 20; r++) {
        for (int yy = y - r; yy <= y + r; yy++) {
            for (int xx = x - r; xx <= x + r; xx++) {
                if (xx < 2 || yy < 2 || xx >= MAPX - 2 || yy >= MAPY - 2) {
                    continue;
                }
                int m = xx + yy * MAPX;
                if (free_tile(m)) {
                    world.chars[cn].used = USE_ACTIVE;
                    world.chars[cn].x = world.chars[cn].tox = xx;
                    world.chars[cn].y = world.chars[cn].toy = yy;
                    world.map[m].ch = cn;
                    return;
                }
            }
        }
    }
    FAIL("no free tile near ", x, ",", y);
}

/* put cn exactly on tile m (whoever stands there steps aside), else near it */
inline void stand_on(int cn, int m)
{
    if (int other = world.map[m].ch; other && other != cn && world.chars[other].x + world.chars[other].y * MAPX == m) {
        world.map[m].ch = 0;
        stand(other, m % MAPX + 8, m / MAPX);
    }
    if (!world.map[m].ch && !world.map[m].to_ch && !(world.map[m].flags & MF_MOVEBLOCK)) {
        world.chars[cn].used = USE_ACTIVE;
        world.chars[cn].x = world.chars[cn].tox = m % MAPX;
        world.chars[cn].y = world.chars[cn].toy = m / MAPX;
        world.map[m].ch = cn;
        return;
    }
    stand(cn, m % MAPX, m / MAPX);
}

/* move cn (standing on the map) next to co if there is room: true if moved */
inline bool move_next_to(int cn, int co)
{
    int m = world.chars[co].x + world.chars[co].y * MAPX;
    for (int o : {1, -1, MAPX, -MAPX, 2, -2, 2 * MAPX, -2 * MAPX}) {
        if (!world.map[m + o].ch && !world.map[m + o].to_ch && !(world.map[m + o].flags & MF_MOVEBLOCK)) {
            int old = world.chars[cn].x + world.chars[cn].y * MAPX;
            if (world.map[old].ch == (unsigned)cn) {
                world.map[old].ch = 0;
            }
            world.chars[cn].x = world.chars[cn].tox = (m + o) % MAPX;
            world.chars[cn].y = world.chars[cn].toy = (m + o) / MAPX;
            world.map[m + o].ch = cn;
            return true;
        }
    }
    return false;
}

/* a tile with these flags (and none of the blocking ones) */
inline int tile_with(unsigned long long flags)
{
    for (int m = MAPX * 5; m < MAPX * (MAPY - 5); m++) {
        if ((world.map[m].flags & flags) == flags && !world.map[m].ch && !world.map[m].it &&
            !(world.map[m].flags & (MF_MOVEBLOCK | MF_TAVERN | MF_DEATHTRAP))) {
            return m;
        }
    }
    return 0;
}

inline std::vector<int> the_players(void)
{
    std::vector<int> out;
    for (int cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used != USE_EMPTY && (world.chars[cn].flags & CF_PLAYER)) {
            out.push_back(cn);
        }
    }
    return out;
}

inline void fold_char(Digest &d, int cn)
{
    fold_bytes(d, &world.chars[cn], sizeof(world.chars[cn]));
}

/* the log lines in file, each without its time (up to the first ": ");
   returns how many there were */
inline int fold_log_lines(Digest &d, const std::string &file)
{
    std::string text = read_file(file);
    size_t pos = 0;
    int lines = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string line = text.substr(pos, end - pos);
        size_t cut = line.find(": "); /* after the time */
        line = cut == std::string::npos ? line : line.substr(cut + 2);
        for (char ch : line) {
            d.add(ch);
        }
        d.add('\n');
        lines++;
        pos = end + 1;
    }
    return lines;
}

/* the same, then the number of lines */
inline void fold_log(Digest &d, const std::string &file)
{
    d.add(fold_log_lines(d, file));
}

/* a message from the client, framed and handed to the parser as if it arrived */
inline void run_envelope(Connection &c, const merc_Envelope &e)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));

    REQUIRE(n);
    game().client_commands.run_message(c, buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER);
}

/* A test's command written the way the old client sent it (a 16-byte packet
   in c.inbuf, the CL_ code first), run as the framed message it is now: the
   tests' random sweeps and recorded digests stay in this form. The line's
   pieces (CL_CMD_INPUT1..7) are stored in c.input as the old server did, the
   last one (INPUT8) runs the whole line as a Say. false: the code has no
   message. */
inline bool run_legacy_packet(Connection &c)
{
    const unsigned char *in = c.inbuf;
    merc_Envelope e = merc_Envelope_init_zero;
    unsigned int x = get_u16(in + 1), y = get_u16(in + 3);

    switch (in[0]) {
    case CL_CMD_MOVE:
        e.which_body = merc_Envelope_move_tag;
        e.body.move = {x, y};
        break;
    case CL_CMD_PICKUP:
        e.which_body = merc_Envelope_pickup_tag;
        e.body.pickup = {x, y};
        break;
    case CL_CMD_DROP:
        e.which_body = merc_Envelope_drop_tag;
        e.body.drop = {x, y};
        break;
    case CL_CMD_USE:
        e.which_body = merc_Envelope_use_tag;
        e.body.use = {x, y};
        break;
    case CL_CMD_TURN:
        e.which_body = merc_Envelope_turn_tag;
        e.body.turn = {x, y};
        break;
    case CL_CMD_LOOK_ITEM:
        e.which_body = merc_Envelope_look_item_tag;
        e.body.look_item = {x, y};
        break;
    case CL_CMD_ATTACK:
        e.which_body = merc_Envelope_attack_tag;
        e.body.attack.cn = get_u32(in + 1);
        break;
    case CL_CMD_GIVE:
        e.which_body = merc_Envelope_give_tag;
        e.body.give.cn = get_u32(in + 1);
        break;
    case CL_CMD_LOOK:
        e.which_body = merc_Envelope_look_tag;
        e.body.look = {x & 0x7fff, (x & 0x8000) != 0};
        break;
    case CL_CMD_AUTOLOOK:
        e.which_body = merc_Envelope_auto_look_tag;
        e.body.auto_look = {x & 0x7fff, (x & 0x8000) != 0};
        break;
    case CL_CMD_MODE:
        e.which_body = merc_Envelope_mode_tag;
        e.body.mode.speed = x;
        break;
    case CL_CMD_RESET:
        e.which_body = merc_Envelope_reset_tag;
        break;
    case CL_CMD_EXIT:
        e.which_body = merc_Envelope_exit_tag;
        break;
    case CL_CMD_INV:
        e.which_body = merc_Envelope_inv_tag;
        e.body.inv = {get_u32(in + 1), get_u32(in + 5), get_u32(in + 9)};
        break;
    case CL_CMD_INV_LOOK:
        e.which_body = merc_Envelope_inv_look_tag;
        e.body.inv_look.slot = x;
        break;
    case CL_CMD_SHOP:
        e.which_body = merc_Envelope_shop_tag;
        e.body.shop = {x & 0x7fff, (x & 0x8000) != 0, y};
        break;
    case CL_CMD_STAT:
        e.which_body = merc_Envelope_stat_tag;
        e.body.stat = {x, y};
        break;
    case CL_CMD_SKILL:
        e.which_body = merc_Envelope_skill_tag;
        e.body.skill = {get_u32(in + 1), get_u32(in + 5)};
        break;
    case CL_CMD_INPUT8: { /* the last piece: the whole line (the message does not keep the bytes after its end) */
        char old[sizeof(c.input)];
        memcpy(old, c.input, sizeof(old));
        memcpy(old + 105, in + 1, 15);
        old[105 + 14] = 0;
        e.which_body = merc_Envelope_say_tag;
        snprintf(e.body.say.text, sizeof(e.body.say.text), "%.119s", old);
        unsigned char sbuf[ENVELOPE_HEADER + ENVELOPE_MAX];
        size_t sn = envelope_encode(e, CL_PROTO, sbuf, sizeof(sbuf));
        REQUIRE(sn);
        char first = c.input[0];
        c.input[0] = 1; /* the line always writes its first byte: tells whether it was run */
        game().client_commands.run_message(c, sbuf + ENVELOPE_HEADER, sn - ENVELOPE_HEADER);
        if (c.input[0] == 1) {
            c.input[0] = first; /* refused (stunned, not playing): the pieces were not stored either */
        } else {
            if (strnlen(old, 119) < 105) { /* the pieces wrote their bytes even after the line's end */
                memcpy(c.input + 105, old + 105, 15);
            }
            c.input[119] = 0;
        }
        return true;
    }
    case CL_CMD_CTICK:
        e.which_body = merc_Envelope_tick_reply_tag;
        e.body.tick_reply.ticker = get_u32(in + 1);
        break;
    case CL_CMD_INPUT1:
    case CL_CMD_INPUT2:
    case CL_CMD_INPUT3:
    case CL_CMD_INPUT4:
    case CL_CMD_INPUT5:
    case CL_CMD_INPUT6:
    case CL_CMD_INPUT7:
        memcpy(c.input + (in[0] - CL_CMD_INPUT1) * 15, in + 1, 15);
        return true;
    default:
        return false;
    }
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    size_t n = envelope_encode(e, CL_PROTO, buf, sizeof(buf));
    REQUIRE(n);
    game().client_commands.run_message(c, buf + ENVELOPE_HEADER, n - ENVELOPE_HEADER);
    return true;
}

#endif
