/*
 * Platform layer: everything the game needs from the OS for its window,
 * display, input and timing. The game draws each frame into an 800x600
 * RGB565 buffer in memory (render.cpp) and hands it to plat_present() once.
 *
 * Backend: platform_sdl.cpp (SDL3) on every platform, with sound_sdl.cpp, and
 * net_win32.cpp + sys_win32.cpp on Windows or net_posix.cpp + sys_posix.cpp on
 * Linux for networking and the system services.
 *
 * Key codes are Windows virtual-key codes (VK_*) on every platform: the game
 * logic is written against them (e.g. 'p' == VK_F1), so other backends
 * translate their key events to VK codes.
 */
#ifndef OPENMERC_PLATFORM_H
#define OPENMERC_PLATFORM_H

#include <stdint.h>

/* C linkage: the screen replay wraps some of these at link time (-Wl,--wrap,
   which sees unmangled names) */
extern "C" {

/* ---- implemented by the backend ---- */

/* create the (still hidden) game window; returns the backend's handle */
void *plat_window_create(void);

/* show the w x h game window, starting as a normal window (the setup screen);
   the frame is scaled to fit with black bars. 0 = ok */
int plat_video_init(int w, int h);
void plat_video_deinit(void);
/* a new frame size: integer_scale = shown at the largest whole-number
   scale that fits (sharp pixels), else stretched with black bars */
int plat_video_resize(int w, int h, int integer_scale);
void plat_window_pixels(int *w, int *h); /* the window's size in pixels */
void plat_window_min_size(int w, int h); /* the smallest window (0, 0: none) */

/* switch between borderless fullscreen and a window (also Alt+Enter) */
void plat_set_fullscreen(int on);

/* present one finished w x h RGB565 frame */
void plat_present(const uint16_t *fb, int w, int h);

/* 0 while the window is minimised (nothing needs to be drawn) */
int plat_window_visible(void);

/* handle at most one pending window event; returns 1 if one was handled */
int plat_pump_events(void);

/* 1 while the key (VK code) is held down */
int plat_key_down(int vk);

unsigned int plat_ticks_ms(void);
void plat_sleep(int ms);

/* mouse cursor n (resource cursors 1..9, 0 = none) */
void plat_set_cursor(int n);

/* total physical RAM in bytes */
unsigned long long plat_total_ram(void);

/* put a w x h RGB565 frame on the clipboard as an image; 0 = ok */
int plat_copy_screenshot(const uint16_t *fb, int w, int h);

/* ---- messages, threads, system ---- */

/* message box; error!=0 shows it as an error */
void plat_message(const char *title, const char *text, int error);

/* yes/no question; returns 1 for yes */
int plat_confirm(const char *title, const char *text);

/* run fn(arg) on a new thread; 0 = ok */
int plat_thread_start(void (*fn)(void *), void *arg, int stack_size);

/* 0 = first client instance, 1 = another one is running, -1 = error */
int plat_instance_check(void);

/* report system details to the server, one "|key=value" line per call
   of say_line (the server logs these exactly as the original sent them) */
void plat_system_info(void (*say_line)(char *line));

/* per-machine ID the server uses to recognise a computer (0/0 = none yet) */
void plat_load_unique(unsigned int *u1, unsigned int *u2);
void plat_save_unique(unsigned int u1, unsigned int u2);

/* open a web page in the user's browser */
void plat_open_url(const char *url);

/* mutex for data shared with the connect thread */
void *plat_mutex_create(void);
void plat_mutex_lock(void *m);
void plat_mutex_unlock(void *m);

/* modal file dialog for character files (*.moa); save!=0 for "save as".
   name: in = suggested file name (save), out = chosen path. 1 = chosen */
int plat_file_dialog(int save, char *name, int len);

/* ---- networking: the one TCP connection to the server ---- */

#define PLAT_NET_AGAIN (-1) /* would block / interrupted: try again later */
#define PLAT_NET_ERROR (-2) /* connection is broken */

int plat_net_init(void);                                 /* 0 = ok */
int plat_net_parse_ip(const char *text, uint32_t *addr); /* dotted IP; 0 = ok */
int plat_net_lookup(const char *host, uint32_t *addr);   /* DNS; 0 = ok */
int plat_net_connect(uint32_t addr, int port);           /* addr in network order; 0 = ok */
int plat_net_send(const void *buf, int len);             /* bytes sent, or PLAT_NET_* */
int plat_net_recv(void *buf, int len);                   /* bytes received (0 = closed), or PLAT_NET_* */
void plat_net_set_nonblocking(void);
void plat_net_close(void);
int plat_net_last_error(void); /* OS error code, for messages */

/* ---- implemented by the game, called by the backend ---- */

int game_main(char *cmdline);             /* program entry after platform start-up */
void game_key_down(int vk);               /* VK code */
void game_char(int c);                    /* typed character */
void game_mouse(int x, int y, int state); /* game coordinates (0..w-1, 0..h-1), MS_* state */
void game_close_request(void);            /* window close button */
void game_window_resized(void);
void game_mouse_wheel(int dir);
/* the wheel turned: 1 away from the player (up), -1 towards */ /* the window changed size (fullscreen, resized) */
}

#endif
