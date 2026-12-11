extern int MAXX, MAXY; /* the canvas (the frame drawn in memory) */

/* where the world is drawn: view_x/view_y place the isometric map (the old
   XPOS/YPOS), view_top is the first line of the world (the frame covers the
   lines above it) */
extern int view_x, view_y, view_top;

int render_init(int x, int y);
int render_resize(int w, int h, int integer_scale);
void render_sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h);
void render_sprite_rect_navy(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h);
void copyspritex(int nr, int xpos, int ypos, int effect);
void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale);
void render_savescreen(void);
void render_init_sprites(void);
int render_isvisible(void);
void render_deinit(void);
void render_shadow_clear(void);
void render_shadow(int nr, int xpos, int ypos, int xoff, int yoff);
void render_fillrect(int xf, int yf, int xs, int ys, unsigned short col);
void render_dimrect(int xf, int yf, int xs, int ys, unsigned short bg);
void render_showbox(int xf, int yf, int xs, int ys, unsigned short col);
void render_puttext(int x, int y, int font, const char *text);
void render_flip(void);
void render_tile_sprite(int nr, int sx, int sy, int w, int h, int shade);
