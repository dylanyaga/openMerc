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
 * Screen replay test: plays a recorded server session through the client
 * and hashes every frame it draws.
 *
 * The capture is what the server sent to a scripted player in
 * `merc-server simulate --capture` (records "#<slot> <len>\n" + bytes; see
 * tests/screens/make_capture.sh). This program replaces the client's
 * connection (ReplaySocket: the bytes come from the capture, what the client
 * sends is an event) and its game_main() (main.cpp's is renamed for this build).
 * It logs in through the normal so_connect(), then repeats what engine()
 * does each frame: read, process one tick, draw. It never calls
 * flip(), so nothing is shown (SDL's dummy video driver suffices).
 *
 * Output: one line per frame, "<frame> <tick> <hash of the back buffer>",
 * written to REPLAY_OUT. tests/screens/check.sh compares it with the
 * reference: a layout or renderer change that should not change the picture
 * must reproduce every frame exactly.
 *
 * Environment:
 *   XDG_DATA_HOME  required: a scratch folder; the client reads and writes its
 *                   machine ID there, never in the user's
 *   REPLAY_WORK     the scratch folder to work in (the client moves to its
 *                   program's folder at start; merc.toml, test.moa and the
 *                   unique file must land in an empty one)
 *   REPLAY_GAME     the game folder with the graphics (gx00, pnglib, gfx/)
 *   REPLAY_CAPTURE  the capture file
 *   REPLAY_SLOT     the player slot in it (default 1)
 *   REPLAY_OUT      where the hashes go
 *   REPLAY_SETUP    optional: the setup screen (the real options(), before
 *                   the game): one hash per frame it draws; REPLAY_SETUP_INPUT
 *                   is its input script (same format as REPLAY_INPUT, with
 *                   "@screen x y" positions in the 800x600 window; the last
 *                   line clicks Start, which logs in through the capture).
 *                   Its Load/Save dialogs answer "test.moa", News/Help open
 *                   nothing (events). The merc.toml and test.moa it wrote are
 *                   hashed into the events.
 *   REPLAY_EVENTS   optional: what the client does besides drawing, one line
 *                   per event: "<frame> send <16 bytes in hex>" (a command
 *                   to the server; frame -1 is the login), "<frame> sound
 *                   <file> <volume> <pan>", "<frame> cursor <n>" (only when
 *                   it changes)
 *   REPLAY_INPUT    optional input script, played through the client's
 *                   real handlers before the frame it names (see input.txt)
 *   REPLAY_SIZE     WxH: the canvas the game's layout is made for (needed)
 *   REPLAY_STOP     optional: stop with exit status 3 at the first line that
 *                   differs from the references REPLAY_REF_OUT,
 *                   REPLAY_REF_EVENTS and REPLAY_REF_SETUP (checked after
 *                   every frame; a mutation run's early stop: check.sh still
 *                   compares the whole files)
 *   REPLAY_FRAMES   optional folder: every REPLAY_EVERY'th frame (default
 *                   50) is also written there as frame-<n>.ppm, to look at;
 *   REPLAY_PICK     or just these frames: "265,273,300"
 *
 * Runs in a scratch folder: the login writes merc.toml and the unique file
 * into the current folder.
 */
#include "core/compat.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "core/common.h"
#include "core/client.h"
#include "Common/envelope.h"
#include "Common/packet.h"
#include "gfx/software_renderer.h"
#include "gfx/gpu_renderer.h"
#include <vector>
#include "platform/platform_sdl.h"
#include "platform/socket.h"
#include "platform/sound.h"
#include "game/layout.h"
#include "app/client_root.h"
#include "app/app.h"
#include "Common/legacy_codes.h"

void eng_display(int init);
void game_mouse(int x, int y, int state);
void game_char(int c);
void game_key_down(int vk);
void game_mouse_wheel(int dir);
int sv_cmd(unsigned char *buf);

/* ---- the injected packets ----
   input.txt's "packet" lines are written in the server's old 16-byte form;
   they are turned into the messages the server sends now (one Envelope each;
   the pieces of a look wait for the name, which ends it), then handled by
   sv_cmd() as if they had come in a tick */

static void send_message(const merc_Envelope &e)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    int n = envelope_encode(e, SV_PROTO, buf, sizeof(buf));

    if (n <= 0) {
        fprintf(stderr, "replay: a message does not encode\n");
        exit(1);
    }
    sv_cmd(buf);
}

static void slot_message(merc_Slots_Kind kind, const unsigned char *b)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_slots_tag;
    e.body.slots.kind = kind;
    e.body.slots.slot_count = 1;
    e.body.slots.slot[0].index = get_u32(b + 1);
    e.body.slots.slot[0].sprite = get_s16(b + 5);
    if (kind == merc_Slots_Kind_SPELL) {
        /* the old packet's sixteenths of a spell's length (the session's length: 16 * 36 ticks) */
        e.body.slots.slot[0].duration = 16 * 36;
        e.body.slots.slot[0].ticks_left = (uint32_t)get_s16(b + 7) * 36;
    } else {
        e.body.slots.slot[0].placement = (uint32_t)get_s16(b + 7);
    }
    send_message(e);
}

static void status_message(const unsigned char *b)
{
    merc_Envelope e = merc_Envelope_init_zero;

    e.which_body = merc_Envelope_status_tag;
    switch (b[0]) {
    case 21: // points
        e.body.status.has_points = true;
        e.body.status.points.points = get_u32(b + 1);
        e.body.status.points.total = get_u32(b + 5);
        e.body.status.points.kindred = get_u32(b + 9);
        break;
    case 56: // load
        e.body.status.has_load = true;
        e.body.status.load = get_u32(b + 1);
        break;
    }
    send_message(e);
}

static merc_LookAt pending_look;
static unsigned last_describe_request; /* the client's latest Describe, for the item-info line */

/* the server's answer to that Describe: a bronze sword, worn against a steel axe (a fixed sample) */
static void item_info_message(void)
{
    merc_Envelope e = merc_Envelope_init_zero;
    merc_ItemInfo &i = e.body.item_info;

    e.which_body = merc_Envelope_item_info_tag;
    i.request = last_describe_request;
    i.found = true;
    strcpy(i.name, "Bronze Sword");
    strcpy(i.description, "A short sword of bronze, the kind a guard carries. It is well balanced.");
    strcpy(i.condition, "It's showing signs of age.");
    i.compare_with_count = 1;
    strcpy(i.compare_with[0], "Steel Axe");
    i.row_count = 3;
    strcpy(i.row[0].label, "Strength");
    i.row[0].required = 20;
    i.row[0].unmet = true;
    i.row[0].diff_count = 1;
    strcpy(i.row[1].label, "Weapon");
    i.row[1].modifier = 12;
    i.row[1].diff_count = 1;
    i.row[1].diff[0] = -3;
    strcpy(i.row[2].label, "Hitpoints");
    i.row[2].modifier = 5;
    i.row[2].diff_count = 1;
    i.row[2].diff[0] = 5;
    send_message(e);
}

static void legacy_packet(const unsigned char *b)
{
    merc_Envelope e = merc_Envelope_init_zero;
    merc_LookAt &l = pending_look;
    static const int scroll_of[] = {0, 1, 3, 2, -1, 6, 7, 4, 5};

    switch (b[0]) {
    case 23:
        slot_message(merc_Slots_Kind_BACKPACK, b);
        break;
    case 24:
        slot_message(merc_Slots_Kind_WORN, b);
        break;
    case 46:
        slot_message(merc_Slots_Kind_SPELL, b);
        break;
    case 21:
    case 56:
        status_message(b);
        break;
    case 25:
        e.which_body = merc_Envelope_hand_tag;
        e.body.hand.sprite = get_s16(b + 1);
        e.body.hand.placement = (uint32_t)get_s16(b + 3);
        send_message(e);
        break;
    case 30:
    case 31:
    case 32:
    case 33:
    case 35:
    case 36:
    case 37:
    case 38:
        e.which_body = merc_Envelope_scroll_tag;
        e.body.scroll.direction = (uint32_t)scroll_of[b[0] - 30];
        send_message(e);
        break;
    case 47:
        e.which_body = merc_Envelope_play_sound_tag;
        e.body.play_sound.sample = get_u32(b + 1);
        e.body.play_sound.volume = get_s32(b + 5);
        e.body.play_sound.pan = get_s32(b + 9);
        send_message(e);
        break;
    case 29: // the look's first piece starts it again
        l = merc_LookAt{};
        l.worn_count = 14;
        l.worn[0] = get_u16(b + 1);
        l.worn[2] = get_u16(b + 3);
        l.worn[3] = get_u16(b + 5);
        l.worn[5] = get_u16(b + 7);
        l.worn[6] = get_u16(b + 9);
        l.worn[7] = get_u16(b + 11);
        l.worn[8] = get_u16(b + 13);
        l.quiet = b[15] != 0;
        break;
    case 39:
        l.worn[9] = get_u16(b + 1);
        l.sprite = get_u16(b + 3);
        l.points = get_u32(b + 5);
        l.hp = get_u32(b + 9);
        l.worn[10] = get_u16(b + 13);
        break;
    case 40: {
        unsigned nr = get_u16(b + 7);

        l.end = get_u16(b + 1);
        l.a_hp = get_u16(b + 3);
        l.a_end = get_u16(b + 5);
        l.cn = nr & 0x7fff;
        l.depot = (nr & 0x8000) != 0;
        l.id = get_u16(b + 9);
        l.mana = get_u16(b + 11);
        l.a_mana = get_u16(b + 13);
        break;
    }
    case 41:
        l.worn[1] = get_u16(b + 1);
        l.worn[4] = get_u16(b + 3);
        l.extended = b[5] != 0;
        l.pl_price = get_u32(b + 6);
        l.worn[11] = get_u16(b + 10);
        l.worn[12] = get_u16(b + 12);
        l.worn[13] = get_u16(b + 14);
        break;
    case 50:
        memcpy(l.name, b + 1, 15);
        e.which_body = merc_Envelope_look_at_tag;
        e.body.look_at = l;
        send_message(e);
        break;
    case 51:
        e.which_body = merc_Envelope_look_slots_tag;
        e.body.look_slots.first = b[1];
        e.body.look_slots.slot_count = (pb_size_t)(b[1] + 2 <= MAXSHOP ? 2 : MAXSHOP - b[1]);
        for (unsigned k = 0; k < e.body.look_slots.slot_count; k++) {
            e.body.look_slots.slot[k].sprite = get_u16(b + 2 + k * 6);
            e.body.look_slots.slot[k].price = get_u32(b + 4 + k * 6);
        }
        send_message(e);
        break;
    default: // the packets the server no longer sends
        break;
    }
}

/* ---- the capture, one slot's bytes in order ---- */

static unsigned char *stream;
static size_t stream_len, stream_pos;

static int load_capture(const char *file, int slot)
{
    FILE *fp = fopen(file, "rb");
    char line[64];

    if (!fp) {
        perror(file);
        return -1;
    }
    while (fgets(line, sizeof(line), fp)) {
        int s, len;

        if (sscanf(line, "#%d %d", &s, &len) != 2 || len < 0) {
            fprintf(stderr, "replay: bad record in %s\n", file);
            fclose(fp);
            return -1;
        }
        if (s == slot) {
            stream = (unsigned char *)realloc(stream, stream_len + len);
            if (fread(stream + stream_len, 1, len, fp) != (size_t)len) {
                break;
            }
            stream_len += len;
        } else {
            fseek(fp, len, SEEK_CUR);
        }
    }
    fclose(fp);
    return 0;
}

/* ---- the early stop (REPLAY_STOP): every output against its reference ---- */

struct watch {
    FILE *out;  /* what the replay writes */
    FILE *back; /* the same file, read back */
    FILE *ref;  /* the reference */
};
static struct watch watches[3];

/* out was opened from path; ref_env names its reference */
static void watch_open(int k, FILE *out, const char *path, const char *ref_env)
{
    const char *ref = getenv(ref_env);

    if (!getenv("REPLAY_STOP") || !*getenv("REPLAY_STOP") || !out) {
        return;
    }
    if (!ref || !(watches[k].ref = fopen(ref, "rb")) || !(watches[k].back = fopen(path, "rb"))) {
        fprintf(stderr, "replay: REPLAY_STOP needs %s and a readable %s\n", ref_env, path);
        exit(2);
    }
    watches[k].out = out;
}

/* the bytes written since the last call must equal the reference's next ones */
static void watch_check(const char *where)
{
    int k, a, b;

    for (k = 0; k < 3; k++) {
        if (!watches[k].out) {
            continue;
        }
        fflush(watches[k].out);
        clearerr(watches[k].back);
        while ((a = fgetc(watches[k].back)) != EOF) {
            if ((b = fgetc(watches[k].ref)) != a) {
                fprintf(stderr, "replay: differs from the reference at frame %s (REPLAY_STOP)\n", where);
                exit(3);
            }
        }
    }
}

/* the file is about to be closed */
static void watch_close(FILE *out)
{
    int k;

    for (k = 0; k < 3; k++) {
        if (watches[k].out == out) {
            watch_check("end");
            fclose(watches[k].back);
            fclose(watches[k].ref);
            watches[k].out = NULL;
        }
    }
}

/* ---- what the client does besides drawing (REPLAY_EVENTS) ---- */

static FILE *events_fp;
static char frame_label[16] = "-1";
static int last_cursor = -1;

/* the sound the client plays is an event; the real SdlSound still plays it
   (installed over it by game_main) */
class ReplaySound final : public Sound {
  public:
    explicit ReplaySound(Sound *real) : real(real)
    {}
    int init(void) override
    {
        return real->init();
    }
    int play(const char *file, int vol, int pan) override
    {
        if (events_fp) {
            fprintf(events_fp, "%s sound %s %d %d\n", frame_label, file, vol, pan);
        }
        return real->play(file, vol, pan);
    }

  private:
    Sound *real;
};

/* the real SdlPlatform with what the script drives replaced: the cursor (an
   event), the held keys, the setup screen's events, frames and clock, the
   connect thread, the file dialog and the browser (events); installed by
   game_main */
class ReplayPlatform final : public SdlPlatform {
  public:
    void set_cursor(int n) override;
    int key_down(int vk) override;
    int pump_events(void) override;
    void present(const uint16_t *fb, int w, int h) override;
    unsigned int ticks_ms(void) override;
    void sleep(int ms) override;
    int thread_start(void (*fn)(void *), void *arg, int stack_size) override;
    int file_dialog(int save, char *name, int len) override;
    void open_url(const char *url) override;
};

/* the cursor: an event when it changes, then the real one */

void ReplayPlatform::set_cursor(int n)
{
    if (events_fp && n != last_cursor) {
        fprintf(events_fp, "%s cursor %d\n", frame_label, n);
    }
    last_cursor = n;
    SdlPlatform::set_cursor(n);
}

/* ---- keys held by the script: "hold <vk>" / "release <vk>" (Shift 16, Ctrl 17,
   Alt 18); the client asks app().platform->key_down(), the real keyboard is not read ---- */

static unsigned char held[256];

int ReplayPlatform::key_down(int vk)
{
    return vk >= 0 && vk < 256 && held[vk];
}

/* ---- tiles poked by the script: "tile-set <flags hex> <ch_nr> <ch_status> <ch_sprite> <it_sprite> [<it_status>]"
   sets the tile the mouse is over (the last mouse line must have been over the world), "tile-restore"
   puts every poked tile back; the picture and the click then see an item or a character there ---- */

#define MAX_POKED 64

static struct poked {
    int index;
    struct cmap saved;
} poked[MAX_POKED];
static int npoked;

/* ---- input scripts (input.txt, setup-input.txt) ---- */

struct script {
    FILE *fp;
    char line[256];
    int pending, last;
};

static struct script game_script, setup_script;

/* ---- the setup screen: its OS calls are replaced the same way ---- */

static int in_setup, setup_frame, setup_delivered = -1;
static int game_frame; /* the game's frame, for its clock */
static FILE *setup_fp;
static void (*pending_thread)(void *);
static void *pending_arg;

static int play_input(struct script *sc, int frame);

/* one frame of the setup screen: first call delivers the frame's input, the
   next (after Start) runs the connect "thread" to its end, then no more */
int ReplayPlatform::pump_events(void)
{
    if (!in_setup) {
        return SdlPlatform::pump_events();
    }
    if (setup_delivered != setup_frame) {
        setup_delivered = setup_frame;
        if (play_input(&setup_script, setup_frame)) {
            return 1;
        }
    }
    if (pending_thread) {
        void (*fn)(void *) = pending_thread;

        pending_thread = NULL;
        fn(pending_arg);
        return 1;
    }
    return 0;
}

uint64_t fnv1a_bytes(const unsigned char *p, size_t n);
uint64_t fnv1a_step(uint64_t h, const unsigned char *p, size_t n);
static int picked(const char *list, int nr);
static void write_ppm(const char *dir, int nr, const unsigned short *pix);
static void write_rgb_ppm(const char *dir, int nr, const unsigned char *rgb);

/* the setup frame is hashed instead of shown */
void ReplayPlatform::present(const uint16_t *fb, int w, int h)
{
    if (!in_setup) {
        return;
    }
    if (setup_fp) {
        fprintf(setup_fp, "%d %016llx\n", setup_frame,
                (unsigned long long)fnv1a_bytes((const unsigned char *)fb, (size_t)w * h * 2));
    }
    if (getenv("REPLAY_FRAMES") && getenv("REPLAY_SETUP_PICK") && picked(getenv("REPLAY_SETUP_PICK"), setup_frame)) {
        write_ppm(getenv("REPLAY_FRAMES"), 10000 + setup_frame, fb);
    }
    watch_check(frame_label);
    if (++setup_frame > 3000) {
        fprintf(stderr, "replay: the setup screen never finished (the input script must end with Start)\n");
        exit(1);
    }
    snprintf(frame_label, sizeof(frame_label), "s%d", setup_frame);
}

/* the caret blinks by the clock: a frame is 15 ms, as the loop's sleep makes it; in the game a frame is
   a tick (1000 / 18 ms), so the item tooltip's delays fall on the same frames in every run */
unsigned int ReplayPlatform::ticks_ms(void)
{
    return (unsigned int)(in_setup ? setup_frame * 15 : game_frame * 1000 / 18);
}

void ReplayPlatform::sleep(int ms)
{
    if (!in_setup) {
        SdlPlatform::sleep(ms);
    }
}

/* the connect thread runs when the setup screen's loop next asks for events */
int ReplayPlatform::thread_start(void (*fn)(void *), void *arg, int stack_size)
{
    (void)stack_size;
    pending_thread = fn;
    pending_arg = arg;
    return 0;
}

int ReplayPlatform::file_dialog(int save, char *name, int len)
{
    if (events_fp) {
        fprintf(events_fp, "%s file-dialog %s %s\n", frame_label, save ? "save" : "load", save ? name : "");
    }
    snprintf(name, len, "test.moa");
    return 1;
}

void ReplayPlatform::open_url(const char *url)
{
    if (events_fp) {
        fprintf(events_fp, "%s open-url %s\n", frame_label, url);
    }
}

/* ---- the connection (platform/socket.h), installed by game_main ---- */

/* the bytes come from the capture; what the client sends is an event */
class ReplaySocket final : public Socket {
  public:
    int init(void) override
    {
        return 0;
    }

    int parse_ip(const char *text, uint32_t *addr) override
    {
        (void)text;
        *addr = 0;
        return 0;
    }

    int lookup(const char *host, uint32_t *addr) override
    {
        (void)host;
        *addr = 0;
        return 0;
    }

    int connect(uint32_t addr, int port) override
    {
        (void)addr;
        (void)port;
        return 0;
    }

    int send(const void *buf, int len) override
    {
        merc_Envelope sent;
        const unsigned char *b = (const unsigned char *)buf;

        if (len > (int)ENVELOPE_HEADER && envelope_decode(b + ENVELOPE_HEADER, len - ENVELOPE_HEADER, sent) &&
            sent.which_body == merc_Envelope_describe_tag) {
            last_describe_request = sent.body.describe.request; /* what "item-info" answers */
        }
        if (events_fp) {
            const unsigned char *p = (const unsigned char *)buf;
            int i;

            fprintf(events_fp, "%s send", frame_label);
            for (i = 0; i < len; i++) {
                fprintf(events_fp, " %02x", p[i]);
            }
            fputc('\n', events_fp);
        }
        return len;
    }

    /* hands out what is left; at the end Socket::again, like an idle server */
    int recv(void *buf, int len) override
    {
        size_t n = stream_len - stream_pos;

        if (!n) {
            return again;
        }
        if (n > (size_t)len) {
            n = len;
        }
        memcpy(buf, stream + stream_pos, n);
        stream_pos += n;
        return (int)n;
    }

    void set_nonblocking(void) override
    {}

    void close(void) override
    {}

    int last_error(void) override
    {
        return 0;
    }
};

/* a position given as "@<panel> x y" (input.txt) on the current layout */
static int panel_pos(const char *name, int *x, int *y)
{
    /* in enum ui_panel's order (layout.h) */
    static const char *names[UI_PANELS] = {"stats",  "vitals", "inv",      "money",     "worn", "char",
                                           "log",    "info",   "hotkeys",  "minimap",   "shop", "purse",
                                           "dialog", "spells", "autowalk", "logscroll", "menu"};
    static_assert(UI_PANELS == 17 && UI_VITALS == 1 && UI_SHOP == 10 && UI_LOGSCROLL == 15 && UI_MENU == 16,
                  "names[] follows enum ui_panel");
    int p;

    if (!strcmp(name, "screen")) { /* the whole window (the setup screen) */
        return 0;
    }
    if (!strcmp(name, "world")) {
        *x += client().layout.view_x;
        *y += client().layout.view_y;
        return 0;
    }
    for (p = 0; p < UI_PANELS; p++) {
        if (!strcmp(name, names[p])) {
            if (!client().layout.panels[p].w) {
                return 1; /* not in this layout: the event is left out */
            }
            *x += client().layout.panels[p].x;
            *y += client().layout.panels[p].y;
            return 0;
        }
    }
    return -1;
}

/* ---- input script: "<frame> mouse @<panel> <x> <y> <move|ldown|lup|rdown|rup>",
   "<frame> key <vk>", "<frame> text <text>" (Enter: "<frame> key 13"),
   "<frame> packet <32 hex digits>" (a server packet, handled by sv_cmd()
   as if it had arrived in a tick), "<frame> item-info" (the answer to the
   client's last Describe) ---- */

struct ZoneEffectLine {
    int zone, kind, percent, x0, x1;
};
static std::vector<ZoneEffectLine> zone_effects; /* the zone-effect lines so far, in force each frame */

static void apply_zone_effects(void)
{
    for (const ZoneEffectLine &z : zone_effects) {
        std::array<unsigned char, ZE_KINDS> strengths = {};

        for (int k = 1; k < ZE_KINDS; k++) {
            strengths[(size_t)k] = (unsigned char)client().world.zones.strength(z.zone, k);
        }
        strengths[(size_t)z.kind] = (unsigned char)z.percent;
        client().world.zones.set(z.zone, strengths);
        for (int ty = 0; ty < TILEY; ty++) {
            for (int tx = z.x0; tx < z.x1 && tx < TILEX; tx++) {
                client().world.map[tx + ty * TILEX].zone = (unsigned short)z.zone;
            }
        }
    }
}

/* plays the lines due at this frame; returns how many it consumed */
static int play_input(struct script *sc, int frame)
{
    int done = 0;

    apply_zone_effects();

    while (sc->fp) {
        int at, x, y, vk, n = 0;
        char what[16], arg[16];

        if (!sc->pending) {
            if (!fgets(sc->line, sizeof(sc->line), sc->fp)) {
                fclose(sc->fp);
                sc->fp = NULL;
                return done;
            }
            if (sc->line[0] == '#' || sc->line[0] == '\n') {
                continue;
            }
            sc->pending = 1;
        }
        if (sscanf(sc->line, "%d %15s %n", &at, what, &n) < 2) {
            fprintf(stderr, "replay: bad input line: %s", sc->line);
            exit(1);
        }
        if (at < sc->last) { /* a later frame before it would hold it back */
            fprintf(stderr, "replay: input out of frame order: %s", sc->line);
            exit(1);
        }
        sc->last = at;
        if (at > frame) {
            return done;
        }
        sc->pending = 0;
        done++;
        if (!strcmp(what, "mouse")) {
            static const char *states[] = {"move", "ldown", "rdown", "lup", "rup"}; /* MS_* order */
            char panel[16];
            int st;

            if (sscanf(sc->line + n, "@%15s %d %d %15s", panel, &x, &y, arg) != 4 ||
                (st = panel_pos(panel, &x, &y)) < 0) {
                fprintf(stderr, "replay: bad mouse line: %s", sc->line);
                exit(1);
            }
            if (st == 1) { /* a panel this layout doesn't have */
                continue;
            }
            for (st = 0; st < 5 && strcmp(arg, states[st]); st++) {
            }
            if (st == 5) {
                fprintf(stderr, "replay: bad mouse state: %s", sc->line);
                exit(1);
            }
            game_mouse(x, y, st);
        } else if (!strcmp(what, "key") && sscanf(sc->line + n, "%d", &vk) == 1) {
            if (vk == 13) {
                game_char(13); /* Enter arrives as a character */
            } else {
                game_key_down(vk);
            }
        } else if (!strcmp(what, "packet")) {
            unsigned char buf[16];
            unsigned int b;
            int i;

            for (i = 0; i < 16; i++) {
                if (sscanf(sc->line + n + i * 2, "%2x", &b) != 1) {
                    fprintf(stderr, "replay: bad packet: %s", sc->line);
                    exit(1);
                }
                buf[i] = (unsigned char)b;
            }
            legacy_packet(buf);
        } else if (!strcmp(what, "item-info")) {
            item_info_message();
        } else if (!strcmp(what, "expect-tile")) {
            /* the last mouse position must be over a tile of the world
               (a click there moves; tile_x/tile_y come from mouse_mapbox) */
            if (client().screen.tile_x < 0 || client().screen.tile_y < 0) {
                fprintf(stderr, "replay: frame %d: the mouse is over no tile of the world: %s", frame, sc->line);
                exit(1);
            }
        } else if (!strcmp(what, "hold") && sscanf(sc->line + n, "%d", &vk) == 1) {
            held[vk & 255] = 1;
        } else if (!strcmp(what, "release") && sscanf(sc->line + n, "%d", &vk) == 1) {
            held[vk & 255] = 0;
        } else if (!strcmp(what, "tile-set")) {
            unsigned int flags;
            int nr, status, sprite, item, item_status = 0, got;

            got = sscanf(sc->line + n, "%x %d %d %d %d %d", &flags, &nr, &status, &sprite, &item, &item_status);
            if (got < 5 || client().screen.tile_x < 0 || client().screen.tile_y < 0 || npoked == MAX_POKED) {
                fprintf(stderr, "replay: frame %d: bad tile-set (the mouse must be over a tile): %s", frame, sc->line);
                exit(1);
            }
            poked[npoked].index = client().screen.tile_x + client().screen.tile_y * TILEX;
            poked[npoked].saved = client().world.map[poked[npoked].index];
            client().world.map[poked[npoked].index].flags |= flags;
            client().world.map[poked[npoked].index].ch_nr = nr;
            client().world.map[poked[npoked].index].ch_status = status;
            client().world.map[poked[npoked].index].ch_sprite = sprite;
            client().world.map[poked[npoked].index].it_sprite = item;
            client().world.map[poked[npoked].index].it_status = item_status;
            npoked++;
        } else if (!strcmp(what, "spell-fx")) {
            /* spell-fx <kind>: the spell kind (0 = none) appears on the tile the mouse is over, as the server
               sends it, and starts its picture on the character standing there (only the GPU draws it) */
            int kind;

            if (sscanf(sc->line + n, "%d", &kind) != 1 || kind < 0 || kind > 255 || client().screen.tile_x < 0 ||
                client().screen.tile_y < 0) {
                fprintf(stderr, "replay: frame %d: bad spell-fx (the mouse must be over a tile): %s", frame, sc->line);
                exit(1);
            }
            struct cmap &tile = client().world.map[client().screen.tile_x + client().screen.tile_y * TILEX];

            if (kind && !tile.spell && tile.ch_nr) {
                client().world.spell_fx.start(tile.ch_nr, kind, client().world.ticker);
            }
            tile.spell = (unsigned char)kind;
        } else if (!strcmp(what, "tile-restore")) {
            while (npoked > 0) {
                npoked--;
                client().world.map[poked[npoked].index] = poked[npoked].saved;
            }
        } else if (!strcmp(what, "zone-fog")) {
            /* zone-fog <zone> <percent> <first column> <end column>: the tiles of those window columns are in
               the zone, whose fog is that strong (the GPU draws it, the software renderer does not) */
            int zone, percent, x0, x1;

            if (sscanf(sc->line + n, "%d %d %d %d", &zone, &percent, &x0, &x1) != 4 || zone < 1 || zone > 65535) {
                fprintf(stderr, "replay: bad zone-fog: %s", sc->line);
                exit(1);
            }
            std::array<unsigned char, ZE_KINDS> strengths = {};

            strengths[ZE_FOG] = (unsigned char)percent;
            client().world.zones.set(zone, strengths);
            for (int ty = 0; ty < TILEY; ty++) {
                for (int tx = x0; tx < x1 && tx < TILEX; tx++) {
                    client().world.map[tx + ty * TILEX].zone = (unsigned short)zone;
                }
            }
        } else if (!strcmp(what, "zone-effect")) {
            /* zone-effect <zone> <kind> <percent> <first column> <end column>: like zone-fog for any kind of
               Common/zone_effects.h (5 snow falling, 6 the snow's depth, 3 rain, 4 wet ground); what the zone
               already has stays, and it holds from then on (what the capture's server says about the zone later
               is put over again each frame) */
            ZoneEffectLine z;

            if (sscanf(sc->line + n, "%d %d %d %d %d", &z.zone, &z.kind, &z.percent, &z.x0, &z.x1) != 5 || z.zone < 1 ||
                z.zone > 65535 || z.kind < 1 || z.kind >= ZE_KINDS) {
                fprintf(stderr, "replay: bad zone-effect: %s", sc->line);
                exit(1);
            }
            zone_effects.push_back(z);
            apply_zone_effects();
        } else if (!strcmp(what, "wheel") && sscanf(sc->line + n, "%d", &vk) == 1) {
            game_mouse_wheel(vk);
        } else if (!strcmp(what, "text")) {
            char *c;

            for (c = sc->line + n; *c && *c != '\n'; c++) {
                game_char((unsigned char)*c);
            }
        } else {
            fprintf(stderr, "replay: bad input line: %s", sc->line);
            exit(1);
        }
    }
    return done;
}

/* ---- frames ---- */

uint64_t fnv1a_step(uint64_t h, const unsigned char *p, size_t n)
{
    while (n--) {
        h = (h ^ *p++) * 0x100000001b3ull;
    }
    return h;
}

uint64_t fnv1a_bytes(const unsigned char *p, size_t n)
{
    return fnv1a_step(0xcbf29ce484222325ull, p, n);
}

/* is frame nr in the list "a,b,c"? */
static int picked(const char *list, int nr)
{
    while (*list) {
        if (atoi(list) == nr) {
            return 1;
        }
        while (*list && *list != ',') {
            list++;
        }
        if (*list) {
            list++;
        }
    }
    return 0;
}

static void write_ppm(const char *dir, int nr, const unsigned short *pix)
{
    char file[512];
    FILE *fp;
    int n;

    snprintf(file, sizeof(file), "%s/frame-%04d.ppm", dir, nr);
    fp = fopen(file, "wb");
    if (!fp) {
        perror(file);
        return;
    }
    fprintf(fp, "P6\n%d %d\n255\n", app().renderer->width(), app().renderer->height());
    for (n = 0; n < app().renderer->width() * app().renderer->height(); n++) {
        const int r5 = pix[n] >> 11, g6 = (pix[n] >> 5) & 63, b5 = pix[n] & 31; /* widened as the screen shows it */
        unsigned char rgb[3] = {(unsigned char)((r5 << 3) | (r5 >> 2)), (unsigned char)((g6 << 2) | (g6 >> 4)),
                                (unsigned char)((b5 << 3) | (b5 >> 2))};
        fwrite(rgb, 1, 3, fp);
    }
    fclose(fp);
}

static void write_rgb_ppm(const char *dir, int nr, const unsigned char *rgb)
{
    char file[512];
    FILE *fp;

    snprintf(file, sizeof(file), "%s/frame-%04d.ppm", dir, nr);
    fp = fopen(file, "wb");
    if (!fp) {
        perror(file);
        return;
    }
    fprintf(fp, "P6\n%d %d\n255\n", app().renderer->width(), app().renderer->height());
    fwrite(rgb, 3, (size_t)app().renderer->width() * app().renderer->height(), fp);
    fclose(fp);
}

/* the size and hash of a file the setup screen wrote, as an event */
static void fold_file(const char *name)
{
    FILE *fp = fopen(name, "rb");
    uint64_t h = 0xcbf29ce484222325ull;
    size_t total = 0, n;
    unsigned char data[4096];

    if (!fp) {
        if (events_fp) {
            fprintf(events_fp, "file %s missing\n", name);
        }
        return;
    }
    while ((n = fread(data, 1, sizeof(data), fp)) > 0) {
        h = fnv1a_step(h, data, n);
        total += n;
    }
    fclose(fp);
    if (events_fp) {
        fprintf(events_fp, "file %s %zu bytes %016llx\n", name, total, (unsigned long long)h);
    }
}

int game_main(char *cmdline)
{
    const char *game = getenv("REPLAY_GAME"), *capture = getenv("REPLAY_CAPTURE"), *out = getenv("REPLAY_OUT");
    const char *frames = getenv("REPLAY_FRAMES"), *input_file = getenv("REPLAY_INPUT"), *slot = getenv("REPLAY_SLOT"),
               *every = getenv("REPLAY_EVERY");
    int nr, init = 0, ticks = 0, idle = 0, each = every ? atoi(every) : 50;
    FILE *fp;

    ReplaySocket socket;
    ReplaySound sound(app().sound);
    ReplayPlatform platform;
    SoftwareRenderer renderer;
    GpuRenderer gpu_renderer;
    /* REPLAY_GPU=1: the same session drawn by the GPU renderer (a real window and a GPU are needed, not the
       dummy video driver); its frames are written as pictures and not hashed (tests/screens/compare_gpu.sh) */
    const bool use_gpu = getenv("REPLAY_GPU") && *getenv("REPLAY_GPU") == '1';

    (void)cmdline;
    app().socket = &socket;
    app().sound = &sound;
    app().platform = &platform;
    app().renderer = use_gpu ? static_cast<Renderer *>(&gpu_renderer) : &renderer;
    if (!getenv("XDG_DATA_HOME") || !*getenv("XDG_DATA_HOME")) {
        /* the client keeps its machine ID in the user's data folder (and a packet can change it) */
        fprintf(stderr, "replay: set XDG_DATA_HOME to a scratch folder (check.sh does)\n");
        return 2;
    }
    if (getenv("REPLAY_WORK") && chdir(getenv("REPLAY_WORK"))) {
        perror(getenv("REPLAY_WORK"));
        return 1;
    }
    if (!game || !capture || !out) {
        fprintf(stderr, "replay: set REPLAY_GAME, REPLAY_CAPTURE and REPLAY_OUT\n");
        return 2;
    }
    if (load_capture(capture, slot ? atoi(slot) : 1)) {
        return 1;
    }
    snprintf(app().data_dir, sizeof(app().data_dir), "%s/", game);

    app().platform->window_create();
    client().settings.load();
    init_engine();
    if (app().renderer->init(MODEX, MODEY)) {
        fprintf(stderr, "replay: render_init failed\n");
        return 1;
    }
    app().renderer->init_sprites();

    if (getenv("REPLAY_EVENTS") && !(events_fp = fopen(getenv("REPLAY_EVENTS"), "w"))) {
        perror(getenv("REPLAY_EVENTS"));
        return 1;
    }
    watch_open(1, events_fp, getenv("REPLAY_EVENTS"), "REPLAY_REF_EVENTS");
    if (getenv("REPLAY_SETUP_INPUT")) {
        /* the real setup screen, then (its Start) the login */
        if (!(setup_script.fp = fopen(getenv("REPLAY_SETUP_INPUT"), "r")) ||
            (getenv("REPLAY_SETUP") && !(setup_fp = fopen(getenv("REPLAY_SETUP"), "w")))) {
            perror(getenv("REPLAY_SETUP_INPUT"));
            return 1;
        }
        watch_open(2, setup_fp, getenv("REPLAY_SETUP"), "REPLAY_REF_SETUP");
        in_setup = 1;
        snprintf(frame_label, sizeof(frame_label), "s0");
        options();
        in_setup = 0;
        if (setup_fp) {
            watch_close(setup_fp);
            fclose(setup_fp);
        }
        if (app().quit || client().net.status != 1) {
            fprintf(stderr, "replay: the setup screen did not log in (quit %d, status %d)\n", app().quit,
                    client().net.status);
            return 1;
        }
        fold_file("merc.toml");
        fold_file("test.moa");
        strcpy(frame_label, "-1");
    }

    /* what engine() sets up before its loop */
    reset_skill_order();
    app().init_done = 1;
    client().input.mx = client().input.my = 0; /* the mouse rests in the top left corner */

    {
        int w, h;

        if (!getenv("REPLAY_SIZE") || sscanf(getenv("REPLAY_SIZE"), "%dx%d", &w, &h) != 2 ||
            app().renderer->resize(w, h, 1)) {
            fprintf(stderr, "replay: REPLAY_SIZE (WxH) is needed\n");
            return 1;
        }
        layout_modern(w, h);
    }

    if (!getenv("REPLAY_SETUP_INPUT")) {
        if (getenv("REPLAY_EVENTS") && !(events_fp = fopen(getenv("REPLAY_EVENTS"), "w"))) {
            perror(getenv("REPLAY_EVENTS"));
            return 1;
        }
        watch_open(1, events_fp, getenv("REPLAY_EVENTS"), "REPLAY_REF_EVENTS");
        Connection::connect_thread(NULL);
    }

    if (input_file && !(game_script.fp = fopen(input_file, "r"))) {
        perror(input_file);
        return 1;
    }

    fp = fopen(out, "w");
    if (!fp) {
        perror(out);
        return 1;
    }
    watch_open(0, fp, out, "REPLAY_REF_OUT");
    /* engine()'s frame: read, process a tick, draw; until the session ends
	   (SV_EXIT) or the capture runs dry */
    for (nr = 0; !client().logout.do_exit && idle < 2; nr++) {
        game_frame = nr;
        snprintf(frame_label, sizeof(frame_label), "%d", nr);
        client().net.receive();
        if (client().net.apply_tick()) {
            init = 1;
            ticks++;
            idle = 0;
        } else {
            idle++;
        }
        play_input(&game_script, nr);
        eng_display(init);
        const bool pick = frames && (getenv("REPLAY_PICK") ? picked(getenv("REPLAY_PICK"), nr) : nr % each == 0);

        if (use_gpu) {
            std::vector<unsigned char> rgb;

            fprintf(fp, "%d %d gpu\n", nr, ticks);
            app().renderer->flip(); /* the software frame is read from memory; the GPU's quads are drawn by flip() */
            if (pick && gpu_renderer.read_canvas(rgb)) {
                write_rgb_ppm(frames, nr, rgb.data());
            }
        } else {
            fprintf(fp, "%d %d %016llx\n", nr, ticks,
                    (unsigned long long)fnv1a_bytes((const unsigned char *)renderer.frame(),
                                                    (size_t)app().renderer->width() * app().renderer->height() * 2));
            if (pick) {
                write_ppm(frames, nr, renderer.frame());
            }
        }
        watch_check(frame_label);
    }
    watch_close(fp);
    fclose(fp);
    if (events_fp) {
        watch_close(events_fp);
        fclose(events_fp);
    }
    if (game_script.fp) { /* a line left after the last frame would silently test nothing */
        fprintf(stderr, "replay: the input script has lines after the last frame (%d)\n", nr - 1);
        return 1;
    }
    fprintf(stderr, "replay: %d frames, %d ticks, %zu of %zu bytes\n", nr, ticks, stream_pos, stream_len);
    return 0;
}
