#include "core/compat.h"
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#pragma hdrstop
#include "platform/platform.h"
#include "app/app.h"
#include "platform/keys.h"
#include "platform/sound.h"
#include "app/setup_screen.h"
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "game/layout.h"
#include "game/purse.h"
#include "app/cmdline.h"
#include "app/client_root.h"
//#include "minilzo.h"

extern int RED, GREEN, BLUE, RGBM, MAXXOVER;
extern const char *DDERR;
extern int render_cache_hit, render_cache_miss, MAXCACHE, invisible, cachex, cachey, MAXXOVER;
extern int pskip, pidle;
extern int maxmem, usedmem, maxvid, usedvid;
extern int noshop;
void render_invalidate_cache(void);
void conv_init(void);
int init_pnglib(void);

extern int cursor_type;

void cmd(int cmd, int x, int y);

int quit = 0;

void engine(void);

char input[128];
int in_len = 0;
int cur_pos = 0;
int hist_nr = 0;
int view_pos = 0;
int tabmode = 0;
int tabstart = 0;
int logstart = 0;
int chat_open = 0; /* modern layout: the chat line takes typing (Enter opens it) */
int logtimer = 0;

void render_invalidate_alpha(void);

#define xisalpha(a) (((a) == '#') || (isalpha(a)))

void complete_word(void)
{
    int n = 0, z, pos;
    char buf[40];

    if (cur_pos < 1) {
        return;
    }

    for (z = cur_pos - 1; z >= 0; z--) {
        if (!xisalpha(input[z])) {
            z++;
            break;
        }
    }
    if (z < 0) {
        z = 0;
    }
    while (z < cur_pos && n < 39) {
        buf[n++] = input[z++];
    }
    buf[n] = 0;

    if (n < 1) {
        return;
    }

    for (z = tabstart; z < MWORD; z++) {
        if (!strncmp(buf, client().settings.words[z], n) && strlen(client().settings.words[z]) > (unsigned)n) {
            pos = cur_pos;
            while (pos < 115 && client().settings.words[z][n]) {
                input[pos++] = client().settings.words[z][n++];
            }
            if (pos < 115) {
                input[pos++] = ' ';
            }
            in_len = pos;
            tabmode = 1;
            tabstart = z + 1;
            return;
        }
    }
    tabmode = 0;
    tabstart = 0;
    in_len = cur_pos;
}

void add_word(char *buf)
{
    int n;

    for (n = 0; n < MWORD - 1; n++) {
        if (!strcmp(client().settings.words[n], buf)) {
            break;
        }
    }

    memmove(client().settings.words[1], client().settings.words[0], n * 40);
    memcpy(client().settings.words[0], buf, 40);
}

void add_words(void)
{
    char buf[40];
    int z1 = 0, z2;

    while (input[z1]) {
        z2 = 0;
        while (xisalpha(input[z1]) && z2 < 39) {
            buf[z2++] = input[z1++];
        }
        buf[z2] = 0;
        add_word(buf);
        while (input[z1] && !xisalpha(input[z1])) {
            z1++;
        }
    }
}

extern int blockcnt, blocktot, blockgc;
int mx = 0, my = 0;

void say(char *input)
{
    int n;
    unsigned char buf[16];
    buf[0] = CL_CMD_INPUT1;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = input[n];
    }
    xsend(buf);

    buf[0] = CL_CMD_INPUT2;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = input[n + 15];
    }
    xsend(buf);

    buf[0] = CL_CMD_INPUT3;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = input[n + 30];
    }
    xsend(buf);

    buf[0] = CL_CMD_INPUT4;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = input[n + 45];
    }
    xsend(buf);

    buf[0] = CL_CMD_INPUT5;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = input[n + 60];
    }
    xsend(buf);

    buf[0] = CL_CMD_INPUT6;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = input[n + 75];
    }
    xsend(buf);

    buf[0] = CL_CMD_INPUT7;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = input[n + 90];
    }
    xsend(buf);

    buf[0] = CL_CMD_INPUT8;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = input[n + 105];
    }
    xsend(buf);
}

int do_ticker = 1;
extern int gamma_level;
extern int usedvidmem;

extern int alphapix, fullpix;

/* ---- input handlers, called by the platform layer (platform.h) ---- */

void game_key_down(int vk)
{
    int keys;
    extern int xmove;

    if (setup_active()) {
        setup_key_down(vk);
        return;
    }
    if (purse_active()) {
        purse_key(vk);
        return;
    }

    keys = 0;
    if (plat_key_down(VK_SHIFT)) {
        keys |= 1;
    }
    if (plat_key_down(VK_CONTROL)) {
        keys |= 2;
    }

    switch (vk) {
    case 27:
        cmd(CL_CMD_RESET, 0, 0);
        client().world.show_shop = 0;
        noshop = QSIZE * 12;
        xmove = 0;
        break; //ESC
    case 'p':
        if (keys) {
            button_command(16);
        } else {
            cmd(CL_CMD_MODE, 2, 0);
        }
        break; //F1
    case 'q':
        if (keys) {
            button_command(17);
        } else {
            cmd(CL_CMD_MODE, 1, 0);
        }
        break; //F2
    case 'r':
        if (keys) {
            button_command(18);
        } else {
            cmd(CL_CMD_MODE, 0, 0);
        }
        break; //F3
    case 's':
        if (keys) {
            button_command(19);
        } else {
            client().settings.pdata.show_proz = 1 - client().settings.pdata.show_proz;
        }
        break; //F4
    case 't':
        if (keys) {
            button_command(20); //F5
        } else {
            client().settings.do_alpha++;
        }
        if (client().settings.do_alpha == 3) {
            client().settings.do_alpha = 0;
        }
        render_invalidate_alpha();
        break;
    case 'u':
        if (keys) {
            button_command(21);
        } else {
            client().settings.pdata.hide = 1 - client().settings.pdata.hide;
        }
        break; //F6
    case 'v':
        if (keys) {
            button_command(22);
        } else {
            client().settings.pdata.show_names = 1 - client().settings.pdata.show_names;
        }
        break; //F7
    case 'w':
        if (keys) {
            button_command(23);
        }
        break; //F8
    case 'x':
        if (keys) {
            button_command(24);
        } else {
            render_savescreen();
        }
        break; //F9
    case 'y':
        if (keys) {
            button_command(25);
        } else {
            gamma_level += 250;
            if (gamma_level > 6000) {
                gamma_level = 5000;
            }
            xlog(2, "Set gamma correction to %1.2f", gamma_level / 5000.0);
            render_invalidate_cache();
        }
        break; // F10
    case 'z':
        if (keys) {
            button_command(26);
        } else {
            xlog(2, " "); //F11
            xlog(2, "Client Version %d.%02d.%02d", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);
            xlog(2, "Server Version %d.%02d.%02d", client().net.ser_ver >> 16, (client().net.ser_ver >> 8) & 255,
                 client().net.ser_ver & 255);
            xlog(2, "MAXX=%d, MAXY=%d, MAXXO=%d", MAXX, MAXY, MAXXOVER);
            xlog(2, "R=%04X, G=%04X, B=%04X", RED, GREEN, BLUE);
            xlog(2, "RGBM=%d", RGBM);
            xlog(2, "MAXCACHE=%d", MAXCACHE);
            xlog(2, "Hit=%d, Miss=%d, Invis=%d", render_cache_hit, render_cache_miss, invisible);
            xlog(2, "Ratio=%.2f%%", 100.0 / (render_cache_hit + render_cache_miss) * render_cache_hit);
            xlog(2, "Skip=%d%% Idle=%d%%", pskip, pidle);
            xlog(2, "MaxMem=%dK, UsedMem=%dK", maxmem >> 10, usedmem >> 10);
            xlog(2, "MemBlocks=%d (T=%d,GC=%d)", blockcnt, blocktot, blockgc);
            xlog(2, "MaxVid=%dK, UsedVid=%dK", (maxvid * 32 * 32 * 2) >> 10, (usedvid * 32 * 32 * 2) >> 10);
            xlog(2, "cachex=%d, cachey=%d, MAXXOVER=%d", cachex, cachey, MAXXOVER);
            xlog(2, "usedvidmemflag=%d", usedvidmem);
            xlog(2, "alphapix=%d, fullpix=%d, ratio=%.2f", alphapix, fullpix,
                 100.0 / (alphapix + fullpix + 1) * alphapix);

            //                                do_ticker=1-do_ticker;
        }
        break;

    case '{':
        if (keys) {
            button_command(27);
        } else {
            cmd_exit();
        }
        break; //F12

    // text editor
    case 9:
        complete_word();
        break;

    case 8:
        if (cur_pos && in_len) //BACKSPACE
        {
            if (tabmode) {
                in_len = cur_pos;
                tabmode = 0;
                tabstart = 0;
            }
            if (cur_pos > in_len) {
                cur_pos = in_len;
            }
            memmove(input + cur_pos - 1, input + cur_pos, 120 - cur_pos);
            in_len--;
            cur_pos--;
        }
        break;
    case 46:
        if (in_len) // DEL
        {
            if (tabmode) {
                in_len = cur_pos;
                tabmode = 0;
                tabstart = 0;
            } else {
                memmove(input + cur_pos, input + cur_pos + 1, 120 - cur_pos);
                in_len--;
            }
        }
        break;
    case 33:
        if (logstart < 22 * 10 - 2 * client().layout.log_lines) { /* the log keeps 22 * 10 lines */
            logstart += client().layout.log_lines / 2;
            logtimer = TICKS * 30;
        }
        break;
    case 34:
        if (logstart > 0) {
            logstart -= client().layout.log_lines / 2;
            logtimer = TICKS * 30;
        }
        break;
    case 36:
        cur_pos = 0;
        tabmode = 0;
        tabstart = 0;
        break; // HOME
    case 35:
        cur_pos = in_len;
        tabmode = 0;
        tabstart = 0;
        break; // END
    case 37:
        if (cur_pos) {
            cur_pos--;
        }
        tabmode = 0;
        tabstart = 0;
        break;
    case 39:
        if (cur_pos < 115) {
            cur_pos++;
        }
        tabmode = 0;
        tabstart = 0;
        break;
    case 38:
        if (hist_nr < 19) {
            memcpy(client().settings.history[hist_nr], input, 128);
            client().settings.hist_len[hist_nr] = in_len;
            hist_nr++;

            memcpy(input, client().settings.history[hist_nr], 128);
            in_len = cur_pos = client().settings.hist_len[hist_nr];

            tabmode = 0;
            tabstart = 0;
        }
        break;
    case 40:
        if (hist_nr > 0) {
            memcpy(client().settings.history[hist_nr], input, 128);
            client().settings.hist_len[hist_nr] = in_len;

            hist_nr--;

            memcpy(input, client().settings.history[hist_nr], 128);
            in_len = cur_pos = client().settings.hist_len[hist_nr];

            tabmode = 0;
            tabstart = 0;
        }
        break;
        /*           default:          xlog(3,"key=%d",vk);
               break;*/
    }
}

void game_char(int c)
{
    if (setup_active()) {
        setup_char(c);
        return;
    }
    if (purse_active()) {
        purse_char(c);
        return;
    }
    if (client().layout.modern && !chat_open) { /* the modern layout: Enter opens the chat line first */
        if (c == 13) {
            chat_open = 1;
        }
        return;
    }

    switch (c) {
    case 13:
        chat_open = 0; /* sent (or nothing to send): the next Enter opens it again */
        if (in_len == 0) {
            break;
        }

        if (tabmode) {
            tabmode = 0;
            tabstart = 0;
            in_len--;
        }

        memmove(client().settings.history[2], client().settings.history[1], 18 * 128);
        memmove(&client().settings.hist_len[2], &client().settings.hist_len[1], sizeof(int) * 18);

        memcpy(client().settings.history[1], input, 128);
        client().settings.hist_len[1] = in_len;

        input[in_len] = 0;
        in_len = 0;
        cur_pos = 0;
        view_pos = 0;
        hist_nr = 0;

        add_words();

        say(input);

        break;

    default:
        if (c > 31 && c < 128 && in_len < 115) {
            if (tabmode) {
                if (!isalnum((char)c)) {
                    in_len--;
                }
                cur_pos = in_len;
                tabmode = 0;
                tabstart = 0;
            }
            if (cur_pos > in_len) {
                cur_pos = in_len;
            }
            memmove(input + cur_pos + 1, input + cur_pos, 120 - cur_pos);
            input[cur_pos] = (char)c;
            in_len++;
            cur_pos++;
        }
        break;
    }
}

/* the mouse wheel: over the chat it scrolls the chat's history (as Page
   Up/Down), dir 1 = back */
void game_mouse_wheel(int dir)
{
    if (setup_active() || !ui_inside(UI_LOG, mx, my)) {
        return;
    }
    logstart = max(0, min(22 * 10 - client().layout.log_lines, logstart + dir * 3)); /* the log keeps 22 * 10 lines */
    logtimer = TICKS * 30;
}

void game_mouse(int x, int y, int state)
{
    if (setup_active()) {
        setup_mouse(x, y, state);
        return;
    }
    mouse(x, y, state);
    if (state == MS_MOVE) {
        mx = x;
        my = y;
    }
}

/* window close button: same as leaving from the game (tavern rules apply) */
/* set once the game itself runs (after the setup screen) */
static int game_started;

/* the layout for the window: the modern one follows its size (whole-number
   scale), the classic one stays 800x600, stretched to fit; the setup
   screen is always 800x600 */
static void apply_layout(void)
{
    extern unsigned int inv_pos, skill_pos;
    int ww, wh, cw, ch;

    if (!game_started) {
        return;
    }
    if (client().settings.ui_classic || setup_active()) {
        plat_window_min_size(0, 0);
        if (client().layout.modern || MAXX != MODEX || MAXY != MODEY) {
            layout_classic();
            render_resize(MODEX, MODEY, 0);
            inv_pos = skill_pos = 0;
        }
        return;
    }
    plat_window_min_size(UI_MIN_W, UI_MIN_H);
    plat_window_pixels(&ww, &wh);
    ui_canvas_for_window(ww, wh, &cw, &ch);
    if (client().layout.modern && cw == MAXX && ch == MAXY) {
        return;
    }
    if (render_resize(cw, ch, 1) == 0) {
        layout_modern(cw, ch);
        inv_pos = skill_pos = 0;
    }
}

void game_window_resized(void)
{
    apply_layout();
}

void game_close_request(void)
{
    if (setup_active()) {
        setup_close_request();
        return;
    }
    cmd_exit();
}

/* program entry, called by the platform backend */
int game_main(char *cmdline)
{
    char buf[2048];
    int tmp;

    if (parse_cmd(cmdline) < 0) {
        snprintf(buf, sizeof(buf), "Unknown command line: %s\n\n" CMDLINE_USAGE, cmdline);
        plat_message("Error", buf, 1);
        return 0;
    }

    /* one client at a time, except when playing on a local server */
    tmp = plat_instance_check();
    if (tmp < 0 || (tmp == 1 && strcmp(app().server.host, "127.0.0.1"))) {
        plat_message("Error", "Another instance of " MNAME " is already running.", 1);
        return 0;
    }

    plat_window_create();

    client().settings.load();
    init_engine();

    /* the window and graphics come first: the setup screen is drawn in the
	   game window with the game's font (the old Win32 dialog came before) */
    if ((tmp = render_init(MODEX, MODEY)) != 0) {
        sprintf(buf,
                "Display init failed with code %d.\n"
                "Error=%s\n"
                "Client Version %d.%02d.%02d\n"
                "MAXX=%d, MAXY=%d\n"
                "R=%04X, G=%04X, B=%04X\n"
                "RGBM=%d\n"
                "MAXCACHE=%d\n",
                -tmp, DDERR, VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255, MAXX, MAXY, RED, GREEN, BLUE, RGBM,
                MAXCACHE);
        plat_message("Display init failed.", buf, 1);
        exit(1);
    }

    init_xalloc();
    conv_init();
    init_pnglib();
    render_init_sprites();

    options();
    if (quit) {
        exit(0);
    }

    /* setup screen in a window, the game fullscreen (Alt+Enter toggles) */
    plat_set_fullscreen(1);
    game_started = 1;
    apply_layout();

    init_sound();

    /* reported to the server once logged in, as before */
    sprintf(buf, "|R=%04X, G=%04X, B=%04X, RGBM=%d", RED, GREEN, BLUE, RGBM);
    say(buf);

    if (RGBM == -1) {
        sprintf(buf, "|unknown card: R=%04X G=%04X B=%04X", RED, GREEN, BLUE);
        say(buf);
    }

    plat_system_info(say);

    engine();

    render_deinit();

    client().settings.save();

    return 0;
}
