/*
 * Platform layer: everything the game needs from the OS for its window,
 * display, input and timing. The game draws each frame into an 800x600
 * RGB565 buffer in memory (dd.c) and hands it to plat_present() once.
 *
 * Backends: platform_win32.c (GDI). An SDL2 backend follows in Phase 4.
 *
 * Key codes are Windows virtual-key codes (VK_*) on every platform: the game
 * logic is written against them (e.g. 'p' == VK_F1), so other backends
 * translate their key events to VK codes.
 */
#ifndef OPENMERC_PLATFORM_H
#define OPENMERC_PLATFORM_H

#include <stdint.h>

/* ---- implemented by the backend ---- */

/* create the (still empty) game window; returns the native handle, which
   the Win32 setup dialog uses as its parent */
void *plat_window_create(void);

/* show the window for play: borderless fullscreen with the w x h frame
   scaled to fit; Alt+Enter toggles a resizable window. 0 = ok */
int  plat_video_init(int w, int h);
void plat_video_deinit(void);

/* present one finished w x h RGB565 frame */
void plat_present(const uint16_t *fb, int w, int h);

/* 0 while the window is minimised (nothing needs to be drawn) */
int  plat_window_visible(void);

/* handle at most one pending window event; returns 1 if one was handled */
int  plat_pump_events(void);

/* 1 while the key (VK code) is held down */
int  plat_key_down(int vk);

unsigned int plat_ticks_ms(void);
void plat_sleep(int ms);

/* mouse cursor n (resource cursors 1..9, 0 = none) */
void plat_set_cursor(int n);

/* total physical RAM in bytes */
unsigned long long plat_total_ram(void);

/* put a w x h RGB565 frame on the clipboard as an image; 0 = ok */
int  plat_copy_screenshot(const uint16_t *fb, int w, int h);

/* native window handle (HWND on Windows), for backend-internal use */
void *plat_native_window(void);

/* ---- messages, threads, system ---- */

/* message box; error!=0 shows it as an error */
void plat_message(const char *title, const char *text, int error);

/* yes/no question; returns 1 for yes */
int  plat_confirm(const char *title, const char *text);

/* run fn(arg) on a new thread; 0 = ok */
int  plat_thread_start(void (*fn)(void *), void *arg, int stack_size);

/* 0 = first client instance, 1 = another one is running, -1 = error */
int  plat_instance_check(void);

/* report system details to the server, one "|key=value" line per call
   of say_line (the server logs these exactly as the original sent them) */
void plat_system_info(void (*say_line)(char *line));

/* per-machine ID the server uses to recognise a computer (0/0 = none yet) */
void plat_load_unique(unsigned int *u1, unsigned int *u2);
void plat_save_unique(unsigned int u1, unsigned int u2);

/* open a web page in the user's browser */
void plat_open_url(const char *url);

/* ---- setup screen (account, options, Start/Quit) ---- */

/* show the setup screen; returns when the game starts or the player quits
   (the game sets `quit` in that case) */
void plat_setup_dialog(void);

/* status line on the setup screen (called from the connect thread) */
void plat_setup_status(const char *text);

/* server's message of the day, shown on the setup screen */
void plat_setup_motd(const char *text);

/* login succeeded: close the setup screen (called from the connect thread) */
void plat_setup_close(void);

/* ---- networking: the one TCP connection to the server ---- */

#define PLAT_NET_AGAIN (-1)   /* would block / interrupted: try again later */
#define PLAT_NET_ERROR (-2)   /* connection is broken */

int  plat_net_init(void);                                  /* 0 = ok */
int  plat_net_parse_ip(const char *text, uint32_t *addr);  /* dotted IP; 0 = ok */
int  plat_net_lookup(const char *host, uint32_t *addr);    /* DNS; 0 = ok */
int  plat_net_connect(uint32_t addr, int port);            /* addr in network order; 0 = ok */
int  plat_net_send(const void *buf, int len);              /* bytes sent, or PLAT_NET_* */
int  plat_net_recv(void *buf, int len);                    /* bytes received (0 = closed), or PLAT_NET_* */
void plat_net_set_nonblocking(void);
void plat_net_close(void);
int  plat_net_last_error(void);                            /* OS error code, for messages */

/* ---- implemented by the game, called by the backend ---- */

int  game_main(char *cmdline);      /* program entry after platform start-up */
void game_key_down(int vk);         /* VK code */
void game_char(int c);              /* typed character */
void game_mouse(int x, int y, int state);  /* game coordinates (0..w-1, 0..h-1), MS_* state */
void game_close_request(void);      /* window close button */

#endif
