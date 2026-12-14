/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The original game's packaged graphics, so sprites can be taken from them (or from another Astonia client's):
   gx00.idx/.dat (RGB565 pictures, magenta 0xF81F = clear; the index is 40000 entries of width, height, offset),
   pnglib.idx/.dat (one int offset per sprite number into a file of whole PNGs), and loose NNNNN.bmp/.png files in the
   folder or its gfx subfolder. A number found in several places is taken as the client does: loose PNG, pnglib,
   loose BMP, gx00. Pictures come out as straight-alpha RGBA the way Source/Graphics' converter made Resources/Graphics. */
#ifndef STUDIO_LEGACY_PACK_H
#define STUDIO_LEGACY_PACK_H

#include <SDL3/SDL_surface.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

enum class PackKind {
    Gx00,
    PngLib,
    LoosePng,
    LooseBmp
};

struct PackEntry {
    int number = 0;
    PackKind kind = PackKind::Gx00;
    int w = 0, h = 0;           /* 0 when the file could not be asked */
    long long offset = 0;       /* in gx00.dat or pnglib.dat */
    std::filesystem::path file; /* a loose file */
};

class LegacyPack {
  public:
    /* folder = a folder holding any of the files above (or one of the idx/dat files: its folder is used) */
    bool open(const std::string &folder, std::string &err);
    const std::vector<PackEntry> &entries() const
    {
        return list;
    }
    const std::string &where() const
    {
        return root;
    }
    /* the picture of one entry as RGBA32 (the caller frees it), nullptr with err when it cannot be read */
    SDL_Surface *load(const PackEntry &e, std::string &err);
    static const char *kind_name(PackKind k);

  private:
    std::string root;
    std::vector<PackEntry> list;
    std::filesystem::path gx_dat, png_dat;
    std::ifstream gx, png;
};

/* RGBA from an RGB565 value as gx00 holds it (alpha 0 for the magenta key) */
unsigned pack_rgb565(unsigned short v);

/* turns any loaded picture into the straight-alpha RGBA32 the game should show: a picture with no alpha keys magenta
   out; one with alpha whose colour is premultiplied (95th percentile of colour/alpha over the partly clear pixels
   <= 3) is divided by alpha; clear pixels become 0. Takes the surface; returns a new one (nullptr on failure). */
SDL_Surface *to_straight_rgba(SDL_Surface *s);

#endif
