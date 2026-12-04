#include "core/compat.h"
#include <string.h>
#include "platform/platform.h"
#include "app/setup_screen.h"
#include "net/packet.h"
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#pragma hdrstop
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"

char path[256] = "";

void *xmalloc(int size);

extern int RED, GREEN, BLUE, RGBM, MAXXOVER;

struct gfx {
    int xs, ys;
    int off;
};
_Static_assert(sizeof(struct gfx) == 12, "struct gfx must match the gx00.idx layout");

void convert(void)
{
    unsigned short *dat;
    int m, n, handle, hidx, hdat, len, xs, ys, offset = 0, size, c, x, y, ok = 1;
    unsigned int r, g, b;
    char buf[512];
    unsigned char *ptr, *bits;
    struct gfx gfx;

    hidx = open("gx00.idx", O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0600);
    hdat = open("gx00.dat", O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0600);

    for (n = 0; n < 40000; n++) {
        sprintf(buf, "STATUS: Preparing gx00.dat: %3.0f%% done", 100.0 / 40000.0 * n);
        setup_status(buf);

        sprintf(buf, "gfx/%05d.bmp", n);

        handle = open(buf, O_RDONLY | O_BINARY);
        if (handle == -1) {
            gfx.xs = gfx.ys = gfx.off = 0;
            ok &= write_all(hidx, &gfx, sizeof(gfx));
            continue;
        }

        len = filelength(handle);
        ptr = len > 0 ? malloc(len) : NULL;
        if (!ptr || !read_all(handle, ptr, len)) /* unreadable: like a missing one */
        {
            close(handle);
            free(ptr);
            gfx.xs = gfx.ys = gfx.off = 0;
            ok &= write_all(hidx, &gfx, sizeof(gfx));
            continue;
        }
        close(handle);

        /* BITMAPFILEHEADER / BITMAPINFOHEADER fields at their file offsets */
        bits = ptr + get_u32(ptr + 10); /* bfOffBits */

        xs = get_s32(ptr + 18); /* biWidth */
        ys = get_s32(ptr + 22); /* biHeight */
        size = xs * ys;

        if (get_u16(ptr + 26) != 1 ||  /* biPlanes */
            get_u16(ptr + 28) != 24 || /* biBitCount */
            get_u32(ptr + 30))         /* biCompression */
        {
            free(ptr);
            gfx.xs = gfx.ys = gfx.off = 0;
            ok &= write_all(hidx, &gfx, sizeof(gfx));
            continue;
        }
        dat = malloc(size * 2);

        lseek(hidx, n * sizeof(struct gfx), SEEK_SET);
        gfx.xs = xs;
        gfx.ys = ys;
        gfx.off = offset;
        ok &= write_all(hidx, &gfx, sizeof(gfx));

        for (c = 0, y = ys - 1; y >= 0; y--) {
            m = y * xs * 3;
            for (x = 0; x < xs * 3; x += 3, c++) {
                r = bits[m + x] >> 3;
                g = bits[m + x + 1] >> 2;
                b = bits[m + x + 2] >> 3;
                dat[c] = (unsigned short)((r) + (g << 5) + (b << 11));
            }
        }
        ok &= write_all(hdat, dat, size * 2);
        offset += size * 2;

        free(ptr);
        free(dat);
    }
    close(hidx);
    close(hdat);
    if (!ok) {
        plat_message("Error", "Writing gx00.idx/gx00.dat failed (disk full?).", 1);
    }
}

struct gfx *gfx;
int gfxlen = 0;
int hdat;

void conv_init(void)
{
    int hidx, len;
    char file[sizeof(path) + 16];

    sprintf(file, "%sgx00.idx", path);

    hidx = open(file, O_RDONLY | O_BINARY);
    if (hidx == -1) {
        render_deinit();
        save_options();
        plat_message("Error", "Graphics file gx00.idx not found!", 1);
        exit(1);
    }

    len = filelength(hidx);
    gfx = xmalloc(len);
    if (!gfx) {
        render_deinit();
        save_options();
        plat_message("Error", "Error allocating menory!", 1);
        exit(1);
    }
    if (len < sizeof(struct gfx) * 40000) {
        render_deinit();
        save_options();
        plat_message("Error", "Graphics file gx00.idx corrupt!", 1);
        exit(1);
    }
    if (!read_all(hidx, gfx, len)) {
        render_deinit();
        save_options();
        plat_message("Error", "Graphics file gx00.idx could not be read!", 1);
        exit(1);
    }
    close(hidx);

    sprintf(file, "%sgx00.dat", path);

    hdat = open(file, O_RDONLY | O_BINARY);
    if (hdat == -1) /* was hidx: a missing gx00.dat went unnoticed */
    {
        render_deinit();
        save_options();
        plat_message("Error", "Graphics file gx00.dat not found!", 1);
        exit(1);
    }
}

void *conv_load(int nr, int *xs, int *ys)
{
    unsigned int r, g1, g2, b;
    int len, n, size;
    unsigned short *ptr;

    if (nr < 0 || nr >= 40000 || gfx[nr].xs == 0) {
        return NULL;
    }

    if (gfx[nr].xs < 0 || gfx[nr].xs > 1000 || gfx[nr].ys < 0 || gfx[nr].ys > 1000) {
        render_deinit();
        save_options();
        plat_message("Error", "Graphics file gx00.idx is corrupt!", 1);
        exit(1);
    }

    len = gfx[nr].xs * gfx[nr].ys * 2;
    ptr = xmalloc(len);
    if (!ptr) {
        render_deinit();
        save_options();
        plat_message("Error", "Error allocating memory!", 1);
        exit(1);
    }

    lseek(hdat, gfx[nr].off, SEEK_SET);
    if (!read_all(hdat, ptr, len)) {
        render_deinit();
        save_options();
        plat_message("Error", "Graphics file gx00.dat is corrupt!", 1);
        exit(1);
    }

    *xs = gfx[nr].xs;
    *ys = gfx[nr].ys;

    if (RGBM == 0) {
        return ptr;
    }

    size = gfx[nr].xs * gfx[nr].ys;

    for (n = 0; n < size; n++) {
        r = ptr[n] >> 11;
        g1 = (ptr[n] & 0x7e0) >> 5;
        g2 = (ptr[n] & 0x7e0) >> 6;
        b = ptr[n] & 0x1f;

        switch (RGBM) {
        case 1:
            ptr[n] = (unsigned short)((r << 10) | (g2 << 5) | (b));
            break;
        case 2:
            ptr[n] = (unsigned short)((r) | (g1 << 5) | (b << 11));
            break;
        }
    }

    return ptr;
}

int create_pnglib(void)
{
    int n, nr, hidx, hpng, hin, off, ok = 1;
    char *buf;
    int *idx;
    struct ffblk ff;

    hidx = open("pnglib.idx", O_WRONLY | O_TRUNC | O_CREAT | O_BINARY, 0666);
    hpng = open("pnglib.dat", O_WRONLY | O_TRUNC | O_CREAT | O_BINARY, 0666);

    if (hidx == -1 || hpng == -1) {
        plat_message("oops", "creating files failed in create_pnglib()", 0);
        return 0;
    }

    idx = calloc(MAXSPRITE, sizeof(int));
    buf = malloc(1024 * 256);

    ok &= write_all(hpng, "SCAR", 4);
    off = 4;

    if (chdir("gfx") != 0) {
        plat_message("oops", "no gfx folder in create_pnglib()", 0);
        close(hidx);
        close(hpng);
        free(idx);
        free(buf);
        return 0;
    }
    if (!findfirst("*.png", &ff, FA_ARCH)) {
        do {
            nr = atoi(ff.ff_name);
            if (nr < 0 || nr >= MAXSPRITE) {
                continue;
            }
            sprintf(buf, "STATUS: Preparing pnglib.dat: %d", nr);
            setup_status(buf);

            hin = open(ff.ff_name, O_RDONLY | O_BINARY);
            if (hin == -1) {
                continue;
            }

            n = read(hin, buf, 1024 * 256);
            close(hin);
            if (n < 1) {
                continue;
            }
            ok &= write_all(hpng, buf, n);

            idx[nr] = off;
            off += n;

            //printf("off=%d, nr=%d (%d)\n",off,nr,idx[nr]);
        } while (!findnext(&ff));
    }
    if (chdir("..") != 0) {
        ok = 0;
    }

    for (n = 0; n < MAXSPRITE; n++) {
        ok &= write_all(hidx, idx + n, sizeof(int));
    }

    close(hidx);
    close(hpng);
    free(idx);
    free(buf);

    if (!ok) {
        plat_message("oops", "writing pnglib.idx/pnglib.dat failed in create_pnglib()", 0);
        return 0;
    }
    return 1;
}

static FILE *fpng = NULL;
static int *idx = NULL;

int init_pnglib(void)
{
    int hidx, n;
    char file[sizeof(path) + 16];

    idx = calloc(MAXSPRITE, sizeof(int));

    sprintf(file, "%spnglib.idx", path);
    hidx = open(file, O_RDONLY | O_BINARY);
    if (hidx == -1) {
        render_deinit();
        save_options();
        plat_message("Error", "Graphics file pnglib.idx not found!", 1);
        exit(1);
    }

    for (n = 0; n < MAXSPRITE; n++) {
        if (read(hidx, idx + n, sizeof(int)) < sizeof(int)) {
            break;
        }
    }
    /*if (n<MAXSPRITE) {
	   render_deinit();
	   save_options();
	   plat_message("Error", "Graphics file pnglib.idx corrupt!", 1);
	   exit(1);
	   }*/
    sprintf(file, "%spnglib.dat", path);
    fpng = fopen(file, "rb");
    if (fpng == NULL) {
        render_deinit();
        save_options();
        plat_message("Error", "Graphics file pnglib.dat not found!", 1);
        exit(1);
    }

    return 1;
}

FILE *load_pnglib(int nr)
{
    int off;

    if (nr < 0 || nr >= MAXSPRITE) {
        return NULL;
    }

    off = idx[nr];
    if (!off) {
        return NULL;
    }

    fseek(fpng, off, SEEK_SET);

    return fpng;
}
