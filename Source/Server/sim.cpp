/*
 * Deterministic simulation: runs the game without sockets, with a fixed
 * random seed and a simulated clock, optionally with scripted players, and
 * captures everything the server sends them. Two runs from the same data,
 * seed and script produce byte-identical data files and output, so a run of
 * one server build can be compared against another (a golden test for the
 * refactoring).
 *
 *   ./server simulate <ticks> <seed> [script|-] [capture-file]
 *
 * Works on the data in the current directory (use a copy). The script has
 * one command per line, "<tick> <command> [args]", executed before that
 * tick (numbered from 0); lines starting with '#' are comments:
 *
 *   newlogin [slot]                      CL_NEWLOGIN on a new connection
 *   login <cn> <pass1> <pass2> [slot]    CL_LOGIN on a new connection
 *   challenge [version] [race] [slot]    answers the server's challenge
 *   unique <u1> <u2> [slot]              CL_CMD_UNIQUE
 *   move <x> <y> [slot]                  CL_CMD_MOVE
 *   say <text...>                        a typed line or /command (slot 1)
 *   raw <16 hex bytes> [slot]            any client command
 *   exit [slot]                          CL_CMD_EXIT
 *
 * slot = simulated connection 1..9 (default 1). Every simulated player
 * acknowledges each tick frame at once (CL_CMD_CTICK), like a lag-free
 * client.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <zlib.h>

#include "server.h"

/* ---- clock seams: real time when serving, simulated in simulation ---- */

#define SIM_EPOCH 1767225600    /* 2026-01-01 00:00:00 UTC */

int sim_mode = 0;
static long long sim_ticks = 0;

/* wall clock for the game (dates, expiry, hour of day) */
time_t merc_time(void)
{
	if (sim_mode)
	{
		return((time_t)(SIM_EPOCH + sim_ticks / TICKS));
	}
	return(time(NULL));
}

/* process CPU time in 1/100 s (server load statistics) */
long merc_cpu_centis(void)
{
	if (sim_mode)
	{
		return(0);      /* load statistics stay unchanged */
	}
	return((long)(clock() / (CLOCKS_PER_SEC / 100)));
}

/* ---- simulated players ---- */

#define SIM_SLOTS 10

static int  slot_nr[SIM_SLOTS];         /* player[] index per slot, 0 = none */
static long frames[SIM_SLOTS];           /* tick frames delivered per slot */
static FILE *capture = NULL;

static int find_free_player(void)
{
	int n;

	for (n = 1; n<MAXPLAYER; n++)
	{
		if (!player[n].sock)
		{
			return(n);
		}
	}
	return(0);
}

/* a connection as new_player() sets it up, on /dev/null instead of a socket */
static int sim_connect(int slot)
{
	int n, m;

	n = find_free_player();
	if (!n)
	{
		xlog("simulate: no free player slot");
		return(0);
	}

	player[n].zs.zalloc = Z_NULL;
	player[n].zs.zfree  = Z_NULL;
	player[n].zs.opaque = Z_NULL;
	if (deflateInit(&player[n].zs, 9))
	{
		xlog("simulate: could not init compressor");
		return(0);
	}

	player[n].sock = open("/dev/null", O_RDWR);
	player[n].addr = 0x0100007f;   /* 127.0.0.1 */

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

	slot_nr[slot] = n;
	frames[slot] = 0;
	plog(n, "New connection (simulated, slot %d)", slot);
	return(n);
}

/* queue one 16-byte client command */
static void sim_input(int slot, const unsigned char *pkt)
{
	int n = slot_nr[slot];

	if (!n || !player[n].sock)
	{
		xlog("simulate: slot %d is not connected", slot);
		return;
	}
	if (player[n].in_len>256 - 16)
	{
		xlog("simulate: input buffer of slot %d full", slot);
		return;
	}
	memcpy(player[n].inbuf + player[n].in_len, pkt, 16);
	player[n].in_len += 16;
}

static void put32(unsigned char *p, unsigned int v)
{
	p[0] = v & 255;
	p[1] = (v >> 8) & 255;
	p[2] = (v >> 16) & 255;
	p[3] = (v >> 24) & 255;
}

/* drain what the server sent to a simulated player into the capture file */
static void sim_drain(int slot)
{
	int n = slot_nr[slot], len;

	if (!n)
	{
		return;
	}
	while (player[n].iptr!=player[n].optr)
	{
		if (player[n].iptr<player[n].optr)
		{
			len = OBUFSIZE - player[n].optr;
		}
		else
		{
			len = player[n].iptr - player[n].optr;
		}
		if (capture)
		{
			fprintf(capture, "#%d %d\n", slot, len);
			fwrite(player[n].obuf + player[n].optr, 1, len, capture);
		}
		player[n].optr += len;
		if (player[n].optr==OBUFSIZE)
		{
			player[n].optr = 0;
		}
	}
}

/* ---- script ---- */

struct sim_cmd
{
	long tick;
	char line[256];
};

static struct sim_cmd *script = NULL;
static int script_len = 0, script_pos = 0;

static int load_script(const char *file)
{
	FILE *f;
	char buf[256], *p;
	int cap = 0;
	long tick, last = -1;

	f = fopen(file, "r");
	if (!f)
	{
		perror(file);
		return(-1);
	}
	while (fgets(buf, sizeof(buf), f))
	{
		p = buf;
		while (*p==' ' || *p=='\t')
		{
			p++;
		}
		// comment lines only: '#' elsewhere is text ("say #help")
		if (!*p || *p=='\n' || *p=='\r' || *p=='#')
		{
			continue;
		}
		tick = strtol(p, &p, 10);
		if (tick<last)
		{
			fprintf(stderr, "simulate: script ticks must not decrease (%ld after %ld)\n", tick, last);
			fclose(f);
			return(-1);
		}
		last = tick;
		while (*p==' ' || *p=='\t')
		{
			p++;
		}
		if (script_len==cap)
		{
			cap = cap ? cap * 2 : 64;
			script = (struct sim_cmd *)realloc(script, cap * sizeof(*script));
		}
		script[script_len].tick = tick;
		strncpy(script[script_len].line, p, sizeof(script[0].line) - 1);
		script[script_len].line[sizeof(script[0].line) - 1] = 0;
		script_len++;
	}
	fclose(f);
	return(0);
}

static int arg_slot(char **argv, int argc, int idx)
{
	int slot = idx<argc ? atoi(argv[idx]) : 1;

	return((slot<1 || slot>=SIM_SLOTS) ? 1 : slot);
}

/* a typed line (chat or /command), as the client sends it: 8 packets of 15
   characters each, CL_CMD_INPUT8 makes the server act on it */
static void sim_say(int slot, const char *text)
{
	static const int code[8] = {CL_CMD_INPUT1, CL_CMD_INPUT2, CL_CMD_INPUT3, CL_CMD_INPUT4,
	                            CL_CMD_INPUT5, CL_CMD_INPUT6, CL_CMD_INPUT7, CL_CMD_INPUT8};
	char line[120];
	unsigned char pkt[16];
	int n;

	memset(line, 0, sizeof(line));
	strncpy(line, text, sizeof(line) - 1);
	for (n = 0; n<8; n++)
	{
		pkt[0] = code[n];
		memcpy(pkt + 1, line + n * 15, 15);
		sim_input(slot, pkt);
	}
}

static void run_command(char *line)
{
	char *argv[24];
	int argc = 0, slot, n;
	unsigned char pkt[16];
	char *p;

	/* say <text...>: the rest of the line, slot 1 */
	if (!strncmp(line, "say ", 4))
	{
		p = line + 4;
		p[strcspn(p, "\r\n")] = 0;
		sim_say(1, p);
		return;
	}

	p = strtok(line, " \t\r\n");

	while (p && argc<24)
	{
		argv[argc++] = p;
		p = strtok(NULL, " \t\r\n");
	}
	if (!argc)
	{
		return;
	}

	memset(pkt, 0, sizeof(pkt));

	if (!strcmp(argv[0], "newlogin"))
	{
		slot = arg_slot(argv, argc, 1);
		if (sim_connect(slot))
		{
			pkt[0] = CL_NEWLOGIN;
			sim_input(slot, pkt);
		}
	}
	else if (!strcmp(argv[0], "login") && argc>=4)
	{
		slot = arg_slot(argv, argc, 4);
		if (sim_connect(slot))
		{
			pkt[0] = CL_LOGIN;
			put32(pkt + 1, (unsigned)strtoul(argv[1], NULL, 0));
			put32(pkt + 5, (unsigned)strtoul(argv[2], NULL, 0));
			put32(pkt + 9, (unsigned)strtoul(argv[3], NULL, 0));
			sim_input(slot, pkt);
		}
	}
	else if (!strcmp(argv[0], "challenge"))
	{
		slot = arg_slot(argv, argc, 3);
		n = slot_nr[slot];
		pkt[0] = CL_CHALLENGE;
		put32(pkt + 1, n ? xcrypt(player[n].challenge) : 0);
		put32(pkt + 5, argc>1 ? (unsigned)strtoul(argv[1], NULL, 0) : VERSION);
		put32(pkt + 9, argc>2 ? (unsigned)strtoul(argv[2], NULL, 0) : 2);
		sim_input(slot, pkt);
	}
	else if (!strcmp(argv[0], "unique") && argc>=3)
	{
		slot = arg_slot(argv, argc, 3);
		pkt[0] = CL_CMD_UNIQUE;
		put32(pkt + 1, (unsigned)strtoul(argv[1], NULL, 0));
		put32(pkt + 5, (unsigned)strtoul(argv[2], NULL, 0));
		sim_input(slot, pkt);
	}
	else if (!strcmp(argv[0], "move") && argc>=3)
	{
		slot = arg_slot(argv, argc, 3);
		pkt[0] = CL_CMD_MOVE;
		pkt[1] = atoi(argv[1]) & 255;
		pkt[2] = (atoi(argv[1]) >> 8) & 255;
		pkt[3] = atoi(argv[2]) & 255;
		pkt[4] = (atoi(argv[2]) >> 8) & 255;
		sim_input(slot, pkt);
	}
	else if (!strcmp(argv[0], "raw") && argc>=17)
	{
		for (n = 0; n<16; n++)
		{
			pkt[n] = (unsigned char)strtoul(argv[1 + n], NULL, 16);
		}
		sim_input(arg_slot(argv, argc, 17), pkt);
	}
	else if (!strcmp(argv[0], "exit"))
	{
		pkt[0] = CL_CMD_EXIT;
		sim_input(arg_slot(argv, argc, 1), pkt);
	}
	else
	{
		xlog("simulate: bad script command '%s'", argv[0]);
	}
}

/* ---- the run ---- */

int sim_main(int argc, char *args[])
{
	long ticks, t;
	unsigned int seed;
	int slot, n, ltimer;
	unsigned char pkt[16];
	extern int quit;

	if (argc<4)
	{
		fprintf(stderr, "Usage: %s simulate <ticks> <seed> [script|-] [capture-file]\n", args[0]);
		return(1);
	}
	ticks = atol(args[2]);
	seed  = (unsigned int)strtoul(args[3], NULL, 0);
	if (argc>4 && strcmp(args[4], "-") && load_script(args[4]))
	{
		return(1);
	}
	if (argc>5)
	{
		capture = fopen(args[5], "wb");
		if (!capture)
		{
			perror(args[5]);
			return(1);
		}
	}

	/* same results everywhere: simulated clock in UTC */
	setenv("TZ", "UTC", 1);
	tzset();
	sim_mode = 1;

	init_world(seed, 0);

	xlog("Simulating %ld ticks, seed %u, %d script commands", ticks, seed, script_len);

	for (t = 0; t<ticks; t++)
	{
		if ((globs->ticker & 4095)==0)
		{
			load_mod();
			update();
		}

		while (script_pos<script_len && script[script_pos].tick<=t)
		{
			run_command(script[script_pos++].line);
		}

		/* lag-free client: acknowledge every tick frame received so far */
		for (slot = 1; slot<SIM_SLOTS; slot++)
		{
			n = slot_nr[slot];
			if (n && player[n].sock && player[n].ticker_started && player[n].in_len<=256 - 16)
			{
				memset(pkt, 0, sizeof(pkt));
				pkt[0] = CL_CMD_CTICK;
				put32(pkt + 1, (unsigned)player[n].ltick);
				sim_input(slot, pkt);
			}
		}

		tick();
		compress_ticks();
		sim_ticks++;

		for (slot = 1; slot<SIM_SLOTS; slot++)
		{
			sim_drain(slot);
			n = slot_nr[slot];
			if (n && !player[n].sock)
			{
				slot_nr[slot] = 0;   /* the server closed it */
			}
		}
	}

	/* shut down like the server does on SIGINT: kick players, 25 more ticks */
	quit = 1;
	for (n = 1; n<MAXPLAYER; n++)
	{
		if (player[n].sock)
		{
			plr_logout(player[n].usnr, n, LO_SHUTDOWN);
		}
	}
	for (ltimer = 1; ltimer<=25; ltimer++)
	{
		tick();
		compress_ticks();
		sim_ticks++;
		for (slot = 1; slot<SIM_SLOTS; slot++)
		{
			sim_drain(slot);
		}
	}
	for (n = 1; n<MAXPLAYER; n++)
	{
		if (player[n].sock)
		{
			close(player[n].sock);
			player[n].sock = 0;
		}
	}

	globs->flags &= ~GF_DIRTY;
	unload();
	if (capture)
	{
		fclose(capture);
	}
	xlog("Simulation done: %lld ticks", sim_ticks);
	return(0);
}
