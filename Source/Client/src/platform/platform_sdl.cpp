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
 * SdlPlatform (platform_sdl.h), the SDL3 Platform: window, display, input,
 * timing, cursors, dialogs, threads, clipboard (see platform.h). The socket
 * is in net_*.cpp, the per-OS services in sys_*.cpp, the program's entry in
 * main_sdl.cpp.
 *
 * The game draws each 800x600 RGB565 frame in memory (render.cpp). present()
 * uploads it to one streaming texture; SDL's logical presentation scales it
 * to the window with the aspect ratio kept (black bars) and maps the mouse
 * back to game coordinates. Nearest-neighbour scaling, like the old GDI
 * backend's StretchDIBits with COLORONCOLOR.
 *
 * Fullscreen is borderless desktop fullscreen (no display mode change).
 * Alt+Enter toggles a normal resizable window.
 *
 * Key events are translated to Windows VK codes, which the game logic uses
 * on every platform (platform.h, keys.h).
 */
#include "core/compat.h"
#include <stdio.h>
#include <SDL3/SDL.h>
#include "platform/platform_sdl.h"
#include "platform/keys.h"
#include "core/common.h" /* MNAME */
#include "core/client.h" /* MS_* mouse states, VERSION */

/* ---- cursors: the original .cur files, read without Win32 ---- */

static uint16_t rd16(const unsigned char *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t rd32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* first image of a CUR file: BITMAPINFOHEADER, 1/4/8-bit palette image
   (XOR mask) followed by the 1-bit AND mask, both bottom-up */
static SDL_Cursor *load_cur(const char *file)
{
    unsigned char *data, *bmp, *pal, *xorp, *andp;
    size_t size;
    uint32_t off, len, *px;
    int w, h, bits, ncol, xstride, astride, x, y, hx, hy;
    SDL_Surface *s;
    SDL_Cursor *c = NULL;

    data = (unsigned char *)SDL_LoadFile(file, &size);
    if (!data) {
        return NULL;
    }
    if (size < 22 || rd16(data + 2) != 2 || rd16(data + 4) < 1) {
        goto done;
    }
    hx = rd16(data + 10);
    hy = rd16(data + 12);
    len = rd32(data + 14);
    off = rd32(data + 18);
    if (off + 40 > size || off + len > size) {
        goto done;
    }
    bmp = data + off;
    w = (int)rd32(bmp + 4);
    h = (int)rd32(bmp + 8) / 2; /* XOR + AND mask */
    bits = rd16(bmp + 14);
    if (w < 1 || w > 256 || h < 1 || h > 256 || (bits != 1 && bits != 4 && bits != 8) || rd32(bmp + 16) != 0) {
        goto done;
    }
    ncol = rd32(bmp + 32) ? (int)rd32(bmp + 32) : (1 << bits);
    pal = bmp + rd32(bmp);
    xstride = ((w * bits + 31) / 32) * 4;
    astride = ((w + 31) / 32) * 4;
    xorp = pal + ncol * 4;
    andp = xorp + (size_t)xstride * h;
    if (andp + (size_t)astride * h > data + size) {
        goto done;
    }

    s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ARGB8888);
    if (!s) {
        goto done;
    }
    for (y = 0; y < h; y++) {
        const unsigned char *xr = xorp + (size_t)(h - 1 - y) * xstride;
        const unsigned char *ar = andp + (size_t)(h - 1 - y) * astride;

        px = (uint32_t *)((unsigned char *)s->pixels + (size_t)y * s->pitch);
        for (x = 0; x < w; x++) {
            int idx, mask = (ar[x >> 3] >> (7 - (x & 7))) & 1;
            const unsigned char *col;

            if (bits == 1) {
                idx = (xr[x >> 3] >> (7 - (x & 7))) & 1;
            } else if (bits == 4) {
                idx = (xr[x >> 1] >> ((x & 1) ? 0 : 4)) & 15;
            } else {
                idx = xr[x];
            }
            if (idx >= ncol) {
                idx = 0;
            }
            col = pal + idx * 4; /* B, G, R, 0 */
            if (mask && idx == 0) {
                px[x] = 0; /* transparent */
            } else if (mask) {
                px[x] = 0xFF000000; /* "invert screen": black is the usual stand-in */
            } else {
                px[x] = 0xFF000000 | ((uint32_t)col[2] << 16) | ((uint32_t)col[1] << 8) | col[0];
            }
        }
    }
    c = SDL_CreateColorCursor(s, hx, hy);
    SDL_DestroySurface(s);

done:
    SDL_free(data);
    return c;
}

void SdlPlatform::load_cursors(void)
{
    char name[64];
    int n;

    cursors[0] = NULL;
    for (n = 1; n < 10; n++) {
        if (n == 1) {
            strcpy(name, "cursors/mouse.cur");
        } else {
            sprintf(name, "cursors/cursor%d.cur", n);
        }
        cursors[n] = load_cur(name);
        if (!cursors[n]) {
            cursors[n] = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
        }
    }
}

/* ---- keys: SDL -> Windows VK codes ---- */

static int keypad_vk(SDL_Scancode sc, int numlock)
{
    /* with Num Lock off Windows reports the navigation keys */
    static const int num[10] = {0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69};
    static const int nav[10] = {0x2D, 0x23, 0x28, 0x22, 0x25, 0x0C, 0x27, 0x24, 0x26, 0x21};

    switch (sc) {
    case SDL_SCANCODE_KP_0:
        return numlock ? num[0] : nav[0];
    case SDL_SCANCODE_KP_1:
        return numlock ? num[1] : nav[1];
    case SDL_SCANCODE_KP_2:
        return numlock ? num[2] : nav[2];
    case SDL_SCANCODE_KP_3:
        return numlock ? num[3] : nav[3];
    case SDL_SCANCODE_KP_4:
        return numlock ? num[4] : nav[4];
    case SDL_SCANCODE_KP_5:
        return numlock ? num[5] : nav[5];
    case SDL_SCANCODE_KP_6:
        return numlock ? num[6] : nav[6];
    case SDL_SCANCODE_KP_7:
        return numlock ? num[7] : nav[7];
    case SDL_SCANCODE_KP_8:
        return numlock ? num[8] : nav[8];
    case SDL_SCANCODE_KP_9:
        return numlock ? num[9] : nav[9];
    case SDL_SCANCODE_KP_PERIOD:
        return numlock ? 0x6E : 0x2E;
    case SDL_SCANCODE_KP_MULTIPLY:
        return 0x6A;
    case SDL_SCANCODE_KP_PLUS:
        return 0x6B;
    case SDL_SCANCODE_KP_MINUS:
        return 0x6D;
    case SDL_SCANCODE_KP_DIVIDE:
        return 0x6F;
    case SDL_SCANCODE_KP_ENTER:
        return 0x0D;
    default:
        return 0;
    }
}

static int to_vk(const SDL_KeyboardEvent *k)
{
    SDL_Keycode key = k->key;
    int vk;

    if ((vk = keypad_vk(k->scancode, (k->mod & SDL_KMOD_NUM) != 0)) != 0) {
        return vk;
    }
    if (key >= 'a' && key <= 'z') {
        return (int)(key - 'a' + 'A');
    }
    if (key >= '0' && key <= '9') {
        return (int)key;
    }
    if (key >= SDLK_F1 && key <= SDLK_F12) {
        return 0x70 + (int)(key - SDLK_F1);
    }
    if (key >= SDLK_F13 && key <= SDLK_F24) {
        return 0x7C + (int)(key - SDLK_F13);
    }

    switch (key) {
    case SDLK_BACKSPACE:
        return 0x08;
    case SDLK_TAB:
        return 0x09;
    case SDLK_RETURN:
        return 0x0D;
    case SDLK_ESCAPE:
        return 0x1B;
    case SDLK_SPACE:
        return 0x20;
    case SDLK_PAGEUP:
        return 0x21;
    case SDLK_PAGEDOWN:
        return 0x22;
    case SDLK_END:
        return 0x23;
    case SDLK_HOME:
        return 0x24;
    case SDLK_LEFT:
        return 0x25;
    case SDLK_UP:
        return 0x26;
    case SDLK_RIGHT:
        return 0x27;
    case SDLK_DOWN:
        return 0x28;
    case SDLK_PRINTSCREEN:
        return 0x2C;
    case SDLK_INSERT:
        return 0x2D;
    case SDLK_DELETE:
        return 0x2E;
    case SDLK_LSHIFT:
    case SDLK_RSHIFT:
        return VK_SHIFT;
    case SDLK_LCTRL:
    case SDLK_RCTRL:
        return VK_CONTROL;
    case SDLK_LALT:
    case SDLK_RALT:
        return VK_MENU;
    case SDLK_PAUSE:
        return 0x13;
    case SDLK_CAPSLOCK:
        return 0x14;
    case SDLK_LGUI:
        return 0x5B;
    case SDLK_RGUI:
        return 0x5C;
    case SDLK_APPLICATION:
        return 0x5D;
    case SDLK_NUMLOCKCLEAR:
        return 0x90;
    case SDLK_SCROLLLOCK:
        return 0x91;
    /* VK_OEM_* (US layout positions) */
    case SDLK_SEMICOLON:
        return 0xBA;
    case SDLK_EQUALS:
        return 0xBB;
    case SDLK_COMMA:
        return 0xBC;
    case SDLK_MINUS:
        return 0xBD;
    case SDLK_PERIOD:
        return 0xBE;
    case SDLK_SLASH:
        return 0xBF;
    case SDLK_GRAVE:
        return 0xC0;
    case SDLK_LEFTBRACKET:
        return 0xDB;
    case SDLK_BACKSLASH:
        return 0xDC;
    case SDLK_RIGHTBRACKET:
        return 0xDD;
    case SDLK_APOSTROPHE:
        return 0xDE;
    default:
        return 0;
    }
}

/* ---- window and display ---- */

void SdlPlatform::draw(const uint16_t *fb)
{
    if (!ren) {
        return;
    }
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    if (fb && tex) {
        SDL_UpdateTexture(tex, NULL, fb, game_w * 2);
        SDL_RenderTexture(ren, tex, NULL, NULL);
    }
    SDL_RenderPresent(ren);
}

void SdlPlatform::switch_fullscreen(int on)
{
    SDL_SetWindowFullscreen(win, on ? true : false);
    SDL_SyncWindow(win);
    fullscreen = on;
    SDL_RaiseWindow(win);
}

void *SdlPlatform::window_create(void)
{
    char title[64];

    sprintf(title, MNAME " v%d.%02d.%02d", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);

    /* hidden until video_init() */
    win = SDL_CreateWindow(title, game_w, game_h, SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE);
    if (!win) {
        return NULL;
    }
#ifndef _WIN32
    /* window icon (Windows takes it from the exe's icon resource) */
    {
        SDL_Surface *icon = SDL_LoadPNG("openmerc.png");

        if (icon) {
            SDL_SetWindowIcon(win, icon);
            SDL_DestroySurface(icon);
        }
    }
#endif
    load_cursors();
    return win;
}

int SdlPlatform::video_init(int w, int h)
{
    if (!win) {
        return -1;
    }

    game_w = w;
    game_h = h;

    ren = SDL_CreateRenderer(win, NULL);
    if (!ren) {
        return -1;
    }
    SDL_SetRenderVSync(ren, 0); /* the game paces its own frames */
    SDL_SetRenderLogicalPresentation(ren, w, h, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!tex) {
        return -1;
    }
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);

    /* start windowed (the setup screen); the game goes fullscreen with
	   set_fullscreen() after login */
    SDL_SetWindowSize(win, w, h);
    SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(win);
    SDL_RaiseWindow(win);
    SDL_StartTextInput(win);
    draw(NULL);

    video_ready = 1;
    fullscreen = 0;
    return 0;
}

void *SdlPlatform::video_init_gpu(int w, int h)
{
    if (!win) {
        return NULL;
    }
    game_w = w;
    game_h = h;
    gpu_mode = 1;
    SDL_SetWindowSize(win, w, h);
    SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(win);
    SDL_RaiseWindow(win);
    SDL_StartTextInput(win);
    video_ready = 1;
    fullscreen = 0;
    return win;
}

void SdlPlatform::present_rect(int *x, int *y, int *w, int *h)
{
    int ww, wh, s;

    window_pixels(&ww, &wh);
    s = integer ? SDL_min(ww / game_w, wh / game_h) : 0;
    if (s >= 1) {
        *w = game_w * s;
        *h = game_h * s;
    } else if ((long long)ww * game_h > (long long)wh * game_w) { /* the window is wider than the frame */
        *h = wh;
        *w = (int)((long long)wh * game_w / game_h);
    } else {
        *w = ww;
        *h = (int)((long long)ww * game_h / game_w);
    }
    *x = (ww - *w) / 2;
    *y = (wh - *h) / 2;
}

int SdlPlatform::video_resize(int w, int h, int integer_scale)
{
    SDL_Texture *t;

    integer = integer_scale;
    if (gpu_mode) {
        if (w != game_w || h != game_h) {
            game_w = w;
            game_h = h;
        }
        return 0;
    }
    if (!ren) {
        return -1;
    }
    if (w != game_w || h != game_h || !tex) {
        t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, w, h);
        if (!t) {
            return -1;
        }
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
        if (tex) {
            SDL_DestroyTexture(tex);
        }
        tex = t;
        game_w = w;
        game_h = h;
        last_fb = NULL; /* the old frame no longer fits */
    }
    SDL_SetRenderLogicalPresentation(
            ren, w, h, integer_scale ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE : SDL_LOGICAL_PRESENTATION_LETTERBOX);
    return 0;
}

void SdlPlatform::window_pixels(int *w, int *h)
{
    if (!win || !SDL_GetWindowSizeInPixels(win, w, h)) {
        *w = game_w;
        *h = game_h;
    }
}

void SdlPlatform::window_min_size(int w, int h)
{
    if (win) {
        SDL_SetWindowMinimumSize(win, w, h);
    }
}

void SdlPlatform::set_fullscreen(int on)
{
    if (video_ready && on != fullscreen) {
        switch_fullscreen(on);
    }
}

void SdlPlatform::video_deinit(void)
{
    video_ready = 0;
    gpu_mode = 0;
    last_fb = NULL;
    if (tex) {
        SDL_DestroyTexture(tex);
        tex = NULL;
    }
    if (ren) {
        SDL_DestroyRenderer(ren);
        ren = NULL;
    }
}

void SdlPlatform::present(const uint16_t *fb, int w, int h)
{
    (void)w;
    (void)h;
    last_fb = fb;
    draw(fb);
}

int SdlPlatform::window_visible(void)
{
    return win && !(SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED);
}

/* ---- events ---- */

void SdlPlatform::mouse_event(SDL_Event *ev, int state)
{
    int x, y;

    if (gpu_mode) { /* no SDL renderer to map the position: the frame's rectangle does it */
        int rx, ry, rw, rh;
        float d = SDL_GetWindowPixelDensity(win);
        float fx = ev->type == SDL_EVENT_MOUSE_MOTION ? ev->motion.x : ev->button.x;
        float fy = ev->type == SDL_EVENT_MOUSE_MOTION ? ev->motion.y : ev->button.y;

        present_rect(&rx, &ry, &rw, &rh);
        x = (int)SDL_floorf((fx * d - (float)rx) * (float)game_w / (float)rw);
        y = (int)SDL_floorf((fy * d - (float)ry) * (float)game_h / (float)rh);
    } else {
        SDL_ConvertEventToRenderCoordinates(ren, ev);
        if (ev->type == SDL_EVENT_MOUSE_MOTION) {
            x = (int)SDL_floorf(ev->motion.x);
            y = (int)SDL_floorf(ev->motion.y);
        } else {
            x = (int)SDL_floorf(ev->button.x);
            y = (int)SDL_floorf(ev->button.y);
        }
    }
    if (x < 0) {
        x = 0;
    }
    if (x >= game_w) {
        x = game_w - 1;
    }
    if (y < 0) {
        y = 0;
    }
    if (y >= game_h) {
        y = game_h - 1;
    }
    game_mouse(x, y, state);
}

void SdlPlatform::handle_event(SDL_Event *ev)
{
    int vk;
    const unsigned char *t;

    switch (ev->type) {
    case SDL_EVENT_KEY_DOWN:
        if (ev->key.key == SDLK_RETURN && (ev->key.mod & SDL_KMOD_ALT)) /* Alt+Enter */
        {
            if (video_ready && !ev->key.repeat) {
                switch_fullscreen(!fullscreen);
            }
            break;
        }
        vk = to_vk(&ev->key);
        if (vk) {
            game_key_down(vk); /* key repeat passed through, as WM_KEYDOWN did */
        }
        if (vk == 0x0D) {
            game_char(13); /* Enter also came as WM_CHAR 13 */
        }
        break;

    case SDL_EVENT_TEXT_INPUT:
        /* WM_SYSCHAR (Alt+key) was swallowed; AltGr (right Alt) still types */
        if (SDL_GetModState() & SDL_KMOD_LALT) {
            break;
        }
        for (t = (const unsigned char *)ev->text.text; *t; t++) {
            if (*t >= 32 && *t < 128) {
                game_char(*t);
            }
        }
        break;

    case SDL_EVENT_MOUSE_MOTION:
        if (ren || gpu_mode) {
            mouse_event(ev, MS_MOVE);
        }
        break;

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if ((ren || gpu_mode) && (ev->button.button == SDL_BUTTON_LEFT || ev->button.button == SDL_BUTTON_RIGHT)) {
            int down = (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN);

            if (ev->button.button == SDL_BUTTON_LEFT) {
                mouse_event(ev, down ? MS_LB_DOWN : MS_LB_UP);
            } else {
                mouse_event(ev, down ? MS_RB_DOWN : MS_RB_UP);
            }
        }
        break;

    case SDL_EVENT_WINDOW_EXPOSED:
        if (video_ready) {
            draw(last_fb);
        }
        break;

    case SDL_EVENT_MOUSE_WHEEL:
        if (video_ready && ev->wheel.y != 0) {
            game_mouse_wheel(ev->wheel.y > 0 ? 1 : -1);
        }
        break;

    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        if (video_ready) {
            game_window_resized();
        }
        break;

    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if (video_ready) {
            game_close_request(); /* same as leaving in game: tavern rules apply */
        }
        break;

    default:
        break;
    }
}

int SdlPlatform::pump_events(void)
{
    SDL_Event ev;

    if (!SDL_PollEvent(&ev)) {
        return 0;
    }
    handle_event(&ev);
    return 1;
}

int SdlPlatform::key_down(int vk)
{
    SDL_Keymod m = SDL_GetModState();

    switch (vk) {
    case VK_SHIFT:
        return (m & SDL_KMOD_SHIFT) != 0;
    case VK_CONTROL:
        return (m & SDL_KMOD_CTRL) != 0;
    case VK_MENU:
        return (m & SDL_KMOD_ALT) != 0;
    default:
        return 0;
    }
}

unsigned int SdlPlatform::ticks_ms(void)
{
    return (unsigned int)SDL_GetTicks();
}

void SdlPlatform::sleep(int ms)
{
    SDL_Delay(ms < 0 ? 0 : (Uint32)ms);
}

void SdlPlatform::set_cursor(int n)
{
    if (n < 0 || n >= 10) {
        n = 0;
    }
    if (n == cur_cursor) {
        return;
    }
    cur_cursor = n;
    if (!cursors[n]) {
        SDL_HideCursor();
        return;
    }
    SDL_SetCursor(cursors[n]);
    SDL_ShowCursor();
}

unsigned long long SdlPlatform::total_ram(void)
{
    return (unsigned long long)SDL_GetSystemRAM() * 1024ULL * 1024ULL;
}

/* ---- clipboard screenshot: offered as PNG and BMP ---- */

const void *SDLCALL SdlPlatform::clip_data(void *self, const char *mime, size_t *size)
{
    SdlPlatform *p = static_cast<SdlPlatform *>(self);

    if (mime && !strcmp(mime, "image/png") && p->clip_png) {
        *size = p->clip_png_len;
        return p->clip_png;
    }
    if (mime && !strcmp(mime, "image/bmp") && p->clip_bmp) {
        *size = p->clip_bmp_len;
        return p->clip_bmp;
    }
    *size = 0;
    return NULL;
}

void SDLCALL SdlPlatform::clip_cleanup(void *self)
{
    SdlPlatform *p = static_cast<SdlPlatform *>(self);

    SDL_free(p->clip_png);
    SDL_free(p->clip_bmp);
    p->clip_png = p->clip_bmp = NULL;
    p->clip_png_len = p->clip_bmp_len = 0;
}

/* a screenshot still on the clipboard is taken off: SDL's cleanup call gets
   this object (at SDL_Quit that is too late for one that is gone) */
SdlPlatform::~SdlPlatform()
{
    if (clip_png || clip_bmp) {
        SDL_ClearClipboardData();
    }
}

/* encode with save() into memory; returns an SDL_malloc'ed buffer */
static void *encode(SDL_Surface *s, bool (*save)(SDL_Surface *, SDL_IOStream *, bool), size_t *len)
{
    SDL_IOStream *io = SDL_IOFromDynamicMem();
    Sint64 n;
    void *buf = NULL;

    *len = 0;
    if (!io) {
        return NULL;
    }
    if (save(s, io, false) && (n = SDL_TellIO(io)) > 0 && SDL_SeekIO(io, 0, SDL_IO_SEEK_SET) == 0) {
        buf = SDL_malloc((size_t)n);
        if (buf && SDL_ReadIO(io, buf, (size_t)n) != (size_t)n) {
            SDL_free(buf);
            buf = NULL;
        } else if (buf) {
            *len = (size_t)n;
        }
    }
    SDL_CloseIO(io);
    return buf;
}

int SdlPlatform::copy_screenshot(const uint16_t *fb, int w, int h)
{
    static const char *mimes[] = {"image/png", "image/bmp"};
    SDL_Surface *src, *rgb;
    void *png, *bmp;
    size_t png_len, bmp_len;

    src = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGB565, (void *)fb, w * 2);
    if (!src) {
        return -1;
    }
    rgb = SDL_ConvertSurface(src, SDL_PIXELFORMAT_RGB24);
    SDL_DestroySurface(src);
    if (!rgb) {
        return -1;
    }
    png = encode(rgb, SDL_SavePNG_IO, &png_len);
    bmp = encode(rgb, SDL_SaveBMP_IO, &bmp_len);
    SDL_DestroySurface(rgb);
    if (!png && !bmp) {
        return -1;
    }

    SDL_ClearClipboardData(); /* frees the previous screenshot */
    clip_png = png;
    clip_png_len = png_len;
    clip_bmp = bmp;
    clip_bmp_len = bmp_len;
    if (!SDL_SetClipboardData(clip_data, clip_cleanup, this, mimes, 2)) {
        clip_cleanup(this);
        return -1;
    }
    return 0;
}

/* ---- messages, threads, system ---- */

void SdlPlatform::message(const char *title, const char *text, int error)
{
    SDL_ShowSimpleMessageBox(error ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION, title, text, win);
}

int SdlPlatform::confirm(const char *title, const char *text)
{
    static const SDL_MessageBoxButtonData buttons[] = {
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "No"},
            {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Yes"},
    };
    SDL_MessageBoxData box;
    int hit = 0;

    memset(&box, 0, sizeof(box));
    box.flags = SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
    box.window = win;
    box.title = title;
    box.message = text;
    box.numbuttons = 2;
    box.buttons = buttons;
    if (!SDL_ShowMessageBox(&box, &hit)) {
        return 0;
    }
    return hit == 1;
}

struct thread_start {
    void (*fn)(void *);
    void *arg;
};

static int SDLCALL thread_main(void *p)
{
    struct thread_start ts = *(struct thread_start *)p;

    SDL_free(p);
    ts.fn(ts.arg);
    return 0;
}

/* the requested stack size (16 KB for the connect thread) was sized for
   the old Win32 build; name lookups on Linux can need more, so the system
   default is used */
int SdlPlatform::thread_start(void (*fn)(void *), void *arg, int stack_size)
{
    struct thread_start *ts = (struct thread_start *)SDL_malloc(sizeof(*ts));
    SDL_Thread *t;

    (void)stack_size;
    if (!ts) {
        return -1;
    }
    ts->fn = fn;
    ts->arg = arg;
    t = SDL_CreateThread(thread_main, "openmerc", ts);
    if (!t) {
        SDL_free(ts);
        return -1;
    }
    SDL_DetachThread(t);
    return 0;
}

void SdlPlatform::open_url(const char *url)
{
    SDL_OpenURL(url);
}

void *SdlPlatform::mutex_create(void)
{
    return SDL_CreateMutex();
}

void SdlPlatform::mutex_lock(void *m)
{
    SDL_LockMutex((SDL_Mutex *)m);
}

void SdlPlatform::mutex_unlock(void *m)
{
    SDL_UnlockMutex((SDL_Mutex *)m);
}

/* ---- character file dialog ---- */

void SDLCALL SdlPlatform::dialog_done(void *self, const char *const *files, int filter)
{
    SdlPlatform *p = static_cast<SdlPlatform *>(self);

    (void)filter;
    if (files && files[0]) {
        strncpy(p->dlg_path, files[0], sizeof(p->dlg_path) - 1);
        p->dlg_path[sizeof(p->dlg_path) - 1] = 0;
        p->dlg_chosen = 1;
    }
    p->dlg_done = 1;
}

/* modal, like GetOpenFileName: waits for SDL's (asynchronous) dialog while
   keeping the window painted; input meant for the game is dropped meanwhile */
int SdlPlatform::file_dialog(int save, char *name, int len)
{
    static const SDL_DialogFileFilter filter[] = {{MNAME " Character Save", "moa"}};
    char start[1024];
    const char *cwd;
    SDL_Event ev;
    size_t l;

    dlg_chosen = 0;
    dlg_path[0] = 0;
    dlg_done = 0;

    cwd = SDL_GetCurrentDirectory();
    snprintf(start, sizeof(start), "%s%s", cwd ? cwd : "", save ? name : "");
    SDL_free((void *)cwd);

    if (save) {
        SDL_ShowSaveFileDialog(dialog_done, this, win, filter, 1, start);
    } else {
        SDL_ShowOpenFileDialog(dialog_done, this, win, filter, 1, start, false);
    }

    while (!dlg_done) {
        if (SDL_WaitEventTimeout(&ev, 20)) {
            if (ev.type == SDL_EVENT_WINDOW_EXPOSED && video_ready) {
                draw(last_fb);
            }
        }
    }

    if (!dlg_chosen) {
        return 0;
    }
    /* lpstrDefExt "moa": add the extension when none was typed */
    l = strlen(dlg_path);
    if (save && (l < 4 || SDL_strcasecmp(dlg_path + l - 4, ".moa")) && l + 4 < sizeof(dlg_path)) {
        strcat(dlg_path, ".moa");
    }
    strncpy(name, dlg_path, len - 1);
    name[len - 1] = 0;
    return 1;
}
