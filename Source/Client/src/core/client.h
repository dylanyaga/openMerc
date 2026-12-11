#include "Common/sizes.h"
#include "Common/skill_table.h"
#include "platform/sound.h" /* play_sound */

#define VERSION 0x020E06

#define MAXSPRITE 2000 + (32 * 1024)

/* the classic interface's size (the frame sprite 1 and every position in
   engine.cpp/input.cpp); the canvas is MAXX x MAXY (render.h) */
#define MODEX 800
#define MODEY 600

//#define DB_WINDOWED

#define MAPX TILEX
#define MAPY TILEY

#define MS_MOVE    0
#define MS_LB_DOWN 1
#define MS_RB_DOWN 2
#define MS_LB_UP   3
#define MS_RB_UP   4

#define TICK (1000 / TICKS)

#define HIGH_VAL (1 << 30)

#define QSIZE 8

struct xbutton {
    char name[8];
    int skill_nr;
    //   int skill_strength;
};

struct pdata {
    char cname[80];
    char ref[80];
    char desc[160];

    char changed;

    int hide;
    int show_names;
    int show_proz;
    struct xbutton xbutton[12];
} __attribute__((packed)); // Borland built with byte packing: merc.dat stores this raw

extern struct pdata pdata;

extern struct cplayer pl;
extern struct cmap *map;

void mouse(int x, int y, int state);

void cmd1s(int cmd, int val);
void add_look(unsigned short nr, char *name, unsigned short id);
int attrib_needed(int n, int v);
int hp_needed(int v);
int end_needed(int v);
int mana_needed(int v);
int skill_needed(int n, int v);
void xlog(char font, const char *format, ...) __attribute__((format(printf, 2, 3)));
void reset_block(void);

void save_options(void);
void load_options(void);
void options(void);

void xsend(unsigned char *buf);
void engine_tick(void);
void so_perf_report(int ticksize, int skip, int idle);
int game_loop(void);
int tick_do(void);
void init_engine(void);

void button_command(int nr);
void cmd_exit(void);
void cmds(int cmd, int x, int y);

struct key {
    unsigned int usnr;
    unsigned int pass1, pass2;
    char name[40];
    int race;
};

// on-disk sizes of the Borland build (merc.dat); must not change
static_assert(sizeof(struct pdata) == 477, "struct pdata must match the Borland merc.dat layout");
static_assert(sizeof(struct key) == 56, "struct key must match the Borland merc.dat layout");

struct look {
    unsigned char autoflag;
    unsigned short worn[MAXWORN];
    unsigned short sprite;
    unsigned int points;
    char name[40];
    unsigned int hp;
    unsigned int end;
    unsigned int mana;
    unsigned int a_hp;
    unsigned int a_end;
    unsigned int a_mana;
    unsigned short nr;
    unsigned short id;
    unsigned char extended;
    unsigned short item[MAXSHOP];
    unsigned int price[MAXSHOP];
    unsigned int pl_price;
};

extern struct look look;
extern struct look shop;
extern unsigned int show_shop;

#define HL_BUTTONBOX 1
#define HL_STATBOX   2
#define HL_BACKPACK  3
#define HL_EQUIPMENT 4
#define HL_SPELLBOX  5
#define HL_CITEM     6
#define HL_MONEY     7
#define HL_MAP       8
#define HL_SHOP      9
#define HL_STATBOX2  10

extern int hightlight;
extern int hightlight_sub;

#define CT_NONE 1
#define CT_TAKE 2
#define CT_DROP 3
#define CT_USE  4
#define CT_GIVE 5
#define CT_WALK 6
#define CT_HIT  7
#define CT_SWAP 8
#define CT_SEL  9

/* the skill list: skill_order[pos] is the skill number shown at place
   pos (engine.cpp keeps it sorted: learned first, by sort key and name) */
extern int skill_order[MAXSKILL];
void reset_skill_order(void);
void sort_skills(void);
inline const SkillRow &sorted_skill(int pos)
{
    return skill_table[skill_order[pos]];
}
extern const char *at_name[];

void render_puttext(int x, int y, int font, const char *text);
void render_gputc(int xpos, int ypos, int font, int c);
void render_gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff);
void render_putc(int xpos, int ypos, char font, int c);
void render_xputtext(int x, int y, int font, const char *format, ...) __attribute__((format(printf, 4, 5)));
void say(char *input);
void cmd1(int cmd, int x);
void init_xalloc(void);
void tlog(char *text, char font);
void do_msg(void);
