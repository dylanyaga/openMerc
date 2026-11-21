/*
 * Win32 setup screen: the original "Game Setup" dialog (merc.rc OPTIONS),
 * moved here from options.c in Phase 3b. The account/options state and the
 * merc.dat / .moa handling stay in portable options.c.
 */
#include "compat.h"
#include <stdio.h>
#include <windows.h>
#include <windowsx.h>   /* WM_CTLCOLOR */
#include "platform.h"
#include "dd.h"
#include "common.h"
#include "inter.h"
#include "merc.rh"

#define WM_SETUP_CLOSE (WM_APP + 1)

extern char passwd[15];
extern int  quit;
extern int  do_alpha;
extern int  do_shadow;
extern int  so_status;
extern int  domusic, dosound;
extern struct key okey;
extern struct pdata pdata;
extern int  race, sex;
extern char *new_msg1, *new_msg2;

void translate_okey2race(int *race_ptr, int *sex_ptr);
void load_char(char *name);
void save_char(char *name);
void save_options(void);
void setup_start(void);
void convert(void);
int  create_pnglib(void);

static HWND   dlg_hwnd = NULL;
static HBRUSH dlg_back = NULL;
static int    dlg_col, dlg_fcol;
static int    opmusic, opsound, opshadow;

int load_dialog(HWND hwnd, char *name)
{
	OPENFILENAME ofn;
	char filter[] = {MNAME " Character Save\0*.moa\0\0"};
	char buf[256] = {"\0"};
	int  disk, err;
	char dir[256], dir2[300];

	disk = getdisk();
	getcurdir(0, dir);

	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hwnd;
	ofn.hInstance = GetModuleHandle(NULL);
	ofn.lpstrFilter = filter;
	ofn.lpstrCustomFilter = NULL;
	ofn.nFilterIndex = 1;
	ofn.lpstrFile = buf;
	ofn.nMaxFile  = 256;
	ofn.lpstrInitialDir = NULL;
	ofn.lpstrTitle = "Load Character";
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
	ofn.nFileOffset = 0;
	ofn.nFileExtension = 0;
	ofn.lpstrDefExt = "moa";
	ofn.lCustData = 0;
	ofn.lpfnHook  = NULL;

	if (!GetOpenFileName(&ofn))
	{
		setdisk(disk);
		chdir(dir);
		return(0);
	}

	strcpy(name, buf);

	setdisk(disk);
	sprintf(dir2, "\\%s", dir);
	chdir(dir2);

	return(1);
}

int save_dialog(HWND hwnd, char *name)
{
	OPENFILENAME ofn;
	char filter[] = {MNAME " Character Save\0*.moa\0\0"};
	char buf[256];
	int  disk;
	char dir[256], dir2[300];

	disk = getdisk();
	getcurdir(0, dir);

	strcpy(buf, okey.name);
	strcat(buf, ".moa");

	memset(&ofn, 0, sizeof(ofn));
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = hwnd;
	ofn.hInstance = GetModuleHandle(NULL);
	ofn.lpstrFilter = filter;
	ofn.lpstrCustomFilter = NULL;
	ofn.nFilterIndex = 1;
	ofn.lpstrFile = buf;
	ofn.nMaxFile  = 256;
	ofn.lpstrInitialDir = NULL;
	ofn.lpstrTitle = "Save Character as";
	ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
	ofn.nFileOffset = 0;
	ofn.nFileExtension = 0;
	ofn.lpstrDefExt = "moa";
	ofn.lCustData = 0;
	ofn.lpfnHook  = NULL;

	if (!GetSaveFileName(&ofn))
	{
		setdisk(disk);
		chdir(dir);
		return(0);
	}

	strcpy(name, buf);

	setdisk(disk);
	sprintf(dir2, "\\%s", dir);
	chdir(dir2);

	return(1);
}

void update_race(HWND hwnd)
{
	if (race==1)
	{
		CheckRadioButton(hwnd, IDC_TEMP, IDC_SEY, IDC_TEMP);
	}
	if (race==2)
	{
		CheckRadioButton(hwnd, IDC_TEMP, IDC_SEY, IDC_MERC);
	}
	if (race==3)
	{
		CheckRadioButton(hwnd, IDC_TEMP, IDC_SEY, IDC_HARA);
	}
	if (race==4)
	{
		CheckRadioButton(hwnd, IDC_TEMP, IDC_SEY, IDC_SEY);
	}
	if (race==5)
	{
		CheckRadioButton(hwnd, IDC_TEMP, IDC_SEY, IDC_ARCHTEMPLAR);
	}
	if (race==6)
	{
		CheckRadioButton(hwnd, IDC_TEMP, IDC_SEY, IDC_ARCHHARAKIM);
	}
	if (race==7)
	{
		CheckRadioButton(hwnd, IDC_TEMP, IDC_SEY, IDC_WARRIOR);
	}
	if (race==8)
	{
		CheckRadioButton(hwnd, IDC_TEMP, IDC_SEY, IDC_SORCERER);
	}

	if (sex==1)
	{
		CheckRadioButton(hwnd, IDC_MALE, IDC_FEMALE, IDC_MALE);
	}
	if (sex==2)
	{
		CheckRadioButton(hwnd, IDC_MALE, IDC_FEMALE, IDC_FEMALE);
	}
}

void update_alpha(HWND hwnd)
{
	if (do_alpha==2)
	{
		CheckRadioButton(hwnd, IDC_FULLALPHA, IDC_NOALPHA, IDC_FULLALPHA);
	}
	if (do_alpha==1)
	{
		CheckRadioButton(hwnd, IDC_FULLALPHA, IDC_NOALPHA, IDC_PARTIALALPHA);
	}
	if (do_alpha==0)
	{
		CheckRadioButton(hwnd, IDC_FULLALPHA, IDC_NOALPHA, IDC_NOALPHA);
	}
}

#pragma argsused
INT_PTR CALLBACK OptionsProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	int n;
	char buf[256];
	static int done = 0;
	CREATESTRUCT *cs;

	switch (message)
	{
	case WM_SETUP_CLOSE:      /* login succeeded (posted by the connect thread) */
		dlg_hwnd = NULL;
		EndDialog(hwnd, 0);
		return(1);

	case WM_CTLCOLOR:
	case WM_CTLCOLORDLG:
	case WM_CTLCOLORSTATIC:
	case WM_CTLCOLORBTN:
	case WM_CTLCOLORSCROLLBAR:
		SetTextColor((HDC) wParam, dlg_fcol);
		SetBkColor((HDC) wParam, dlg_col);
		return((INT_PTR) dlg_back);   // brush handle: must not be truncated on 64-bit

	case WM_CLOSE:
		//if (IsDlgButtonChecked(hwnd,IDC_DOMUSIC)) domusic=1;
		//else domusic=0;
		if (IsDlgButtonChecked(hwnd, IDC_DOSOUND))
		{
			dosound = 1;
		}
		else
		{
			dosound = 0;
		}

		if (IsDlgButtonChecked(hwnd, IDC_DOSHADOW))
		{
			do_shadow = 1;
		}
		else
		{
			do_shadow = 0;
		}

		GetDlgItemText(hwnd, IDC_CNAME, pdata.cname, 79);
		GetDlgItemText(hwnd, IDC_DESC, pdata.desc, 149);

		save_options();
		dlg_hwnd = NULL;
		EndDialog(hwnd, 0);
		quit = 1;
		return(1);

	case WM_COMMAND:
		switch (LOWORD(wParam))
		{
		case    IDOK:
#ifdef DOCONVERT
			convert();
			create_pnglib();
			exit(1);
#endif

			if (so_status)
			{
				MessageBeep(MB_ICONEXCLAMATION);
				break;
			}
			//if (IsDlgButtonChecked(hwnd,IDC_DOMUSIC)) domusic=1;
			//else domusic=0;
			if (IsDlgButtonChecked(hwnd, IDC_DOSOUND))
			{
				dosound = 1;
			}
			else
			{
				dosound = 0;
			}
			if (IsDlgButtonChecked(hwnd, IDC_DOSHADOW))
			{
				do_shadow = 1;
			}
			else
			{
				do_shadow = 0;
			}

			GetDlgItemText(hwnd, IDC_CNAME, pdata.cname, 79);
			GetDlgItemText(hwnd, IDC_DESC, pdata.desc, 158);
			GetDlgItemText(hwnd, IDC_PASS, passwd, 15);

			setup_start();

			return(1);

		case    IDCANCEL:
			//if (IsDlgButtonChecked(hwnd,IDC_DOMUSIC)) domusic=1;
			//else domusic=0;
			if (IsDlgButtonChecked(hwnd, IDC_DOSOUND))
			{
				dosound = 1;
			}
			else
			{
				dosound = 0;
			}
			if (IsDlgButtonChecked(hwnd, IDC_DOSHADOW))
			{
				do_shadow = 1;
			}
			else
			{
				do_shadow = 0;
			}

			GetDlgItemText(hwnd, IDC_CNAME, pdata.cname, 79);
			GetDlgItemText(hwnd, IDC_DESC, pdata.desc, 149);

			save_options();
			dlg_hwnd = NULL;
			EndDialog(hwnd, 0);
			quit = 1;
			return(1);
		case    IDC_HELP:
			/* the original minimised the dialog first; under Wine/Wayland it
			   then can't be restored and the client looks frozen */
			plat_open_url(MHELP);
			break;
		case    IDC_NEWS:
			/* the original minimised the dialog first; under Wine/Wayland it
			   then can't be restored and the client looks frozen */
			plat_open_url(MNEWS);
			break;
		case    IDC_NEW:
			if (MessageBox(hwnd, new_msg1, "Are you sure?", MB_YESNO | MB_ICONQUESTION | MB_APPLMODAL)!=IDYES)
			{
				return(1);
			}
			if (MessageBox(hwnd, new_msg2, "Are you really sure?", MB_YESNO | MB_ICONQUESTION | MB_APPLMODAL)!=IDYES)
			{
				return(1);
			}
			okey.usnr  = 0;
			okey.pass1 = 0;
			okey.pass2 = 0;
			pdata.changed = 1;
			strcpy(okey.name, "New Account");
			SetDlgItemText(hwnd, IDC_RNAME, okey.name);
			return(1);
		case IDC_SAVE:
			if (save_dialog(hwnd, buf))
			{
				save_char(buf);
			}
			return(1);
		case IDC_LOAD:
			if (load_dialog(hwnd, buf))
			{
				load_char(buf);
			}
			SetDlgItemText(hwnd, IDC_RNAME, okey.name);

			SetDlgItemText(hwnd, IDC_CNAME, pdata.cname);
			SetDlgItemText(hwnd, IDC_DESC, pdata.desc);

			translate_okey2race(&race, &sex);

			update_race(hwnd);
			update_alpha(hwnd);
			return(1);
		/*case IDC_DOMUSIC:
		   opmusic=1-opmusic; CheckDlgButton(hwnd,IDC_DOMUSIC,opmusic);
		   return 1;*/
		case IDC_DOSOUND:
			opsound = 1 - opsound;
			CheckDlgButton(hwnd, IDC_DOSOUND, opsound);
			return(1);
		case IDC_DOSHADOW:
			opshadow = 1 - opshadow;
			CheckDlgButton(hwnd, IDC_DOSHADOW, opshadow);
			return(1);

		case IDC_CNAME:
			if (done && HIWORD(wParam)==EN_CHANGE)
			{
				n = SendDlgItemMessage(hwnd, LOWORD(wParam), EM_LINELENGTH, 0, 0);
				if (n>38)
				{
					GetDlgItemText(hwnd, LOWORD(wParam), buf, 79);
					buf[38] = 0;
					SetDlgItemText(hwnd, LOWORD(wParam), buf);
					MessageBeep(-1);
				}
				pdata.changed = 1;
			}
			return(1);

		case IDC_DESC:
			if (done && HIWORD(wParam)==EN_CHANGE)
			{
				n = SendDlgItemMessage(hwnd, LOWORD(wParam), EM_LINELENGTH, 0, 0);
				if (n>150)
				{
					GetDlgItemText(hwnd, LOWORD(wParam), buf, 149);
					buf[150] = 0;
					SetDlgItemText(hwnd, LOWORD(wParam), buf);
					MessageBeep(-1);
				}
				pdata.changed = 1;
			}
			return(1);

		case IDC_MALE:
			if (okey.usnr)
			{
				MessageBox(hwnd, "Changing the gender has no effect for existing accounts.", "Sorry", MB_OK | MB_ICONSTOP);
			}
			else
			{
				sex = 1;
			}
			update_race(hwnd);
			update_alpha(hwnd);
			return(1);

		case IDC_FEMALE:
			if (okey.usnr)
			{
				MessageBox(hwnd, "Changing the gender has no effect for existing accounts.", "Sorry", MB_OK | MB_ICONSTOP);
			}
			else
			{
				sex = 2;
			}
			update_race(hwnd);
			update_alpha(hwnd);
			return(1);

		case IDC_TEMP:
			if (okey.usnr)
			{
				MessageBox(hwnd, "Changing the race has no effect for existing accounts.", "Sorry", MB_OK | MB_ICONSTOP);
			}
			else
			{
				race = 1;
			}
			update_race(hwnd);
			update_alpha(hwnd);
			return(1);

		case IDC_MERC:
			if (okey.usnr)
			{
				MessageBox(hwnd, "Changing the race has no effect for existing accounts.", "Sorry", MB_OK | MB_ICONSTOP);
			}
			else
			{
				race = 2;
			}
			update_race(hwnd);
			update_alpha(hwnd);
			return(1);

		case IDC_HARA:
			if (okey.usnr)
			{
				MessageBox(hwnd, "Changing the race has no effect for existing accounts.", "Sorry", MB_OK | MB_ICONSTOP);
			}
			else
			{
				race = 3;
			}
			update_race(hwnd);
			update_alpha(hwnd);
			return(1);

		case IDC_SEY:
		case IDC_ARCHTEMPLAR:
		case IDC_ARCHHARAKIM:
		case IDC_WARRIOR:
		case IDC_SORCERER:
			if (okey.usnr)
			{
				MessageBox(hwnd, "Changing the race has no effect for existing accounts.", "Sorry", MB_OK | MB_ICONSTOP);
			}
			else
			{
				MessageBox(hwnd, "This race has to be earned, it cannot be chosen.", "Sorry", MB_OK | MB_ICONSTOP);
				race = 2;
			}
			update_race(hwnd);
			update_alpha(hwnd);
			return(1);

		case IDC_FULLALPHA:
			do_alpha = 2;
			update_alpha(hwnd);
			update_race(hwnd);
			return(1);

		case IDC_PARTIALALPHA:
			do_alpha = 1;
			update_alpha(hwnd);
			update_race(hwnd);
			return(1);

		case IDC_NOALPHA:
			do_alpha = 0;
			update_alpha(hwnd);
			update_race(hwnd);
			return(1);


		default:
			return(1);
		}
	case WM_INITDIALOG:
		dlg_hwnd = hwnd;

		//CheckDlgButton(hwnd,IDC_DOMUSIC,opmusic);
		CheckDlgButton(hwnd, IDC_DOSOUND, opsound);
		CheckDlgButton(hwnd, IDC_DOSHADOW, opshadow);

		SetFocus(GetDlgItem(hwnd, IDOK));

		SetDlgItemText(hwnd, IDC_RNAME, okey.name);

		SetDlgItemText(hwnd, IDC_CNAME, pdata.cname);
		SetDlgItemText(hwnd, IDC_DESC, pdata.desc);

		translate_okey2race(&race, &sex);

		update_race(hwnd);
		update_alpha(hwnd);

		sprintf(buf, MNAME " v%d.%02d.%02d  --  Game Options", VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255);
		SetWindowText(hwnd, buf);
		done = 1;
		return(1);

	default:
		return(0);
	}
}


void plat_setup_dialog(void)
{
	if (!dlg_back)
	{
		dlg_col  = GetSysColor(COLOR_BTNFACE);
		dlg_back = CreateSolidBrush(dlg_col);
		dlg_fcol = GetSysColor(COLOR_WINDOWTEXT);
	}

	opmusic  = domusic;
	opsound  = dosound;
	opshadow = do_shadow;

	if (DialogBox(GetModuleHandle(NULL), MAKEINTRESOURCE(OPTIONS), (HWND)plat_native_window(), OptionsProc)==-1)
	{
		MessageBeep(MB_ICONEXCLAMATION);
	}
	dlg_hwnd = NULL;
}

void plat_setup_status(const char *text)
{
	if (dlg_hwnd)
	{
		SetDlgItemText(dlg_hwnd, IDC_STATUS, text);
	}
}

void plat_setup_motd(const char *text)
{
	if (dlg_hwnd)
	{
		SetDlgItemText(dlg_hwnd, IDC_MOD, text);
	}
}

void plat_setup_close(void)
{
	/* the dialog must be ended on its own thread */
	if (dlg_hwnd)
	{
		PostMessage(dlg_hwnd, WM_SETUP_CLOSE, 0, 0);
	}
}
