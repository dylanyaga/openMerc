/*
 * extract_sprites: unpacks the client's packaged graphics into single files.
 *
 * Reads gx00.idx/.dat and pnglib.idx/.dat with the client's own readers
 * (Source/Client/src/gfx/sprite_files.c: conv_init/conv_load, init_pnglib/
 * load_pnglib, linked in unchanged) and writes
 *   <out>/gx00/NNNNN.bmp    every gx00 sprite as a 24-bit bottom-up .bmp, the
 *                           form the packer (convert()) read from gfx/; the
 *                           packed data is RGB565, expanded by bit
 *                           replication (magenta 0xF81F -> 255,0,255)
 *   <out>/pnglib/NNNNN.png  every pnglib entry, its PNG bytes unchanged
 *
 * usage: extract_sprites <dir with gx00.* and pnglib.*> <out dir>
 */
#include "core/compat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "core/client.h"

extern char path[256];
void conv_init(void);
void *conv_load(int nr, int *xs, int *ys);
int init_pnglib(void);
FILE *load_pnglib(int nr);

/* what sprite_files.c needs from the rest of the client */
int RED = 0xF800, GREEN = 0x07E0, BLUE = 0x001F, RGBM = 0, MAXXOVER = 0;
void *xmalloc(int size)
{
    return malloc(size);
}
void render_deinit(void)
{}
void save_options(void)
{}
void setup_status(const char *text)
{
    (void)text;
}
void plat_message(const char *title, const char *text, int error)
{
    (void)error;
    fprintf(stderr, "%s: %s\n", title, text);
}

static void put16(unsigned char *p, unsigned v)
{
    p[0] = v;
    p[1] = v >> 8;
}
static void put32(unsigned char *p, unsigned v)
{
    put16(p, v);
    put16(p + 2, v >> 16);
}

static int write_bmp(const char *file, const unsigned short *px, int xs, int ys)
{
    int stride = (xs * 3 + 3) & ~3, size = 54 + stride * ys, x, y;
    unsigned char *buf = calloc(1, size), *row;
    FILE *fp;

    buf[0] = 'B';
    buf[1] = 'M';
    put32(buf + 2, size);
    put32(buf + 10, 54);
    put32(buf + 14, 40);
    put32(buf + 18, xs);
    put32(buf + 22, ys);
    put16(buf + 26, 1);
    put16(buf + 28, 24);
    put32(buf + 34, stride * ys);
    put32(buf + 38, 2835);
    put32(buf + 42, 2835);
    for (y = 0; y < ys; y++) {
        row = buf + 54 + (ys - 1 - y) * stride;
        for (x = 0; x < xs; x++) {
            unsigned v = px[y * xs + x], r = v >> 11, g = (v >> 5) & 63, b = v & 31;
            row[x * 3 + 0] = (b << 3) | (b >> 2);
            row[x * 3 + 1] = (g << 2) | (g >> 4);
            row[x * 3 + 2] = (r << 3) | (r >> 2);
        }
    }
    fp = fopen(file, "wb");
    if (!fp || fwrite(buf, size, 1, fp) != 1) {
        free(buf);
        return 0;
    }
    free(buf);
    return fclose(fp) == 0;
}

struct entry {
    long off;
    int nr;
};

static int by_off(const void *a, const void *b)
{
    long d = ((const struct entry *)a)->off - ((const struct entry *)b)->off;
    return d < 0 ? -1 : d > 0;
}

int main(int argc, char **argv)
{
    char file[4096];
    int nr, xs, ys, ngx = 0, npng = 0, n, cnt = 0;
    struct entry *e;
    FILE *fp;
    long end;

    if (argc != 3) {
        fprintf(stderr, "usage: %s <graphics dir> <out dir>\n", argv[0]);
        return 2;
    }
    snprintf(path, sizeof(path), "%s/", argv[1]);
    snprintf(file, sizeof(file), "%s/gx00", argv[2]);
    mkdir(argv[2], 0777);
    mkdir(file, 0777);
    snprintf(file, sizeof(file), "%s/pnglib", argv[2]);
    mkdir(file, 0777);

    conv_init();
    for (nr = 0; nr < 40000; nr++) {
        unsigned short *px = conv_load(nr, &xs, &ys);
        if (!px) {
            continue;
        }
        snprintf(file, sizeof(file), "%s/gx00/%05d.bmp", argv[2], nr);
        if (!write_bmp(file, px, xs, ys)) {
            fprintf(stderr, "writing %s failed\n", file);
            return 1;
        }
        free(px);
        ngx++;
    }

    /* pnglib.dat is the PNG files back to back: an entry ends where the next
       one (by offset) starts */
    init_pnglib();
    e = calloc(MAXSPRITE, sizeof(*e));
    for (nr = 0; nr < MAXSPRITE; nr++) {
        if ((fp = load_pnglib(nr))) {
            e[cnt].off = ftell(fp);
            e[cnt].nr = nr;
            cnt++;
        }
    }
    qsort(e, cnt, sizeof(*e), by_off);
    fseek(fp = load_pnglib(e[0].nr), 0, SEEK_END);
    end = ftell(fp);
    for (n = 0; n < cnt; n++) {
        long next = end, len;
        int k;
        unsigned char *buf;
        FILE *out;

        for (k = n + 1; k < cnt; k++) {
            if (e[k].off > e[n].off) {
                next = e[k].off;
                break;
            }
        }
        len = next - e[n].off;
        buf = malloc(len);
        fp = load_pnglib(e[n].nr);
        if (fread(buf, len, 1, fp) != 1 || memcmp(buf, "\x89PNG", 4)) {
            fprintf(stderr, "pnglib entry %d: not a PNG\n", e[n].nr);
            return 1;
        }
        snprintf(file, sizeof(file), "%s/pnglib/%05d.png", argv[2], e[n].nr);
        out = fopen(file, "wb");
        if (!out || fwrite(buf, len, 1, out) != 1 || fclose(out)) {
            fprintf(stderr, "writing %s failed\n", file);
            return 1;
        }
        free(buf);
        npng++;
    }
    printf("gx00: %d sprites, pnglib: %d sprites\n", ngx, npng);
    return 0;
}
