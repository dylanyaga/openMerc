/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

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
#include "gfx/sprite_files.h"
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "app/client_root.h"

/* blocks carry their size in front, for the usedmem accounting the sprite
   cache uses (was HeapSize() on a Win32 heap) */
#define XHDR 16

void *SpriteMemory::xmalloc(int size)
{
    char *ptr;

    blockcnt++;
    blocktot++;

    ptr = (char *)malloc(size + XHDR);
    if (!ptr) {
        xlog(0, "out of memory (%d bytes)", size);
        abort(); /* the Win32 heap raised an exception here */
    }
    *(int *)ptr = size;
    usedmem += size + 16;

    return ptr + XHDR;
}

void SpriteMemory::xfree(void *ptr)
{
    char *p = (char *)ptr - XHDR;

    blockcnt--;
    usedmem -= *(int *)p + 16;

    free(p);
}

void *SpriteMemory::xcalloc(int size1, int size2)
{
    char *ptr;

    ptr = (char *)xmalloc(size1 * size2);
    memset(ptr, 0, size1 * size2);

    return ptr;
}

/* ---- SpriteFiles ---- */

void SpriteFiles::open_files(void)
{
    open_gx00();
    open_pnglib();
}

void SpriteFiles::open_gx00(void)
{
    int hidx, len;
    char file[sizeof(app().data_dir) + 16];

    sprintf(file, "%sgx00.idx", app().data_dir);

    hidx = open(file, O_RDONLY | O_BINARY);
    if (hidx == -1) {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file gx00.idx not found!", 1);
        app().system->exit(1);
    }

    len = filelength(hidx);
    gfx = (struct GfxEntry *)memory.xmalloc(len);
    if (!gfx) {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Error allocating menory!", 1);
        app().system->exit(1);
    }
    if ((size_t)len < sizeof(struct GfxEntry) * 40000) { /* as C compared: a failed filelength (-1) is not small */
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

    sprintf(file, "%sgx00.dat", app().data_dir);

    hdat = open(file, O_RDONLY | O_BINARY);
    if (hdat == -1) /* was hidx: a missing gx00.dat went unnoticed */
    {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file gx00.dat not found!", 1);
        app().system->exit(1);
    }
}

void *SpriteFiles::gx00(int nr, int *xs, int *ys)
{
    int len;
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
    ptr = (unsigned short *)memory.xmalloc(len);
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

    /* the files hold RGB565, the frame's format (the original converted
       them here for its 555 and BGR display modes) */
    return ptr;
}

void SpriteFiles::open_pnglib(void)
{
    int hidx, n;
    char file[sizeof(app().data_dir) + 16];

    idx = (int *)calloc(MAXSPRITE, sizeof(int));

    sprintf(file, "%spnglib.idx", app().data_dir);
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
    sprintf(file, "%spnglib.dat", app().data_dir);
    fpng = fopen(file, "rb");
    if (fpng == NULL) {
        app().renderer->deinit();
        client().settings.save();
        app().platform->message("Error", "Graphics file pnglib.dat not found!", 1);
        app().system->exit(1);
    }
}

FILE *SpriteFiles::pnglib(int nr)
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
