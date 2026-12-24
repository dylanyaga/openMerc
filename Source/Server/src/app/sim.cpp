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
 * Deterministic simulation: runs the game without sockets, with a fixed
 * random seed and a simulated clock, optionally with scripted players, and
 * captures everything the server sends them. Two runs from the same data,
 * seed and script produce byte-identical worlds and output, so a run of
 * one server build can be compared against another.
 *
 *   merc-server simulate --ticks N --seed S [--script FILE] [--capture FILE]
 *                        [--world-out DIR]
 *
 * Works on the world in the current directory (use a copy: it is saved to
 * world.db at the end); --world-out writes it as raw files too. The script has
 * one command per line, "<tick> <command> [args]", executed before that
 * tick (numbered from 0); lines starting with '#' are comments:
 *
 *   hello new [race] [slot]              the login (Common/envelope.h): a Hello
 *   hello <cn> <pass1> <pass2> [slot]    on a new connection; unique=N anywhere: the
 *                                        client's unique id (default: assigned)
 *   hello again [slot]                   the same with the number and keys of who this slot
 *                                        played last
 *   answer [slot]                        the answer to the challenge
 *   move <x> <y> [slot]                  a Move
 *   say <text...>                        a typed line or /command (slot 1)
 *   sayto <slot> <text...>               the same on another slot
 *   exit [slot]                          an Exit
 *
 * and the other client messages, with the arguments the client sends:
 *
 *   attack <cn> [slot]          give <cn> [slot]
 *   skill <nr> <cn> [slot]      inv <what> <nr> <cn> [slot]
 *   pickup|use|turn|drop|lookitem <x> <y> [slot]
 *   stat <nr> <times> [slot]    shop <cn> <nr> [slot] (cn | 0x8000: depot)
 *   look <cn> [slot]            mode <0..2> [slot]
 *   invlook <nr> [slot]         reset [slot]
 *
 * slot = simulated connection 1..9 (default 1). Every simulated player
 * acknowledges each tick frame at once (a TickReply), like a lag-free
 * client.
 *
 * --hashes FILE writes "tick <t>" and a hash of each world table and of the
 * output so far every --hash-every ticks (after the tick, and once more at
 * the end): two builds' files show the first tick where they differ.
 */
#include <string>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <zlib.h>

#include "app/cli.h"
#include "core/server.h"
#include "net/connection.h"
#include "storage/storage.h"
#include "app/game.h"
#include "app/app.h"
#include "core/world.h"
#include "app/game_log.h"
#include "app/serve.h"
#include "Common/challenge.h"
#include "Common/envelope.h"

namespace {

constexpr int SIM_SLOTS = 10;

/* FNV-1a over 64-bit words, then the tail bytes: only to tell two runs
   apart, quickly */
unsigned long long hash_bytes(unsigned long long h, const void *data, size_t len)
{
    const unsigned char *p = (const unsigned char *)data;
    unsigned long long w;

    while (len >= 8) {
        memcpy(&w, p, 8);
        h = (h ^ w) * 0x100000001b3ULL;
        p += 8;
        len -= 8;
    }
    while (len--) {
        h = (h ^ *p++) * 0x100000001b3ULL;
    }
    return h;
}

const unsigned long long HASH_START = 0xcbf29ce484222325ULL;

int find_free_player(void)
{
    int n;

    for (n = 1; n < MAXPLAYER; n++) {
        if (!game().net.connection(n).sock) {
            return n;
        }
    }
    return 0;
}

int arg_slot(char **argv, int argc, int idx)
{
    int slot = idx < argc ? atoi(argv[idx]) : 1;

    return (slot < 1 || slot >= SIM_SLOTS) ? 1 : slot;
}

/* the client commands that are just numbers: each fills its message from them */
struct PlainCommand {
    const char *name;
    int args;
    void (*fill)(merc_Envelope &e, const unsigned *v);
};

#define XY_COMMAND(name)                                                                                               \
    {#name, 2, [](merc_Envelope &e, const unsigned *v) {                                                               \
         e.which_body = merc_Envelope_##name##_tag;                                                                    \
         e.body.name.x = v[0];                                                                                         \
         e.body.name.y = v[1];                                                                                         \
     }}

const PlainCommand plain_commands[] = {
        {"attack", 1,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_attack_tag;
             e.body.attack.cn = v[0];
         }},
        {"give", 1,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_give_tag;
             e.body.give.cn = v[0];
         }},
        {"skill", 2,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_skill_tag;
             e.body.skill.skill = v[0];
             e.body.skill.cn = v[1];
         }},
        {"inv", 3,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_inv_tag;
             e.body.inv.action = v[0];
             e.body.inv.slot = v[1];
             e.body.inv.cn = v[2];
         }},
        XY_COMMAND(pickup),
        XY_COMMAND(use),
        XY_COMMAND(turn),
        XY_COMMAND(drop),
        {"lookitem", 2,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_look_item_tag;
             e.body.look_item.x = v[0];
             e.body.look_item.y = v[1];
         }},
        {"stat", 2,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_stat_tag;
             e.body.stat.which = v[0];
             e.body.stat.times = v[1];
         }},
        {"shop", 2,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_shop_tag;
             e.body.shop.cn = v[0] & 0x7fff;
             e.body.shop.depot = (v[0] & 0x8000) != 0;
             e.body.shop.slot = v[1];
         }},
        {"look", 1,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_look_tag;
             e.body.look.cn = v[0] & 0x7fff;
             e.body.look.depot = (v[0] & 0x8000) != 0;
         }},
        {"mode", 1,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_mode_tag;
             e.body.mode.speed = v[0];
         }},
        {"invlook", 1,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_inv_look_tag;
             e.body.inv_look.slot = v[0];
         }},
        {"reset", 0, [](merc_Envelope &e, const unsigned *) { e.which_body = merc_Envelope_reset_tag; }},
        {"exit", 0, [](merc_Envelope &e, const unsigned *) { e.which_body = merc_Envelope_exit_tag; }},
        {"move", 2,
         [](merc_Envelope &e, const unsigned *v) {
             e.which_body = merc_Envelope_move_tag;
             e.body.move.x = v[0];
             e.body.move.y = v[1];
         }},
};
#undef XY_COMMAND

const PlainCommand *plain_command(const char *name)
{
    for (const PlainCommand &c : plain_commands) {
        if (!strcmp(c.name, name)) {
            return &c;
        }
    }
    return nullptr;
}

/* one simulation run: the scripted players' connections, the script, the
   capture and the hash of everything sent to them */
class Simulation {
  public:
    ~Simulation();
    int run(const SimOptions &opt);

  private:
    struct ScriptLine {
        long tick;
        char line[256];
    };

    int slot_nr[SIM_SLOTS] = {}; /* player[] index per slot, 0 = none */
    /* who each slot played last, to log in as them again */
    struct Keys {
        unsigned cn, pass1, pass2;
    } last_played[SIM_SLOTS] = {};
    FILE *capture = nullptr;
    FILE *hashes = nullptr;                      /* --hashes */
    unsigned long long output_hash = HASH_START; /* everything sent to the scripted players */
    std::vector<ScriptLine> script;
    size_t script_pos = 0;

    void write_hashes(FILE *f, long tick) const;
    int connect(int slot);
    void input_message(int slot, const merc_Envelope &message);
    void drain(int slot);
    int load_script(const char *file);
    void say(int slot, const char *text);
    void run_command(char *line);
};

/* the files are closed on every way out of run(), also the early ones */
Simulation::~Simulation()
{
    if (hashes) {
        fclose(hashes);
    }
    if (capture) {
        fclose(capture);
    }
}

/* ---- hashes (--hashes) ---- */

void Simulation::write_hashes(FILE *f, long tick) const
{
    const struct {
        const char *name;
        const RecordRegion &r;
    } tables[] = {{"map", game().world.map},
                  {"char", game().world.chars},
                  {"tchar", game().world.char_templates},
                  {"item", game().world.items},
                  {"titem", game().world.item_templates},
                  {"effect", game().world.effects},
                  {"global", game().world.globals}};

    fprintf(f, "tick %ld", tick);
    for (const auto &t : tables) {
        fprintf(f, " %s=%016llx", t.name, hash_bytes(HASH_START, t.r.data_ptr(), t.r.bytes()));
    }
    fprintf(f, " output=%016llx\n", output_hash);
}

/* ---- simulated players ---- */

/* a connection as Server::accept_new() sets it up, on /dev/null instead of a socket */
int Simulation::connect(int slot)
{
    int n;

    n = find_free_player();
    if (!n) {
        xlog("simulate: no free player slot");
        return 0;
    }

    if (!game().net.connection(n).open(open("/dev/null", O_RDWR), 0x0100007f)) /* 127.0.0.1 */
    {
        xlog("simulate: could not init compressor");
        return 0;
    }

    slot_nr[slot] = n;
    plog(n, "New connection (simulated, slot %d)", slot);
    return n;
}

/* queue one framed message */
void Simulation::input_message(int slot, const merc_Envelope &message)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    size_t n = envelope_encode(message, CL_PROTO, buf, sizeof(buf));
    int nr = slot_nr[slot];

    if (!nr || !game().net.connection(nr).sock) {
        xlog("simulate: slot %d is not connected", slot);
        return;
    }
    if (!n || game().net.connection(nr).in_len + n > INBUFSIZE) {
        xlog("simulate: input buffer of slot %d full", slot);
        return;
    }
    memcpy(game().net.connection(nr).inbuf + game().net.connection(nr).in_len, buf, n);
    game().net.connection(nr).in_len += (int)n;
}

/* drain what the server sent to a simulated player into the capture file */
void Simulation::drain(int slot)
{
    int n = slot_nr[slot], len;

    if (!n) {
        return;
    }
    if (const Connection &c = game().net.connection(n); c.state == LoginState::normal) {
        last_played[slot] = {c.usnr, c.pass1, c.pass2};
    }
    while (game().net.connection(n).iptr != game().net.connection(n).optr) {
        unsigned char *data;

        len = game().net.connection(n).pending(&data);
        output_hash = hash_bytes(output_hash, &slot, sizeof(slot));
        output_hash = hash_bytes(output_hash, data, len);
        if (capture) {
            fprintf(capture, "#%d %d\n", slot, len);
            fwrite(data, 1, len, capture);
        }
        game().net.connection(n).sent(len);
    }
}

/* ---- script ---- */

int Simulation::load_script(const char *file)
{
    FILE *f;
    char buf[256], *p;
    long tick, last = -1;

    f = fopen(file, "r");
    if (!f) {
        perror(file);
        return -1;
    }
    while (fgets(buf, sizeof(buf), f)) {
        p = buf;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        // comment lines only: '#' elsewhere is text ("say #help")
        if (!*p || *p == '\n' || *p == '\r' || *p == '#') {
            continue;
        }
        tick = strtol(p, &p, 10);
        if (tick < last) {
            fprintf(stderr, "simulate: script ticks must not decrease (%ld after %ld)\n", tick, last);
            fclose(f);
            return -1;
        }
        last = tick;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        ScriptLine &s = script.emplace_back();
        s.tick = tick;
        strncpy(s.line, p, sizeof(s.line) - 1);
        s.line[sizeof(s.line) - 1] = 0;
    }
    fclose(f);
    return 0;
}

/* a typed line (chat or /command), as the client sends it: one Say message */
void Simulation::say(int slot, const char *text)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_say_tag;
    strncpy(e.body.say.text, text, sizeof(e.body.say.text) - 1);
    input_message(slot, e);
}

void Simulation::run_command(char *line)
{
    char *argv[24];
    int argc = 0, slot, n;
    char *p;

    /* say <text...>: the rest of the line, slot 1 */
    if (!strncmp(line, "say ", 4)) {
        p = line + 4;
        p[strcspn(p, "\r\n")] = 0;
        say(1, p);
        return;
    }
    /* sayto <slot> <text...> */
    if (!strncmp(line, "sayto ", 6)) {
        slot = (int)strtol(line + 6, &p, 10);
        if (slot < 1 || slot >= SIM_SLOTS) {
            xlog("simulate: bad slot in '%s'", line);
            return;
        }
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        p[strcspn(p, "\r\n")] = 0;
        say(slot, p);
        return;
    }

    p = strtok(line, " \t\r\n");

    while (p && argc < 24) {
        argv[argc++] = p;
        p = strtok(NULL, " \t\r\n");
    }
    if (!argc) {
        return;
    }

    /* "unique=N" anywhere in a hello: the client's unique id (else 0: the server assigns one) */
    unsigned long long unique_id = 0;
    for (int i = 1; i < argc; i++) {
        if (!strncmp(argv[i], "unique=", 7)) {
            unique_id = strtoull(argv[i] + 7, NULL, 0);
            memmove(argv + i, argv + i + 1, (argc - i - 1) * sizeof(char *));
            argc--;
            i--;
        }
    }

    if (!strcmp(argv[0], "hello") && argc >= 2) {
        merc_Envelope e = merc_Envelope_init_zero;
        bool fresh = !strcmp(argv[1], "new");

        e.which_body = merc_Envelope_hello_tag;
        e.body.hello.protocol_version = merc_Protocol_PROTOCOL_VERSION;
        e.body.hello.client_build = VERSION;
        e.body.hello.new_character = fresh;
        e.body.hello.unique_id = unique_id;
        if (fresh) {
            slot = arg_slot(argv, argc, 3);
            e.body.hello.race = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 0) : 2;
        } else if (!strcmp(argv[1], "again")) {
            slot = arg_slot(argv, argc, 2);
            e.body.hello.cn = last_played[slot].cn;
            e.body.hello.pass1 = last_played[slot].pass1;
            e.body.hello.pass2 = last_played[slot].pass2;
        } else if (argc >= 4) {
            slot = arg_slot(argv, argc, 4);
            e.body.hello.cn = (unsigned)strtoul(argv[1], NULL, 0);
            e.body.hello.pass1 = (unsigned)strtoul(argv[2], NULL, 0);
            e.body.hello.pass2 = (unsigned)strtoul(argv[3], NULL, 0);
        } else {
            return;
        }
        if (connect(slot)) {
            input_message(slot, e);
        }
    } else if (!strcmp(argv[0], "answer")) {
        merc_Envelope e = merc_Envelope_init_zero;

        slot = arg_slot(argv, argc, 1);
        n = slot_nr[slot];
        e.which_body = merc_Envelope_challenge_answer_tag;
        e.body.challenge_answer.answer = n ? xcrypt(game().net.connection(n).challenge) : 0;
        input_message(slot, e);
    } else if (const PlainCommand *pc = plain_command(argv[0])) {
        if (argc < 1 + pc->args) {
            xlog("simulate: %s needs %d arguments", pc->name, pc->args);
            return;
        }
        unsigned v[3] = {};
        merc_Envelope e = merc_Envelope_init_zero;

        for (n = 0; n < pc->args; n++) {
            v[n] = (unsigned)strtoul(argv[1 + n], NULL, 0);
        }
        pc->fill(e, v);
        input_message(arg_slot(argv, argc, 1 + pc->args), e);
    } else {
        xlog("simulate: bad script command '%s'", argv[0]);
    }
}

/* ---- the run ---- */

int Simulation::run(const SimOptions &opt)
{
    long t, ticks = opt.ticks;
    unsigned int seed = opt.seed;
    int slot, n, ltimer;
    Game &g = game();

    if (opt.script && load_script(opt.script)) {
        return 1;
    }
    if (opt.capture) {
        capture = fopen(opt.capture, "wb");
        if (!capture) {
            perror(opt.capture);
            return 1;
        }
    }
    if (opt.hashes) {
        hashes = fopen(opt.hashes, "w");
        if (!hashes) {
            perror(opt.hashes);
            return 1;
        }
    }

    /* same results everywhere: simulated clock in UTC */
    setenv("TZ", "UTC", 1);
    tzset();
    game().clock.set_mode(Clock::Mode::simulated);

    init_world(seed, 0);

    xlog("Simulating %ld ticks, seed %u, %d script commands", ticks, seed, (int)script.size());

    for (t = 0; t < ticks; t++) {
        while (script_pos < script.size() && script[script_pos].tick <= t) {
            run_command(script[script_pos++].line);
        }

        /* lag-free client: acknowledge every tick frame received so far */
        for (slot = 1; slot < SIM_SLOTS; slot++) {
            n = slot_nr[slot];
            if (n && game().net.connection(n).sock && game().net.connection(n).ticker_started &&
                game().net.connection(n).in_len <= INBUFSIZE - 16) {
                merc_Envelope e = merc_Envelope_init_zero;

                e.which_body = merc_Envelope_tick_reply_tag;
                e.body.tick_reply.ticker = (unsigned)game().net.connection(n).ltick;
                input_message(slot, e);
            }
        }

        g.step();

        for (slot = 1; slot < SIM_SLOTS; slot++) {
            drain(slot);
            n = slot_nr[slot];
            if (n && !game().net.connection(n).sock) {
                slot_nr[slot] = 0; /* the server closed it */
            }
        }
        if (hashes && t % opt.hash_every == 0) {
            write_hashes(hashes, t);
        }
    }

    /* shut down like the server does on SIGINT: log everyone out, a few
       more ticks */
    app().request_quit();
    g.log_everyone_out();
    for (ltimer = 1; ltimer <= Game::SHUTDOWN_TICKS; ltimer++) {
        g.step();
        for (slot = 1; slot < SIM_SLOTS; slot++) {
            drain(slot);
        }
    }
    for (n = 1; n < MAXPLAYER; n++) {
        if (game().net.connection(n).sock) {
            close(game().net.connection(n).sock);
            game().net.connection(n).sock = 0;
        }
    }

    globals()->flags &= ~GF_DIRTY;
    if (hashes) {
        write_hashes(hashes, ticks + Game::SHUTDOWN_TICKS); /* the end */
        fclose(hashes);
        hashes = nullptr;
    }
    if (opt.world_out && !game().world.write_image(opt.world_out)) {
        storage().close();
        return 1;
    }
    const bool saved = storage().close();

    if (capture) {
        fclose(capture);
        capture = nullptr;
    }
    xlog("Simulation done: %lld ticks", game().clock.elapsed());
    return saved ? 0 : 1;
}

} // namespace

int sim_run(const SimOptions &opt)
{
    Simulation sim;

    return sim.run(opt);
}
