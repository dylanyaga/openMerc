extern int MAXX, MAXY;

int render_init(int x, int y);
void render_savescreen(void);
void render_init_sprites(void);
int render_isvisible(void);
void render_deinit(void);
void render_shadow_clear(void);
void render_shadow(int nr, int xpos, int ypos, int xoff, int yoff);
void render_fillrect(int xf, int yf, int xs, int ys, unsigned short col);
void render_dimrect(int xf, int yf, int xs, int ys, unsigned short bg);
void render_showbox(int xf, int yf, int xs, int ys, unsigned short col);
void render_puttext(int x, int y, int font, char *text);
void render_flip(void);
void render_tile_sprite(int nr, int sx, int sy, int w, int h, int shade);
