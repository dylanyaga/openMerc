#include "core/compat.h"
#include "platform/system.h"
#include "app/app.h"
#include <string.h>
#include "platform/platform.h"
#include "Common/packet.h"
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#pragma hdrstop
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "app/client_root.h"

char path[256] = "";

void *xmalloc(int size);

extern int RED, GREEN, BLUE, RGBM, MAXXOVER;

struct gfx {
    int xs, ys;
    int off;
};
static_assert(sizeof(struct gfx) == 12, "struct gfx must match the gx00.idx layout");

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
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file gx00.idx not found!", 1);
        app().system->exit(1);
    }

    len = filelength(hidx);
    gfx = (struct gfx *)xmalloc(len);
    if (!gfx) {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Error allocating menory!", 1);
        app().system->exit(1);
    }
    if ((size_t)len < sizeof(struct gfx) * 40000) { /* as C compared: a failed filelength (-1) is not small */
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file gx00.idx corrupt!", 1);
        app().system->exit(1);
    }
    if (!read_all(hidx, gfx, len)) {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file gx00.idx could not be read!", 1);
        app().system->exit(1);
    }
    close(hidx);

    sprintf(file, "%sgx00.dat", path);

    hdat = open(file, O_RDONLY | O_BINARY);
    if (hdat == -1) /* was hidx: a missing gx00.dat went unnoticed */
    {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file gx00.dat not found!", 1);
        app().system->exit(1);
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
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file gx00.idx is corrupt!", 1);
        app().system->exit(1);
    }

    len = gfx[nr].xs * gfx[nr].ys * 2;
    ptr = (unsigned short *)xmalloc(len);
    if (!ptr) {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Error allocating memory!", 1);
        app().system->exit(1);
    }

    lseek(hdat, gfx[nr].off, SEEK_SET);
    if (!read_all(hdat, ptr, len)) {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file gx00.dat is corrupt!", 1);
        app().system->exit(1);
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

static FILE *fpng = NULL;
static int *idx = NULL;

int init_pnglib(void)
{
    int hidx, n;
    char file[sizeof(path) + 16];

    idx = (int *)calloc(MAXSPRITE, sizeof(int));

    sprintf(file, "%spnglib.idx", path);
    hidx = open(file, O_RDONLY | O_BINARY);
    if (hidx == -1) {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file pnglib.idx not found!", 1);
        app().system->exit(1);
    }

    for (n = 0; n < MAXSPRITE; n++) {
        if ((size_t)read(hidx, idx + n, sizeof(int)) < sizeof(int)) { /* as C compared: -1 is not short */
            break;
        }
    }
    /*if (n<MAXSPRITE) {
	   app().renderer->deinit();
	   client().settings.save();
	   app().platform->message("Error", "Graphics file pnglib.idx corrupt!", 1);
	   app().system->exit(1);
	   }*/
    sprintf(file, "%spnglib.dat", path);
    fpng = fopen(file, "rb");
    if (fpng == NULL) {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file pnglib.dat not found!", 1);
        app().system->exit(1);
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
