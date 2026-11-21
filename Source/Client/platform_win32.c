/*
 * Win32 platform backend: window, GDI presentation, input, timing.
 *
 * The game draws into an 800x600 RGB565 buffer in memory; plat_present()
 * puts it on screen with a single StretchDIBits per frame, scaled to fit
 * the window with the aspect ratio kept (black bars). No DirectDraw: its
 * emulation on modern Windows made every per-draw surface lock expensive
 * (about 1 fps).
 *
 * Fullscreen is a borderless window covering the monitor (no display mode
 * change). Alt+Enter toggles a normal resizable window.
 */
#include "compat.h"
#include <stdio.h>
#include <windows.h>
#include "platform.h"
#include "common.h"  /* MNAME */
#include "inter.h"   /* MS_* mouse states, VERSION */

#define WINDOW_CLASS "DDCWin"

static HWND hwnd = NULL;
static HCURSOR cursors[10];
static int cur_cursor = 0;

static int game_w = 800, game_h = 600;
static int fullscreen = 1;
static int video_ready = 0;
static RECT windowed_rect;          /* window rect to restore when leaving fullscreen */

/* where the scaled frame sits inside the client area */
static int dst_x = 0, dst_y = 0, dst_w = 800, dst_h = 600;

static const uint16_t *last_fb = NULL;   /* repainted on WM_PAINT */

static struct
{
	BITMAPINFOHEADER h;
	DWORD masks[3];
} dib;

static void update_layout(void)
{
	RECT rc;
	int cw, ch;

	GetClientRect(hwnd, &rc);
	cw = rc.right - rc.left;
	ch = rc.bottom - rc.top;
	if (cw<1 || ch<1)
	{
		return;
	}

	/* largest size that fits with the aspect ratio kept */
	if ((long long)cw * game_h<=(long long)ch * game_w)
	{
		dst_w = cw;
		dst_h = (int)((long long)cw * game_h / game_w);
	}
	else
	{
		dst_h = ch;
		dst_w = (int)((long long)ch * game_w / game_h);
	}
	dst_x = (cw - dst_w) / 2;
	dst_y = (ch - dst_h) / 2;
}

static void draw(HDC hdc, const uint16_t *fb)
{
	RECT rc;

	GetClientRect(hwnd, &rc);

	/* black bars */
	if (dst_y>0)
	{
		PatBlt(hdc, 0, 0, rc.right, dst_y, BLACKNESS);
		PatBlt(hdc, 0, dst_y + dst_h, rc.right, rc.bottom - dst_y - dst_h, BLACKNESS);
	}
	if (dst_x>0)
	{
		PatBlt(hdc, 0, dst_y, dst_x, dst_h, BLACKNESS);
		PatBlt(hdc, dst_x + dst_w, dst_y, rc.right - dst_x - dst_w, dst_h, BLACKNESS);
	}

	if (!fb)
	{
		PatBlt(hdc, dst_x, dst_y, dst_w, dst_h, BLACKNESS);
		return;
	}

	SetStretchBltMode(hdc, COLORONCOLOR);
	StretchDIBits(hdc, dst_x, dst_y, dst_w, dst_h, 0, 0, game_w, game_h,
	              fb, (BITMAPINFO *)&dib, DIB_RGB_COLORS, SRCCOPY);
}

/* window coordinates -> game coordinates */
static void to_game(LPARAM lParam, int *x, int *y)
{
	int wx = (short)LOWORD(lParam), wy = (short)HIWORD(lParam);

	if (dst_w<1 || dst_h<1)
	{
		*x = *y = 0;
		return;
	}
	*x = (int)((long long)(wx - dst_x) * game_w / dst_w);
	*y = (int)((long long)(wy - dst_y) * game_h / dst_h);
	if (*x<0)
	{
		*x = 0;
	}
	if (*x>=game_w)
	{
		*x = game_w - 1;
	}
	if (*y<0)
	{
		*y = 0;
	}
	if (*y>=game_h)
	{
		*y = game_h - 1;
	}
}

static void set_fullscreen(int on)
{
	MONITORINFO mi;

	if (on)
	{
		if (!fullscreen)
		{
			GetWindowRect(hwnd, &windowed_rect);
		}
		mi.cbSize = sizeof(mi);
		GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
		SetWindowLongPtr(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
		SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
		             mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
		             SWP_FRAMECHANGED | SWP_SHOWWINDOW);
	}
	else
	{
		SetWindowLongPtr(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
		SetWindowPos(hwnd, HWND_TOP, windowed_rect.left, windowed_rect.top,
		             windowed_rect.right - windowed_rect.left, windowed_rect.bottom - windowed_rect.top,
		             SWP_FRAMECHANGED | SWP_SHOWWINDOW);
	}
	fullscreen = on;

	/* the style change can leave the window behind others or unfocused
	   (it is re-created on the X11/Wayland side under Wine): bring it back */
	ShowWindow(hwnd, SW_RESTORE);
	/* briefly topmost: makes X11/Wayland window managers raise it despite
	   focus-stealing prevention; harmless on Windows */
	SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
	SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
	BringWindowToTop(hwnd);
	SetForegroundWindow(hwnd);
	SetFocus(hwnd);

	update_layout();
	InvalidateRect(hwnd, NULL, FALSE);
}

static LRESULT CALLBACK wndproc(HWND h, UINT msg, WPARAM wParam, LPARAM lParam)
{
	PAINTSTRUCT ps;
	HDC hdc;
	int x, y;

	switch (msg)
	{
	case WM_SYSKEYDOWN:
		if (wParam==VK_RETURN)     /* Alt+Enter */
		{
			if (video_ready && !(lParam & (1 << 30)))   /* ignore auto-repeat */
			{
				set_fullscreen(!fullscreen);
			}
			return(0);
		}
		/* the original treated system keys (e.g. F10, Alt+...) like normal keys */
		game_key_down((int)wParam);
		return(0);

	case WM_KEYDOWN:
		game_key_down((int)wParam);
		return(0);

	case WM_SYSCHAR:
		return(0);                 /* no beep for Alt+key */

	case WM_CHAR:
		game_char((int)wParam);
		return(0);

	case WM_MOUSEMOVE:
		to_game(lParam, &x, &y);
		game_mouse(x, y, MS_MOVE);
		return(0);

	case WM_LBUTTONDOWN:
		SetCapture(h);
		to_game(lParam, &x, &y);
		game_mouse(x, y, MS_LB_DOWN);
		return(0);

	case WM_LBUTTONUP:
		ReleaseCapture();
		to_game(lParam, &x, &y);
		game_mouse(x, y, MS_LB_UP);
		return(0);

	case WM_RBUTTONDOWN:
		SetCapture(h);
		to_game(lParam, &x, &y);
		game_mouse(x, y, MS_RB_DOWN);
		return(0);

	case WM_RBUTTONUP:
		ReleaseCapture();
		to_game(lParam, &x, &y);
		game_mouse(x, y, MS_RB_UP);
		return(0);

	case WM_SETCURSOR:
		if (LOWORD(lParam)==HTCLIENT)
		{
			SetCursor(cursors[cur_cursor]);
			return(TRUE);
		}
		break;

	case WM_SIZE:
		update_layout();
		InvalidateRect(h, NULL, FALSE);
		return(0);

	case WM_ERASEBKGND:
		return(1);                 /* draw() paints everything */

	case WM_PAINT:
		hdc = BeginPaint(h, &ps);
		if (video_ready)
		{
			draw(hdc, last_fb);
		}
		EndPaint(h, &ps);
		return(0);

	case WM_CLOSE:
		if (video_ready)
		{
			game_close_request();  /* same as leaving in game: tavern rules apply */
			return(0);
		}
		break;

	case WM_DESTROY:
		PostQuitMessage(0);
		return(0);
	}
	return(DefWindowProc(h, msg, wParam, lParam));
}

void *plat_window_create(void)
{
	WNDCLASS wc;
	HINSTANCE inst = GetModuleHandle(NULL);
	char title[64];
	int n;

	cursors[0] = NULL;
	for (n = 1; n<10; n++)
	{
		cursors[n] = LoadCursor(inst, MAKEINTRESOURCE(n));
	}

	memset(&wc, 0, sizeof(wc));
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = wndproc;
	wc.hInstance = inst;
	wc.hIcon = LoadIcon(inst, MAKEINTRESOURCE(1));
	wc.hCursor = NULL;
	wc.hbrBackground = NULL;
	wc.lpszClassName = WINDOW_CLASS;
	RegisterClass(&wc);

	sprintf(title, MNAME " v%d.%02d.%02d", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);

	/* like the original: a visible zero-size popup until the game starts,
	   so the setup dialog has a parent (and the program a taskbar entry) */
	hwnd = CreateWindowEx(0, WINDOW_CLASS, title, WS_POPUP | WS_VISIBLE | WS_SYSMENU,
	                      10, 10, 0, 0, NULL, NULL, inst, NULL);
	SetFocus(hwnd);
	return(hwnd);
}

int plat_video_init(int w, int h)
{
	RECT rc;
	int sw, sh;

	if (!hwnd)
	{
		return(-1);
	}

	game_w = w;
	game_h = h;

	memset(&dib, 0, sizeof(dib));
	dib.h.biSize = sizeof(BITMAPINFOHEADER);
	dib.h.biWidth  = w;
	dib.h.biHeight = -h;               /* top-down */
	dib.h.biPlanes = 1;
	dib.h.biBitCount = 16;
	dib.h.biCompression = BI_BITFIELDS;
	dib.masks[0] = 0xF800;             /* RGB565 */
	dib.masks[1] = 0x07E0;
	dib.masks[2] = 0x001F;

	video_ready = 1;
	fullscreen  = 0;
	set_fullscreen(1);

	/* windowed size for Alt+Enter: client area w x h, centred. Set after
	   going fullscreen, which saves the current (still zero-size setup
	   placeholder) window rect as the one to restore. */
	rc.left = 0;
	rc.top  = 0;
	rc.right  = w;
	rc.bottom = h;
	AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
	sw = GetSystemMetrics(SM_CXSCREEN);
	sh = GetSystemMetrics(SM_CYSCREEN);
	windowed_rect.left = (sw - (rc.right - rc.left)) / 2;
	windowed_rect.top  = (sh - (rc.bottom - rc.top)) / 2;
	windowed_rect.right  = windowed_rect.left + (rc.right - rc.left);
	windowed_rect.bottom = windowed_rect.top + (rc.bottom - rc.top);

	SetForegroundWindow(hwnd);
	SetFocus(hwnd);

	return(0);
}

void plat_video_deinit(void)
{
	video_ready = 0;
	last_fb = NULL;
}

void plat_present(const uint16_t *fb, int w, int h)
{
	HDC hdc;

	(void)w;
	(void)h;
	last_fb = fb;
	hdc = GetDC(hwnd);
	draw(hdc, fb);
	ReleaseDC(hwnd, hdc);
}

int plat_window_visible(void)
{
	return(hwnd && !IsIconic(hwnd));
}

int plat_pump_events(void)
{
	MSG msg;

	if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
	{
		TranslateMessage(&msg);
		DispatchMessage(&msg);
		return(1);
	}
	return(0);
}

int plat_key_down(int vk)
{
	return((GetAsyncKeyState(vk) & 0x8000)!=0);
}

unsigned int plat_ticks_ms(void)
{
	return(GetTickCount());
}

void plat_sleep(int ms)
{
	Sleep(ms);
}

void plat_set_cursor(int n)
{
	if (n<0 || n>=10)
	{
		n = 0;
	}
	cur_cursor = n;
	SetCursor(cursors[n]);
}

unsigned long long plat_total_ram(void)
{
	MEMORYSTATUSEX ms;

	ms.dwLength = sizeof(ms);
	if (!GlobalMemoryStatusEx(&ms))
	{
		return(0);
	}
	return(ms.ullTotalPhys);
}

int plat_copy_screenshot(const uint16_t *fb, int w, int h)
{
	HGLOBAL mem;
	unsigned char *p;
	BITMAPINFOHEADER *bh;
	DWORD *masks;
	int y, row = w * 2;

	mem = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + 3 * sizeof(DWORD) + (size_t)row * h);
	if (!mem)
	{
		return(-1);
	}
	p = GlobalLock(mem);
	bh = (BITMAPINFOHEADER *)p;
	memset(bh, 0, sizeof(*bh));
	bh->biSize = sizeof(BITMAPINFOHEADER);
	bh->biWidth  = w;
	bh->biHeight = h;                  /* bottom-up, as CF_DIB readers expect */
	bh->biPlanes = 1;
	bh->biBitCount = 16;
	bh->biCompression = BI_BITFIELDS;
	masks = (DWORD *)(p + sizeof(BITMAPINFOHEADER));
	masks[0] = 0xF800;
	masks[1] = 0x07E0;
	masks[2] = 0x001F;
	p += sizeof(BITMAPINFOHEADER) + 3 * sizeof(DWORD);
	for (y = 0; y<h; y++)
	{
		memcpy(p + (size_t)y * row, fb + (size_t)(h - 1 - y) * w, row);
	}
	GlobalUnlock(mem);

	if (!OpenClipboard(hwnd))
	{
		GlobalFree(mem);
		return(-1);
	}
	EmptyClipboard();
	if (!SetClipboardData(CF_DIB, mem))
	{
		CloseClipboard();
		GlobalFree(mem);
		return(-1);
	}
	CloseClipboard();
	return(0);
}
