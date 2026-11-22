/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <atomic>
#include <cctype>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __USE_BSD_SIGNAL
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <sys/wait.h>
#include <errno.h>

#include "server.h"
#include "config.h"
#include "cli.h"
#include "world.h"
#include "console.h"
#include "checkpoint.h"
#include "logfile.h"

volatile int quit = 0;

struct player player[MAXPLAYER];
struct see_map *see;

FILE *logfp;
static const char *log_path = "server.log";  /* reopened on SIGHUP */
static std::atomic<int> log_echo{(int)LogEcho::none};  /* serve: which lines the terminal shows */

static std::mutex log_mutex;                  /* the checkpoint writer logs from its own thread */
static volatile sig_atomic_t log_reopen = 0;  /* set by SIGHUP */
static long log_max_bytes = 0;                /* rotate past this size; 0 = never */
static int log_keep = 5;
static bool log_warnings = true;
static bool log_iso = false;                 /* log_time_format = iso */

/* a line worth showing on the console while the server runs: the legacy
   code has no log levels, so this goes by the wording of its problem
   messages ("... failed", "PANIC", "Server too slow", "Unknown ...") */
bool log_is_warning(const char *text)
{
	static const char *const words[] = {
		"error", "fail", "panic", "too slow", "unknown", "illegal", "corrupt", "garbage", "bad coord",
	};
	char low[1300];
	size_t n;

	if (strstr(text, "Challenge failed"))     /* a wrong login: routine */
	{
		return(false);
	}
	for (n = 0; text[n] && n<sizeof(low) - 1; n++)
	{
		low[n] = (char)tolower((unsigned char)text[n]);
	}
	low[n] = 0;
	for (const char *w : words)
	{
		if (strstr(low, w))
		{
			return(true);
		}
	}
	return(false);
}

static LogListener log_listener = nullptr;   /* the console, while serving */

void log_set_listener(LogListener l)
{
	std::lock_guard<std::mutex> lock(log_mutex);

	log_listener = l;
}

LogEcho log_get_echo(void)
{
	return((LogEcho)log_echo.load());
}

void log_configure(void)
{
	std::lock_guard<std::mutex> lock(log_mutex);

	log_max_bytes = (long)(atof(config_get("log_max_mb", "50")) * 1024 * 1024);
	log_warnings = atoi(config_get("console_warnings", "1"))!=0;
	log_iso = strcmp(config_get("log_time_format", "classic"), "iso")==0;
	log_keep = atoi(config_get("log_keep", "5"));
	if (log_keep<1)
	{
		log_keep = 1;
	}
}

void log_set_echo(LogEcho mode)
{
	log_echo = (int)mode;
}

bool log_warnings_wanted(void)
{
	return(log_warnings);
}

const char *log_file_name(void)
{
	return(log_path);
}

void log_reopen_request(void)
{
	log_reopen = 1;
}

/* <log>.<keep-1> -> <log>.<keep>, ..., <log> -> <log>.1, then a new <log>
   (log_mutex held) */
static void log_rotate_locked(void)
{
	char from[512], to[512];
	int n;

	fclose(logfp);
	for (n = log_keep - 1; n>=1; n--)
	{
		snprintf(from, sizeof(from), "%s.%d", log_path, n);
		snprintf(to, sizeof(to), "%s.%d", log_path, n + 1);
		rename(from, to);
	}
	snprintf(to, sizeof(to), "%s.1", log_path);
	rename(log_path, to);
	logfp = fopen(log_path, "a");
	if (!logfp)
	{
		logfp = stderr;     /* keep logging somewhere */
	}
}

/* one finished log line: stamp it, write it to the log (and the terminal).
   warn: the caller judged it a warning (shown even while the console runs) */
static void log_line(const char *text, bool warn)
{
	std::lock_guard<std::mutex> lock(log_mutex);
	struct tm tm;
	time_t t;
	char stamp[32];

	time(&t);
	localtime_r(&t, &tm);
	if (log_iso)
	{
		strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S: ", &tm);
	}
	else
	{
		snprintf(stamp, sizeof(stamp), "%02d.%02d.%02d %02d:%02d:%02d: ",
		         tm.tm_mday, tm.tm_mon + 1, tm.tm_year - 100,
		         tm.tm_hour, tm.tm_min, tm.tm_sec);
	}

	if (!logfp)
	{
		fprintf(stderr, "%s\n", text);  /* a CLI command before any log is open */
		return;
	}
	if (log_reopen && logfp!=stdout && logfp!=stderr)
	{
		log_reopen = 0;
		fclose(logfp);
		logfp = fopen(log_path, "a");
		if (!logfp)
		{
			logfp = stderr;
		}
		fprintf(logfp, "%sSIGHUP: re-opened the log\n", stamp);
	}
	fprintf(logfp, "%s%s\n", stamp, text);
	fflush(logfp);
	if (logfp!=stdout)
	{
		std::string line = std::string(stamp) + text;

		if (log_listener)
		{
			log_listener(line.c_str(), warn, (LogEcho)log_echo.load());    /* the console decides */
		}
		else if (log_echo==(int)LogEcho::all)
		{
			fprintf(stdout, "%s\n", line.c_str());
			fflush(stdout);
		}
	}
	if (log_max_bytes>0 && logfp!=stdout && logfp!=stderr && ftell(logfp)>=log_max_bytes)
	{
		log_rotate_locked();
	}
}

void log_locked(const std::function<void()> &f)
{
	std::lock_guard<std::mutex> lock(log_mutex);

	f();
}

void log_terminal_line(const char *text)
{
	std::lock_guard<std::mutex> lock(log_mutex);

	fprintf(stdout, "%s\n", text);
	fflush(stdout);
}

std::vector<std::string> log_tail(int n)
{
	std::vector<std::string> lines;
	std::string chunk, data;
	FILE *f;
	long size, pos;
	int newlines = 0;

	{
		std::lock_guard<std::mutex> lock(log_mutex);
		f = fopen(log_path, "r");
	}
	if (!f)
	{
		return(lines);
	}
	fseek(f, 0, SEEK_END);
	size = pos = ftell(f);
	/* read backwards in blocks until there are n+1 newlines (or the start) */
	while (pos>0 && newlines<=n)
	{
		long len = pos>=65536 ? 65536 : pos;

		pos -= len;
		chunk.resize((size_t)len);
		fseek(f, pos, SEEK_SET);
		if (fread(&chunk[0], 1, (size_t)len, f)!=(size_t)len)
		{
			break;
		}
		for (char c : chunk)
		{
			newlines += c=='\n';
		}
		data = chunk + data;
	}
	fclose(f);
	(void)size;

	size_t start = data.size(), end = data.size();
	if (end && data[end - 1]=='\n')
	{
		end--;
	}
	while ((int)lines.size()<n && end>0)
	{
		start = data.rfind('\n', end - 1);
		start = start==std::string::npos ? 0 : start + 1;
		lines.insert(lines.begin(), data.substr(start, end - start));
		if (start==0)
		{
			break;
		}
		end = start - 1;
	}
	return(lines);
}

char  mod[256];

/* disembodied server log */
void xlog(const char *format, ...)
{
	va_list args;
	char buf[1024];

	va_start(args, format);
	vsnprintf(buf, sizeof(buf), format, args);
	va_end(args);

	/* server messages; the console's own "Console: ..." lines carry typed text */
	log_line(buf, log_is_warning(buf) && strncmp(buf, "Console:", 8));
}

/* server log message about a character */
void chlog(int cn, const char *format, ...)
{
	va_list args;
	char buf[1024], line[1200];
	int nr, co;
	unsigned int addr;
	const char *name;
	char *  usurp = NULL;
	unsigned long long unique;

	nr = ch[cn].player;
	if (nr<1 || nr>MAXPLAYER)
	{
		nr = 0;
	}
	if (player[nr].usnr!=(unsigned int)cn)
	{
		nr = 0;
	}
	if (nr)
	{
		addr = player[nr].addr;
		unique = player[nr].unique;
	}
	else
	{
		addr = 0;
		unique = 0;
	}

	name = ch[cn].name;

	if ((co = ch[cn].data[CHD_USURP]) && IS_SANECHAR(co) && IS_PLAYER(co))
	{
		usurp = ch[co].name;
	}

	va_start(args, format);
	vsnprintf(buf, sizeof(buf), format, args);
	va_end(args);

	snprintf(line, sizeof(line), "%s %s%s%s(%d at %d,%d from %d.%d.%d.%d, ID=%lld): %s",
	         name, usurp ? "[" : "", usurp ? usurp : "", usurp ? "] " : "",
	         cn, ch[cn].x, ch[cn].y,
	         addr & 255, (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24,
	         unique, buf);
	/* character lines often hold what players typed: only explicit panics */
	log_line(line, strncmp(buf, "PANIC", 5)==0);
}

/* server log about a player */
void plog(int nr, const char *format, ...)
{
	va_list args;
	char buf[1024], line[1200];
	int cn, x, y;
	unsigned int addr;
	const char *name;
	unsigned long long unique;

	cn = player[nr].usnr;
	if (cn<=0 || cn>=MAXCHARS)
	{
		cn = 0;
	}
	if (ch[cn].player!=nr)
	{
		cn = 0;
	}
	if (cn)
	{
		name = ch[cn].name;
		x = ch[cn].x;
		y = ch[cn].y;
	}
	else
	{
		x = 0;
		y = 0;
		name = "*unknown*";
	}

	addr = player[nr].addr;
	unique = player[nr].unique;

	va_start(args, format);
	vsnprintf(buf, sizeof(buf), format, args);
	va_end(args);

	snprintf(line, sizeof(line), "%s (%d at %d,%d from %d.%d.%d.%d, ID=%lld): %s",
	         name, cn, x, y,
	         addr & 255, (addr >> 8) & 255, (addr >> 16) & 255, addr >> 24,
	         unique, buf);
	/* judged on the message only (the name part can be "*unknown*") */
	log_line(line, log_is_warning(buf));
}

/* Process a new connection by finding, initializing and connecting a player entry to a new socket */
void new_player(int sock)
{
	int n, m, nsock, one = 1, onek = 65536, zero = 0;
	socklen_t len = sizeof(struct sockaddr_in);
	struct sockaddr_in addr;

	nsock = accept(sock, (struct sockaddr *)&addr, &len);
	if (nsock==-1)
	{
		xlog("new_player (server.c): accept() failed");
		return;
	}
	ioctl(nsock, FIONBIO, (u_long*)&one);     // non-blocking mode

	//setsockopt(nsock,IPPROTO_TCP,TCP_NODELAY,(const char *)&one,sizeof(int));
	setsockopt(nsock, SOL_SOCKET, SO_SNDBUF, (const char *)&onek, sizeof(int));
	setsockopt(nsock, SOL_SOCKET, SO_RCVBUF, (const char *)&onek, sizeof(int));
	setsockopt(nsock, SOL_SOCKET, SO_LINGER, (const char *)&zero, sizeof(int));
	setsockopt(nsock, SOL_SOCKET, SO_KEEPALIVE, (const char *)&one, sizeof(int));

	for (n = 1; n<MAXPLAYER; n++)
	{
		if (!player[n].sock)
		{
			break;
		}
	}
	if (n==MAXPLAYER)
	{
		close(nsock);
		xlog("new_player (server.c): MAXPLAYER reached");
		return;
	}

	player[n].zs.zalloc = Z_NULL;
	player[n].zs.zfree  = Z_NULL;
	player[n].zs.opaque = Z_NULL;
	if (deflateInit(&player[n].zs, 9))
	{
		close(nsock);
		xlog("new_player (server.c): could not init compressor");
		return;
	}

	player[n].sock = nsock;
	player[n].addr = addr.sin_addr.s_addr;

	player[n].inbuf[0] = 0;
	player[n].in_len = 0;
	player[n].iptr = 0;
	player[n].optr = 0;
	player[n].tptr = 0;
	player[n].challenge = 0;
	player[n].state = 0;
	player[n].usnr  = 0;
	player[n].pass1 = 0;
	player[n].pass2 = 0;
	player[n].state = ST_CONNECT;
	player[n].lasttick  = globs->ticker;
	player[n].lasttick2 = globs->ticker;
	player[n].prio = 0;
	player[n].ticker_started = 0;

	memset(&player[n].cpl, 0, sizeof(struct cplayer));
	memset(player[n].cmap, 0, sizeof(struct cmap) * TILEX * TILEY);
	memset(player[n].xmap, 0, sizeof(player[n].xmap));
	memset(player[n].passwd, 0, sizeof(player[n].passwd));

	for (m = 0; m<TILEX * TILEY; m++)
	{
		player[n].cmap[m].ba_sprite = SPR_EMPTY;
		player[n].smap[m].ba_sprite = SPR_EMPTY;
	}

	plog(n, "New connection");
}

void send_player(int nr)
{
	int ret, len;
	unsigned char *ptr;

	if (player[nr].iptr<player[nr].optr)
	{
		len = OBUFSIZE - player[nr].optr;
		ptr = player[nr].obuf + player[nr].optr;
	}
	else
	{
		len = player[nr].iptr - player[nr].optr;
		ptr = player[nr].obuf + player[nr].optr;
	}

	ret = send(player[nr].sock, ptr, len, 0);
	if (ret==-1)    // send failure
	{
		plog(nr, "Connection closed (send, %s)", strerror(errno));
		plr_logout(player[nr].usnr, nr, 0);
		close(player[nr].sock);
		player[nr].sock  = 0;
		player[nr].ltick = 0;
		player[nr].rtick = 0;
		deflateEnd(&player[nr].zs);
		return;
	}
	globs->send += ret;

	player[nr].optr += ret;

	if (player[nr].optr==OBUFSIZE)
	{
		player[nr].optr = 0;
	}
}

int csend(int nr, unsigned char *buf, int len)
{
	int tmp;

	if (nr<1 || nr>=MAXPLAYER)
	{
		return( -1);
	}

	if (player[nr].sock==0)
	{
		return( -1);
	}

	while (len)
	{
		tmp = player[nr].iptr + 1;
		if (tmp==OBUFSIZE)
		{
			tmp = 0;
		}

		if (tmp==player[nr].optr)
		{
			plog(nr, "Connection to too slow, terminated");
			plr_logout(player[nr].usnr, nr, 0);
			close(player[nr].sock);
			player[nr].sock  = 0;
			player[nr].ltick = 0;
			player[nr].rtick = 0;
			deflateEnd(&player[nr].zs);
			return(-1);
		}

		player[nr].obuf[player[nr].iptr] = *buf++;
		player[nr].iptr = tmp;
		len--;
	}
	return(0);
}

int pkt_cnt[256];
int pkt_mapshort = 0;
int pkt_light = 0;

void pkt_list(void)
{
	int n, m = 0, tot = 0;

	for (n = 0; n<256; n++)
	{
		tot += pkt_cnt[n];
		if (pkt_cnt[n]>m)
		{
			m = pkt_cnt[n];
		}
	}

	for (n = 0; n<256; n++)
	{
		if (pkt_cnt[n]>m / 16)
		{
			xlog("pkt type %2d: %5d (%.2f%%)", n, pkt_cnt[n], 100.0 / tot * pkt_cnt[n]);
		}
	}
	xlog("pkt type %2d: %5d (%.2f%%)", n, pkt_mapshort, 100.0 / tot * pkt_mapshort);
	n++;
	xlog("pkt type %2d: %5d (%.2f%%)", n, pkt_light, 100.0 / tot * pkt_light);
	n++;
}

void xsend(int nr, unsigned char *buf, int len)
{
	int pnr;

	if (nr<1 || nr>=MAXPLAYER)
	{
		return;
	}

	if (player[nr].sock==0)
	{
		return;
	}

	if (player[nr].tptr + len>=TBUFSIZE)
	{
		plog(nr, "#INTERNAL ERROR# ticksize too large, terminated");
		plr_logout(player[nr].usnr, nr, 0);
		close(player[nr].sock);
		player[nr].sock  = 0;
		player[nr].ltick = 0;
		player[nr].rtick = 0;
		deflateEnd(&player[nr].zs);
		return;
	}

	memcpy(player[nr].tbuf + player[nr].tptr, buf, len);
	player[nr].tptr += len;

	pnr = buf[0];
	pkt_cnt[pnr] += len;
	if (pnr>128)
	{
		pkt_mapshort += len;
	}
	else if (pnr==SV_SETMAP3 || pnr==SV_SETMAP4 || pnr==SV_SETMAP5 || pnr==SV_SETMAP6)
	{
		pkt_light += len;
	}
}

void rec_player(int nr)
{
	int len;

	len = recv(player[nr].sock, (char*)player[nr].inbuf + player[nr].in_len, 256 - player[nr].in_len, 0);

	if (len<1)      // receive failure
	{
		if (errno!=EWOULDBLOCK)
		{
			plog(nr, "Connection closed (recv, %s)", strerror(errno));
			plr_logout(player[nr].usnr, nr, 0);
			close(player[nr].sock);
			player[nr].sock  = 0;
			player[nr].ltick = 0;
			player[nr].rtick = 0;
			deflateEnd(&player[nr].zs);
		}
		return;
	}
	player[nr].in_len += len;
	globs->recv += len;
}

long long timel(void)
{
	struct timeval tv;

	gettimeofday(&tv, NULL);

	return((long long)tv.tv_sec * (long long)1000000 +
	       (long long)tv.tv_usec);
}

void compress_ticks(void)
{
	int n, ilen, olen, csize, ret;
	static unsigned char obuf[OBUFSIZE];

	for (n = 1; n<MAXPLAYER; n++)
	{
		if (!player[n].sock)
		{
			continue;
		}
		if (!player[n].ticker_started)
		{
			continue;
		}
		if (player[n].usnr<0 || player[n].usnr>=MAXCHARS)
		{
			player[n].usnr = 0;
		}

		ilen = player[n].tptr;
		olen = player[n].tptr + 2;

		if (olen>16)
		{
			player[n].zs.next_in  = player[n].tbuf;
			player[n].zs.avail_in = ilen;

			player[n].zs.next_out  = obuf;
			player[n].zs.avail_out = OBUFSIZE;

			ret = deflate(&player[n].zs, Z_SYNC_FLUSH);
			if (ret!=Z_OK)
			{
				xlog("ARGH %d", ret);
			}

			if (player[n].zs.avail_in)
			{
				printf("HELP (%d)\n", player[n].zs.avail_in);
			}

			csize = 65536 - player[n].zs.avail_out;

			olen = (csize + 2) | 0x8000;
			csend(n, (unsigned char *)(&olen), 2);
			csend(n, obuf, csize);
		}
		else
		{
			csend(n, (unsigned char *)(&olen), 2);
			if (ilen)
			{
				csend(n, player[n].tbuf, ilen);
			}
		}

		ch[player[n].usnr].comp_volume += olen;
		ch[player[n].usnr].raw_volume  += ilen;
		player[n].tptr = 0;

		//xlog("uncompressed tick size=%d byte",ilen+4);
		//xlog("compressed tick size=%d byte",olen+4);
	}
}

void game_loop(int sock)
{
	int n, fmax = 0, tmp;
	fd_set in_fd, out_fd;
	struct timeval tv;
	long long ttime;
	static long long ltime = 0;
	int tdiff, panic = 0;
	unsigned long long prof;

	if (ltime==0)
	{
		ltime = timel();
	}

	ttime = timel();
	if (ttime>ltime)
	{
		ltime += TICK;

		prof = prof_start();
		tick();
		prof_stop(25, prof);
		prof = prof_start();
		compress_ticks();
		prof_stop(44, prof);

		ttime = timel();
		if (ttime>ltime + TICK * TICKS * 10)// serious slowness, do something about that
		{
			xlog("Server too slow");
			ltime = ttime;
		}
	}
	tdiff = ltime - ttime;
	if (tdiff<1)
	{
		tdiff = 1;
	}

	if (globs->ticker % 8==0)
	{
		while (panic<500)
		{

			prof = prof_start();

			panic++;

			FD_ZERO(&in_fd);
			FD_ZERO(&out_fd);

			FD_SET(sock, &in_fd);
			if (sock>fmax)
			{
				fmax = sock;
			}

			for (n = 1; n<MAXPLAYER; n++)
			{
				if (player[n].sock)
				{
					if (player[n].in_len<256)
					{
						FD_SET(player[n].sock, &in_fd);
						if (player[n].sock>fmax)
						{
							fmax = player[n].sock;
						}
					}
					if (player[n].iptr!=player[n].optr)
					{
						FD_SET(player[n].sock, &out_fd);
						if (player[n].sock>fmax)
						{
							fmax = player[n].sock;
						}
					}
				}
			}

			tv.tv_sec  = 0;
			tv.tv_usec = 0;

			prof_stop(42, prof);

			prof = prof_start();
			tmp  = select(fmax + 1, &in_fd, &out_fd, NULL, &tv);
			prof_stop(43, prof);

			if (tmp<1)
			{
				break;
			}

			prof = prof_start();

			if (FD_ISSET(sock, &in_fd))
			{
				new_player(sock);
			}

			for (n = 1; n<MAXPLAYER; n++)
			{
				if (!player[n].sock)
				{
					continue;
				}
				if (FD_ISSET(player[n].sock, &in_fd))
				{
					rec_player(n);
				}
				if (FD_ISSET(player[n].sock, &out_fd))
				{
					send_player(n);
				}
			}
			prof_stop(42, prof);
		}
	}

	ttime = timel();
	tdiff = ltime - ttime;
	if (tdiff<1)
	{
		return;
	}

	tv.tv_sec  = 0;
	tv.tv_usec = tdiff;
	prof = prof_start();
	select(0, NULL, NULL, NULL, &tv);
	prof_stop(43, prof);

}

void logrotate(int dummy)
{
	log_reopen_request();   /* the log code reopens it at the next line */
}


void leave(int dummy)
{
	if (!quit)
	{
		xlog("Got signal to terminate. Shutdown initiated...");
	}
	else
	{
		xlog("Alright, alright, I'm already terminating!");
	}

	quit = 1;
}

unsigned long long proftab[100];

const char *profname[100] = {
	"misc",         //0
	"  pathfinder", //1
	"  area_log",   //2
	"  area_say",   //3
	"  area_sound", //4
	"  area_notify", //5
	"  npc_shout",  //6
	"  update_char", //7
	" regenerate",  //8
	"  add_light",  //9
	" getmap",      //10
	" change",      //11
	" act",         //12
	" pop_tick",    //13
	" effect_tick", //14
	" item_tick",   //15
	"   can_see",   //16
	"   can_go",    //17
	"   compute_dlight", //18
	"   remove_lights", //19
	"   add_lights", //20
	"   char_can_see", //21
	"   char_can_see_item", //22
	"   god_create_item", //23
	" driver",      //24
	"tick",         //25
	"global_tick",  //26
	" npc_driver",  //27
	"  drv_dropto", //28
	"  drv_pickup", //29
	"  drv_give",   //30
	"  drv_use",    //31
	"  drv_bow",    //32
	"  drv_wave",   //33
	"  drv_turn",   //34
	"  drv_attack", //35
	"  drv_moveto", //36
	"  drv_skill",  //37
	"  drv_use",    //38
	"  npc_high",   //39
	"  plr_driver_med", //40
	" ccp_driver",  //41
	"net IO", //42
	"IDLE", //43
	"compress", //44
	" plr_save_char", //45
};

double cycles_per_sek = 0;

#define CYCLES_PER_SEK (cycles_per_sek)         //750000000.0
#define MAX_BEST       10
#define PROF_FREQ      2// in seconds

void god_prof(void)
{
	int bestn[MAX_BEST];
	unsigned long long bestv[MAX_BEST];
	int m, n, cn;

	for (n = 0; n<MAX_BEST; n++)
	{
		bestn[n] = -1;
		bestv[n] = 1;
	}

	for (n = 0; n<100; n++)
	{
		for (m = 0; m<MAX_BEST; m++)
		{
			if (proftab[n]>bestv[m])
			{
				if (m<(MAX_BEST - 1))
				{
					memmove(&bestv[m + 1], &bestv[m], sizeof(long long) * ((MAX_BEST - 1) - m));
					memmove(&bestn[m + 1], &bestn[m], sizeof(int) * ((MAX_BEST - 1) - m));
				}
				bestv[m] = proftab[n];
				bestn[m] = n;
				break;
			}
		}
	}

	for (cn = 1; cn<MAXCHARS; cn++)
	{
		int font;

		if (ch[cn].used==USE_EMPTY)
		{
			continue;
		}
		if (!(ch[cn].flags & CF_PROF))
		{
			continue;
		}

		for (n = 0; n<MAX_BEST && bestn[n]!=-1; n++)
		{
			if (strcmp(profname[bestn[n]], "IDLE")==0)
			{
				font = 3;
			}
			else
			{
				font = 2;
			}

			do_char_log(cn, font, "%-20.20s %-3.2f%%\n",
			            profname[bestn[n]],
			            (double)(100.0) / (double)(CYCLES_PER_SEK * PROF_FREQ) * (double)(proftab[bestn[n]]));
		}
		do_char_log(cn, 2, " \n");
	}
}

void prof_tick(void)
{
	int n;
	static int t = 0;

	t++;
	if (t<TICKS * PROF_FREQ)
	{
		return;
	}
	t = 0;

	god_prof();
	for (n = 0; n<100; n++)
	{
		proftab[n] = 0;
	}
}

unsigned long long prof_start(void)
{
	return(rdtsc());
}

void prof_stop(int task, unsigned long long cycle)
{
	unsigned long long td;

	td = rdtsc() - cycle;

	if (task>=0 && task<100)
	{
		proftab[task] += td;
	}
}

void tmplabcheck(int in)
{
	int cn;

	// carried by a player? (was "!(cn = ...) | !IS_SANEPLAYER(cn)", which read
	// cn unsequenced against the assignment; the assignment comes first now)
	cn = it[in].carried;
	if (!cn || !IS_SANEPLAYER(cn))
	{
		return;
	}

	// player is inside a lab?
	if (ch[cn].temple_x!=512 && ch[cn].temple_x!=558 && ch[cn].temple_x!=813)
	{
		return;
	}

	god_take_from_char(in, cn);
	it[in].used = USE_EMPTY;

	chlog(cn, "Removed Lab Item %s", it[in].name);
}

int see_hit = 0, see_miss = 0;

/* everything between opening the listen socket and the game loop; shared
   by the server and the simulation (sim.c), in the original order */
void init_world(unsigned int seed, int write_pidfile)
{
	int n, pidfile;
	char pid_str[10];

	for (n = 1; n<MAXPLAYER; n++)
	{
		player[n].sock  = 0;
		player[n].tbuf  = (unsigned char *)malloc(16 * TBUFSIZE);
		player[n].obuf  = (unsigned char *)malloc(OBUFSIZE);
		player[n].ltick = 0;
		player[n].rtick = 0;
	}

	for (n = 1; n<MAXCHARS; n++)
	{
		if (ch[n].used==USE_ACTIVE)
		{
			plr_logout(n, 0, LO_SHUTDOWN);
		}
	}

	srand(seed);

	/* set up pid file */
	if (write_pidfile)
	{
		pidfile = open("server.pid", O_WRONLY | O_CREAT | O_TRUNC, 0664);
		if (pidfile!=-1)
		{
			sprintf(pid_str, "%d\n", getpid());
			xwrite(pidfile, pid_str, strlen(pid_str));
			close(pidfile);
			chmod("server.pid", 0664);
		}
	}

	init_node();
	init_lab9();
	god_init_freelist();
	god_init_badnames();
	init_badwords();
	god_read_banlist();
	reset_changed_items();

	// remove lab items from all players (leave this here for a while!)
	for (n = 1; n<MAXITEM; n++)
	{
		if (!it[n].used)
		{
			continue;
		}
		if (it[n].flags & IF_LABYDESTROY)
		{
			tmplabcheck(n);
		}
		if ((it[n].flags & IF_SOULSTONE) && it[n].max_damage==0)
		{
			it[n].max_damage = 60000;
			xlog("Set %s (%d) max_damage to %d", it[n].name, n, it[n].max_damage);
		}
	}

	for (n = 1; n<MAXTCHARS; n++)
	{
		int x, y;

		if (!ch_temp[n].used)
		{
			continue;
		}

		x = ch_temp[n].data[NPD_RESTPOS] % MAPX;
		y = ch_temp[n].data[NPD_RESTPOS] / MAPX;

		if (!x && !y)
		{
			continue;
		}

		if (abs(x - ch_temp[n].x) + abs(y - ch_temp[n].y)>200)
		{
			xlog("RESET %d (%s): %d %d -> %d %d", n, ch_temp[n].name, ch_temp[n].x, ch_temp[n].y, x, y);
			ch_temp[n].data[NPD_RESTPOS] = ch_temp[n].x + ch_temp[n].y * MAPX;
		}
	}

	globs->flags |= GF_DIRTY;

	load_mod();

}

/* opens the log. tee: write it to <file> (default server.log) and show it on
   the terminal (serve); else to <file> if given, or the terminal */
int log_open(const char *file, bool tee)
{
	if (!file && !tee)
	{
		logfp = stdout;
		return(0);
	}
	if (file)
	{
		log_path = file;
	}
	logfp = fopen(log_path, "a");
	if (!logfp)
	{
		fprintf(stderr, "merc-server: cannot open log %s: %s\n", log_path, strerror(errno));
		return(-1);
	}
	log_echo = (int)(tee ? LogEcho::all : LogEcho::none);
	return(0);
}

/* was the world not shut down cleanly (or is it in use)? read before
   mapping, so the answer can be given on the terminal before forking */
static bool world_dirty(void)
{
	struct global g;
	int fd = open(DATDIR "/global.dat", O_RDONLY);
	bool dirty = false;

	if (fd==-1)
	{
		return(false);  /* World::open() builds a new one */
	}
	if (read(fd, &g, sizeof(g))==(ssize_t)sizeof(g))
	{
		dirty = (g.flags & GF_DIRTY)!=0;
	}
	close(fd);
	return(dirty);
}

/* everything every game command does before its job: banner, CPU speed
   (for the profiler), signals, settings, data files */
static int world_open(void)
{
	unsigned long long t1, t2;
	int n;

	config_load("server.conf");
	log_configure();        /* log time format, rotation, console warnings: first, for every line */

	errno = 0;
	if (nice(5)==-1 && errno)
	{
		perror("nice");
	}

	xlog("Mercenaries of Astonia Server v%d.%02d.%02d", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);
	xlog("Copyright (C) 1997-2001 Daniel Brockhaus");

	t1 = rdtsc();
	sleep(1);
	t2 = rdtsc();
	t1 = t2 - t1;
	cycles_per_sek = ((t1 + 25000000) / 50000000) * 50000000;
	xlog("Speed test: %.0f Mhz", cycles_per_sek / 1000000);

	// ignore the silly pipe errors:
	signal(SIGPIPE, SIG_IGN);

	signal(SIGHUP, logrotate);

	// shutdown gracefully if possible:
	signal(SIGQUIT, leave);
	signal(SIGINT, leave);
	signal(SIGTERM, leave);
	signal(SIGCHLD, SIG_IGN);

	for (n = 0; n<100; n++)
	{
		proftab[n] = 0;
	}


	if (!world.open())
	{
		xlog("Cannot open the data files.");
		return(-1);
	}

	see = (struct see_map *)malloc(sizeof(struct see_map) * MAXCHARS);
	if (see==NULL)
	{
		xlog("Memory low!");
		return(-1);
	}

	for (n = 1; n<MAXCHARS; n++)
	{
		see[n].x = see[n].y = 0;
	}
	return(0);
}

/* merc-server populate|remove|wipe|lights|skills|load-chars|save-chars */
int cmd_maintenance(MaintJob job, const char *log_file)
{
	if (log_open(log_file, false) || world_open())
	{
		return(1);
	}

	switch (job)
	{
	case MaintJob::populate:   populate(); break;
	case MaintJob::remove:     pop_remove(); break;
	case MaintJob::wipe:       pop_wipe(); break;
	case MaintJob::lights:     init_lights(); break;
	case MaintJob::skills:     pop_skill(); break;
	case MaintJob::load_chars: pop_load_all_chars(); break;
	case MaintJob::save_chars: pop_save_all_chars(); break;
	}
	world.close();
	return(0);
}

/* merc-server simulate: the game without network (sim.cpp) */
int cmd_simulate(long ticks, unsigned int seed, const char *script, const char *capture,
                 const char *log_file)
{
	if (log_open(log_file, false) || world_open())
	{
		return(1);
	}
	return(sim_run(ticks, seed, script, capture));
}

/* merc-server serve */
int cmd_serve(const ServeOptions &opt)
{
	int sock, n, one = 1, doleave = 0, ltimer = 0;
	struct sockaddr_in addr;
	char restored[128] = "", moved[256] = "";
	long restored_age = 0;

	if (world_dirty())
	{
		if (opt.restore_if_dirty)
		{
			/* a service restarting after a crash: go back to the newest
			   checkpoint (the replaced files are kept) instead of waiting */
			config_load_quiet();
			if (!checkpoint_newest(restored, sizeof(restored), &restored_age))
			{
				fprintf(stderr, "merc-server: the data files were not shut down cleanly and there is no "
				        "checkpoint to restore; start it by hand (merc-server serve explains the choices)\n");
				return(1);
			}
			if (cmd_restore(restored, moved, sizeof(moved)))
			{
				return(1);
			}
		}
		else if (!opt.allow_dirty)
		{
			char name[128];
			long age;

			fprintf(stderr, "merc-server: the data files were not shut down cleanly (crash or kill);\n"
			        "they may hold a half-finished tick. Either:\n");
			config_load_quiet();
			if (checkpoint_newest(name, sizeof(name), &age))
			{
				fprintf(stderr, "  merc-server restore          go back to the last checkpoint, %s (%ld min ago)\n",
				        name, age / 60);
			}
			else
			{
				fprintf(stderr, "  (no checkpoint to restore)\n");
			}
			fprintf(stderr, "  merc-server serve --allow-dirty   keep the live files as they are\n");
			return(1);
		}
	}

	if (log_open(opt.log_file, true))
	{
		return(1);
	}

	if (world_open())
	{
		return(1);
	}
	if (globs->flags & GF_DIRTY)
	{
		xlog("Data files were not cleanly unmounted (starting anyway: --allow-dirty).");
	}
	if (restored[0])
	{
		xlog("WARNING: the server was not shut down cleanly; restored checkpoint %s (%ld min old, "
		     "--restore-if-dirty). The files it replaced are in %s.", restored, restored_age / 60, moved);
	}

	sock = socket(PF_INET, SOCK_STREAM, 0);
	if (sock==-1)
	{
		xlog("socket() failed.\n");
		return(1);
	}

	ioctl(sock, FIONBIO, (u_long*)&one);      // non-blocking mode
	setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof(int));

	addr.sin_family = AF_INET;
	addr.sin_port = htons(opt.port);
	addr.sin_addr.s_addr = 0;

	if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)))
	{
		xlog("bind() to port %d failed: %s", opt.port, strerror(errno));
		return(1);
	}

	if (listen(sock, 5))
	{
		xlog("listen() failed.\n");
		return(1);
	}
	xlog("Listening on port %d", opt.port);

	init_world((unsigned int)time(NULL), 1);

	xlog("Entering game loop...");
	checkpoint_start(restored[0]==0);   /* just restored: the newest checkpoint is this world */
	console_start(opt.port);
	/* from here on the terminal is the console; the log is in the file */
	log_set_echo(log_warnings_wanted() ? LogEcho::warnings : LogEcho::none);

	while (!doleave)
	{
		if ((globs->ticker & 4095)==0)
		{
			load_mod();
			world.sync(false);
		}
		game_loop(sock);
		console_poll();
		if (!quit)
		{
			checkpoint_poll();
		}
		if (quit)
		{
			if  (ltimer==0)
			{
				log_set_echo(LogEcho::all);     /* show the shutdown */
				// kick all players
				for (n = 1; n<MAXPLAYER; n++)
				{
					if (player[n].sock)
					{
						plr_logout(player[n].usnr, n, LO_SHUTDOWN);
					}
				}
				xlog("Sending shutdown message");
				ltimer++;
			}
			else
			{
				ltimer++;
			}
			if (ltimer>25)   // reset this to 250 !!!
			{
				xlog("Leaving main loop");
				// savety measure only. Players should be out already
				for (n = 1; n<MAXPLAYER; n++)
				{
					if (player[n].sock)
					{
						close(player[n].sock);
					}
				}
				doleave = 1;
			}
		}
	}

	checkpoint_finish();
	globs->flags &= ~GF_DIRTY;
	world.close();

	xlog("Server down (%d,%d)", see_hit, see_miss);
	unlink("server.pid");
	console_finish();
	if (logfp!=stdout)
	{
		fclose(logfp);
	}

	return(0);
}
