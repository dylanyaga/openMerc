#include "compat.h"

#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "platform.h"
#include "setup.h"
#include <time.h>
#pragma hdrstop
#include "dd.h"
#include "common.h"
#include "inter.h"
#include "merc.rh"


extern char history[20][128];
extern int  hist_len[20];
extern char words[2048][40];
extern char passwd[15];

extern int  quit;

extern int  do_alpha;
extern int  do_shadow;

extern int  so_status;

struct key  okey;
struct pdata pdata = {"", "", "", 0};

//--------------
// option flags
//--------------

extern int  domusic, dosound, smode;
extern char host_addr[];
int race = 0, sex = 0;

char *new_msg1 = {
	"Do you really want to create a new account?\n\n"
	"Your old account will no longer be accessible, unless you remembered to save it. You did save it, didn't you?\n"
};

char *new_msg2 = {
	"Have you read and understood the previous message?"
};

static char *load_msg = {
	"Do you really want to load an account?\n\n"
	"Your old account will no longer be accessible if you didn't save it yet. You did save it, didn't you?\n"
};

int dd_change(int x, int y);

/* the setup screen's Name field: a typed name equal to the account's name
   (ignoring case) was accepted by the server and is final (see
   setup_screen.c name_locked) */
int name_is_final(const char *typed, const char *account, unsigned int usnr)
{
	if (!usnr || !*typed)
	{
		return(0);
	}
	for (; *typed && *account; typed++, account++)
	{
		if (tolower((unsigned char)*typed)!=tolower((unsigned char)*account))
		{
			return(0);
		}
	}
	return(*typed==*account);
}

void translate_okey2race(int *race_ptr, int *sex_ptr)
{
	switch(okey.race)
	{
	case 2:
		race = 2;
		sex  = 1;
		break;                // mercenary M
	case 3:
		race = 1;
		sex  = 1;
		break;                // templar M
	case 4:
		race = 3;
		sex  = 1;
		break;                // harakim M

	case 13:
		race = 4;
		sex  = 1;
		break;                 // seyan M

	case 76:
		race = 2;
		sex  = 2;
		break;                 // mercenary F
	case 77:
		race = 2;
		sex  = 2;
		break;                 // templar F
	case 78:
		race = 2;
		sex  = 2;
		break;                 // harakim F

	case 79:
		race = 2;
		sex  = 2;
		break;                 // seyan F

	case 543:
		race = 0;
		sex  = 1;
		break;                  // god M

	case 544:
		race = 5;
		sex  = 1;
		break;                  // arch templar M
	case 545:
		race = 6;
		sex  = 1;
		break;                  // arch harakim M

	case 546:
		race = 7;
		sex  = 1;
		break;                  // sorcerer M
	case 547:
		race = 8;
		sex  = 1;
		break;                  // warrior M

	case 548:
		race = 0;
		sex  = 2;
		break;                  // god F

	case 549:
		race = 5;
		sex  = 2;
		break;                  // arch templar F
	case 550:
		race = 6;
		sex  = 2;
		break;                  // arch harakim F

	case 551:
		race = 7;
		sex  = 2;
		break;                  // sorcerer F
	case 552:
		race = 8;
		sex  = 2;
		break;                  // warrior F

	default:
		race = 0;
		sex  = 1;
		break;
	}

	*race_ptr = race;
	*sex_ptr  = sex;
}

void load_options(void)
{
	int n, handle, flag = 0;

	handle = open("merc.dat", O_RDONLY | O_BINARY);
	if (handle!=-1)
	{
		if (read(handle, history, sizeof(history))!=sizeof(history))
		{
			flag = 1;
		}
		if (read(handle, hist_len, sizeof(hist_len))!=sizeof(hist_len))
		{
			flag = 1;
		}
		if (read(handle, words, sizeof(words))!=sizeof(words))
		{
			flag = 1;
		}
		if (read(handle, &domusic, sizeof(domusic))!=sizeof(domusic))
		{
			flag = 1;
		}
		if (read(handle, &dosound, sizeof(dosound))!=sizeof(dosound))
		{
			flag = 1;
		}
		if (read(handle, &pdata, sizeof(pdata))!=sizeof(pdata))
		{
			flag = 1;
		}
		if (read(handle, &okey, sizeof(okey))!=sizeof(okey))
		{
			flag = 1;
		}
		if (read(handle, &do_alpha, sizeof(do_alpha))!=sizeof(do_alpha))
		{
			do_alpha = 2;
		}
		if (read(handle, &do_shadow, sizeof(do_shadow))!=sizeof(do_shadow))
		{
			do_shadow = 1;
		}
		close(handle);
	}
	else
	{
		flag = 1;
	}

	if (flag)
	{
		/* flag=1; */
		memset(history, 0, sizeof(history));
		memset(hist_len, 0, sizeof(hist_len));
		memset(words, 0, sizeof(words));
		domusic   = 0;
		dosound   = 1;
		do_alpha  = 2;
		do_shadow = 1;
		memset(&pdata, 0, sizeof(pdata));
		pdata.show_names = 1;
		for (n = 0; n<12; n++)
		{
			pdata.xbutton[n].skill_nr = -1;
			strcpy(pdata.xbutton[n].name, "-");
		}
		memset(&okey, 0, sizeof(okey));
		strcpy(okey.name, "New Account");
	}
}

void save_options(void)
{
	int handle;

	handle = open("merc.dat", O_WRONLY | O_BINARY | O_CREAT | O_TRUNC, 0666);
	if (handle!=-1)
	{
		write(handle, history, sizeof(history));
		write(handle, hist_len, sizeof(hist_len));
		write(handle, words, sizeof(words));
		write(handle, &domusic, sizeof(domusic));
		write(handle, &dosound, sizeof(dosound));
		write(handle, &pdata, sizeof(pdata));
		write(handle, &okey, sizeof(okey));
		write(handle, &do_alpha, sizeof(do_alpha));
		write(handle, &do_shadow, sizeof(do_shadow));
		close(handle);
	}
}

void load_char(char *name)
{
	int handle, n, flag = 0;
	char buf[256];

	if (!plat_confirm("Are you sure?", load_msg))
	{
		return;
	}

	handle = open(name, O_RDONLY | O_BINARY);
	if (handle==-1)
	{
		sprintf(buf, "Could not open file \"%s\".", name);
		plat_message("Error", buf, 1);
		return;
	}

	if (lseek(handle, 0, SEEK_END)>(long) (sizeof(struct pdata) + sizeof(struct key)))
	{
		flag = 1;
	}
	lseek(handle, 0, SEEK_SET);

	read(handle, &okey, sizeof(struct key));
	if (read(handle, &pdata, sizeof(struct pdata))!=sizeof(struct pdata) || flag)
	{
		pdata.hide = 0;
		pdata.show_names = 1;
		pdata.show_proz  = 1;
		pdata.cname[0] = 0;
		pdata.ref[0]  = 0;
		pdata.desc[0] = 0;
		pdata.changed = 0;

		for (n = 0; n<12; n++)
		{
			pdata.xbutton[n].skill_nr = -1;
			strcpy(pdata.xbutton[n].name, "-");
		}
	}

	close(handle);

	pdata.changed = 1;
}

void save_char(char *name)
{
	int handle;
	char buf[256];

	handle = open(name, O_WRONLY | O_BINARY | O_CREAT | O_TRUNC, 0600);
	if (handle==-1)
	{
		sprintf(buf, "Could not open file \"%s\".", name);
		plat_message("Error", buf, 1);
		return;
	}

	write(handle, &okey, sizeof(struct key));
	write(handle, &pdata, sizeof(struct pdata));

	close(handle);

	sprintf(buf, "Saved as \"%s\".", name);
	plat_message("Done", buf, 0);
}

void so_connect(void *unused);

/* the server's template for a new character of setup-screen race 1..4
   (Templar, Mercenary, Harakim, Seyan'Du) and gender 1 = male, 2 = female;
   the server only accepts Templar, Mercenary or Harakim, anything else
   becomes a Mercenary */
int race_template(int r, int s)
{
	static const int male[4] = { 3, 2, 4, 13 }, female[4] = { 77, 76, 78, 79 };

	if (r<1 || r>4)
	{
		r = 4;
	}
	return(s==1 ? male[r - 1] : female[r - 1]);
}

/* sent with the login (socket.c) */
int login_race = 0;

/* Start pressed on the setup screen (account fields already read into
   pdata/passwd): pick race/gender, save, and connect in the background.
   race and sex stay the screen's choice: the screen is still shown while
   connecting, and Start may be pressed again after a failed connection */
void setup_start(void)
{
	int r = race, s = sex;

	randomize();

	if (s==0)
	{
		s = random(2) + 1;
	}
	if (r==0)
	{
		r = random(4) + 1;
	}
	login_race = race_template(r, s);

	save_options();
	plat_thread_start(so_connect, NULL, 16384);
}

void options(void)
{
	setup_screen_run();
	save_options();
}
