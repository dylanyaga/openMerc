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
#include <process.h>   /* _beginthread */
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

	/* windowed size: client area w x h, centred */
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

	/* start windowed (the setup screen, like the original's setup dialog);
	   the game goes fullscreen with plat_set_fullscreen() after login */
	video_ready = 1;
	fullscreen  = 1;            /* so set_fullscreen(0) doesn't save the placeholder rect */
	set_fullscreen(0);

	SetForegroundWindow(hwnd);
	SetFocus(hwnd);

	return(0);
}

void plat_set_fullscreen(int on)
{
	if (video_ready && on!=fullscreen)
	{
		set_fullscreen(on);
	}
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

void *plat_native_window(void)
{
	return(hwnd);
}

/* ---- messages, threads, system ---- */

void plat_message(const char *title, const char *text, int error)
{
	MessageBox(hwnd, text, title, MB_OK | (error ? MB_ICONSTOP : 0));
}

int plat_confirm(const char *title, const char *text)
{
	return(MessageBox(hwnd, text, title, MB_YESNO | MB_ICONQUESTION | MB_APPLMODAL)==IDYES);
}

int plat_thread_start(void (*fn)(void *), void *arg, int stack_size)
{
	return(_beginthread(fn, stack_size, arg)==(uintptr_t)-1L ? -1 : 0);
}

int plat_instance_check(void)
{
	HANDLE mutex = CreateMutex(NULL, 0, "MOAB");

	if (mutex==NULL)
	{
		return(-1);
	}
	return(GetLastError()==ERROR_ALREADY_EXISTS ? 1 : 0);
}

void plat_system_info(void (*say_line)(char *line))
{
	char buf[512];
	DWORD size = 80;
	char systemdir[256], windir[256], cdir[256], user[256], computer[256];

	sprintf(buf, "|langid=%u, lcid=%u", (unsigned)GetSystemDefaultLangID(), (unsigned)GetSystemDefaultLCID());
	say_line(buf);

	GetSystemDirectory(systemdir, 80);
	GetWindowsDirectory(windir, 80);
	GetCurrentDirectory(80, cdir);
	GetUserName(user, &size);
	size = 80;
	GetComputerName(computer, &size);

	sprintf(buf, "|systemdir=\"%s\"", systemdir);
	say_line(buf);
	sprintf(buf, "|windowsdir=\"%s\"", windir);
	say_line(buf);
	sprintf(buf, "|currentdir=\"%s\"", cdir);
	say_line(buf);
	sprintf(buf, "|username=\"%s\"", user);
	say_line(buf);
	sprintf(buf, "|computername=\"%s\"", computer);
	say_line(buf);
}

/* the original stored the machine ID under a deliberately misleading key;
   kept so existing players keep their ID */
#define UNIQUE_KEY "Software\\Microsoft\\Notepad"

void plat_load_unique(unsigned int *u1, unsigned int *u2)
{
	HKEY hk;
	DWORD size = 4, type;

	if (RegCreateKey(HKEY_CURRENT_USER, UNIQUE_KEY, &hk)!=ERROR_SUCCESS)
	{
		return;
	}
	RegQueryValueEx(hk, "fStyle1", 0, &type, (void *)u1, &size);
	size = 4;
	RegQueryValueEx(hk, "fStyle2", 0, &type, (void *)u2, &size);
	RegCloseKey(hk);
}

void plat_save_unique(unsigned int u1, unsigned int u2)
{
	HKEY hk;

	if (RegCreateKey(HKEY_CURRENT_USER, UNIQUE_KEY, &hk)!=ERROR_SUCCESS)
	{
		return;
	}
	RegSetValueEx(hk, "fStyle1", 0, REG_DWORD, (void *)&u1, 4);
	RegSetValueEx(hk, "fStyle2", 0, REG_DWORD, (void *)&u2, 4);
	RegCloseKey(hk);
}

void plat_open_url(const char *url)
{
	ShellExecute(hwnd, "open", url, NULL, NULL, SW_SHOWNORMAL);
}

void *plat_mutex_create(void)
{
	CRITICAL_SECTION *cs = malloc(sizeof(CRITICAL_SECTION));

	InitializeCriticalSection(cs);
	return(cs);
}

void plat_mutex_lock(void *m)
{
	EnterCriticalSection(m);
}

void plat_mutex_unlock(void *m)
{
	LeaveCriticalSection(m);
}

/* character file dialog, as the original setup dialog had it; NOCHANGEDIR
   replaces the old getdisk()/getcurdir() save-and-restore of the working
   directory (the game loads its data with relative paths) */
int plat_file_dialog(int save, char *name, int len)
{
	OPENFILENAME ofn;
	char filter[] = {MNAME " Character Save\0*.moa\0\0"};
	char buf[256];

	strncpy(buf, save ? name : "", sizeof(buf) - 1);
	buf[sizeof(buf) - 1] = 0;

	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hwnd;
	ofn.hInstance = GetModuleHandle(NULL);
	ofn.lpstrFilter = filter;
	ofn.nFilterIndex = 1;
	ofn.lpstrFile = buf;
	ofn.nMaxFile  = sizeof(buf);
	ofn.lpstrTitle = save ? "Save Character as" : "Load Character";
	ofn.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
	            (save ? OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY : OFN_FILEMUSTEXIST);
	ofn.lpstrDefExt = "moa";

	if (!(save ? GetSaveFileName(&ofn) : GetOpenFileName(&ofn)))
	{
		return(0);
	}
	strncpy(name, buf, len - 1);
	name[len - 1] = 0;
	return(1);
}

/* ---- networking (Winsock) ---- */

static SOCKET net_sock = INVALID_SOCKET;
static int net_err = 0;

/* same split as the original non_critical_socket_error() */
static int net_fail(void)
{
	net_err = WSAGetLastError();
	switch (net_err)
	{
	case 0:
	case WSAEWOULDBLOCK:
	case WSAEINTR:
	case WSAEINPROGRESS:
		return(PLAT_NET_AGAIN);
	default:
		return(PLAT_NET_ERROR);
	}
}

int plat_net_init(void)
{
	static int done = 0;
	WSADATA dummy;

	if (done)
	{
		return(0);
	}
	if (WSAStartup((1 << 8) + 1, &dummy))
	{
		return(-1);
	}
	done = 1;
	return(0);
}

int plat_net_parse_ip(const char *text, uint32_t *addr)
{
	unsigned long a = inet_addr(text);

	if (a==INADDR_NONE)
	{
		return(-1);
	}
	*addr = (uint32_t)a;
	return(0);
}

int plat_net_lookup(const char *host, uint32_t *addr)
{
	struct hostent *he = gethostbyname(host);

	if (!he)
	{
		return(-1);
	}
	memcpy(addr, he->h_addr_list[0], 4);   /* network byte order */
	return(0);
}

int plat_net_connect(uint32_t addr, int port)
{
	struct sockaddr_in sa;

	net_sock = socket(PF_INET, SOCK_STREAM, 0);
	if (net_sock==INVALID_SOCKET)
	{
		net_err = WSAGetLastError();
		return(-1);
	}
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_port = htons(port);
	sa.sin_addr.s_addr = addr;
	if (connect(net_sock, (struct sockaddr *)&sa, sizeof(sa)))
	{
		net_err = WSAGetLastError();
		return(-1);
	}
	return(0);
}

int plat_net_send(const void *buf, int len)
{
	int ret = send(net_sock, buf, len, 0);

	return(ret<0 ? net_fail() : ret);
}

int plat_net_recv(void *buf, int len)
{
	int ret = recv(net_sock, buf, len, 0);

	return(ret<0 ? net_fail() : ret);
}

void plat_net_set_nonblocking(void)
{
	u_long one = 1;

	ioctlsocket(net_sock, FIONBIO, &one);
}

void plat_net_close(void)
{
	if (net_sock!=INVALID_SOCKET)
	{
		closesocket(net_sock);
		net_sock = INVALID_SOCKET;
	}
}

int plat_net_last_error(void)
{
	return(net_err);
}

/* ---- program entry ---- */

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	(void)hInstance;
	(void)hPrevInstance;
	(void)nCmdShow;

	return(game_main(lpCmdLine));
}
