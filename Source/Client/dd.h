extern int MAXX, MAXY;
extern unsigned int volatile dd_tick;

int dd_init(int x, int y);
void dd_init_sprites();
int dd_change(int x, int y);
void dd_savescreen(void);
void dd_ticker(void);
void dd_init_sprites(void);
void restore_palette(void);
int dd_isvisible(void);
void dd_deinit(void);
void dd_shadow_clear(void);
void dd_shadow(int nr, int xpos, int ypos, int xoff, int yoff);
void dd_fillrect(int xf, int yf, int xs, int ys, unsigned short col);
void dd_showbox(int xf, int yf, int xs, int ys, unsigned short col);
void dd_puttext(int x, int y, int font, char *text);
void dd_flip(void);
void dd_tile_sprite(int nr, int sx, int sy, int w, int h, int shade);
