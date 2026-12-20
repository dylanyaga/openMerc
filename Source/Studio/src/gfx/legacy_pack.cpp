/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "gfx/legacy_pack.h"

#include <SDL3/SDL_iostream.h>
#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>

namespace fs = std::filesystem;

namespace {

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

/* "00123.PNG" -> 123 with kind; 0 when the name is no sprite file */
int sprite_file_number(const fs::path &p, PackKind &kind)
{
    const std::string name = lower(p.filename().string()), ext = lower(p.extension().string());
    const std::string stem = name.substr(0, name.size() - ext.size());

    if ((ext != ".png" && ext != ".bmp") || stem.empty() || stem.size() > 5 ||
        stem.find_first_not_of("0123456789") != std::string::npos) {
        return 0;
    }
    kind = ext == ".png" ? PackKind::LoosePng : PackKind::LooseBmp;
    return std::atoi(stem.c_str());
}

/* PNG width and height from the IHDR at the start of a stream's picture; false when it is no PNG */
bool png_size(const unsigned char *b, int &w, int &h)
{
    static const unsigned char SIG[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};

    if (memcmp(b, SIG, 8) != 0 || memcmp(b + 12, "IHDR", 4) != 0) {
        return false;
    }
    w = (int)((unsigned)b[16] << 24 | (unsigned)b[17] << 16 | (unsigned)b[18] << 8 | b[19]);
    h = (int)((unsigned)b[20] << 24 | (unsigned)b[21] << 16 | (unsigned)b[22] << 8 | b[23]);
    return w > 0 && h > 0 && w < 20000 && h < 20000;
}

constexpr int MAX_SIDE = 4096; /* a picture that says it is bigger is not decoded (pack sprites stay far below) */

/* the width and height a BMP's header gives; false when it gives none */
bool bmp_size(const unsigned char *b, int &w, int &h)
{
    uint32_t header;

    if (b[0] != 'B' || b[1] != 'M') {
        return false;
    }
    memcpy(&header, b + 14, 4);
    if (header == 12) { /* the oldest form: 16 bits each */
        w = b[18] | b[19] << 8;
        h = b[20] | b[21] << 8;
    } else {
        int32_t wide, high;

        memcpy(&wide, b + 18, 4);
        memcpy(&high, b + 22, 4);
        w = wide;
        h = (int)std::min<int64_t>(std::llabs((long long)high), INT32_MAX); /* negative: the top row comes first */
    }
    return w > 0 && h > 0;
}

/* may the picture that starts with these bytes be decoded? the decoders allocate what the header asks for */
bool decodable(const std::filesystem::path &file, bool is_png)
{
    std::ifstream f(file, std::ios::binary);
    unsigned char b[33] = {};
    int w = 0, h = 0;

    f.read((char *)b, sizeof(b));
    return (is_png ? png_size(b, w, h) : bmp_size(b, w, h)) && w <= MAX_SIDE && h <= MAX_SIDE;
}

std::vector<unsigned char> slurp(const fs::path &path)
{
    std::ifstream f(path, std::ios::binary);
    std::vector<unsigned char> out;
    char buf[65536];

    while (f.read(buf, sizeof(buf)) || f.gcount() > 0) {
        out.insert(out.end(), buf, buf + f.gcount());
    }
    return out;
}

bool read_bytes(std::ifstream &f, long long at, void *to, size_t n)
{
    f.clear();
    f.seekg(at);
    f.read((char *)to, (std::streamsize)n);
    return (size_t)f.gcount() == n;
}

/* the length of the PNG that starts at a position: the chunks up to and with IEND */
bool png_length(std::ifstream &f, long long at, long long file_size, size_t &len)
{
    long long pos = at + 8;

    for (int chunks = 0; chunks < 4096; chunks++) {
        unsigned char h[8];

        if (!read_bytes(f, pos, h, 8)) {
            return false;
        }
        const long long n = (long long)((unsigned)h[0] << 24 | (unsigned)h[1] << 16 | (unsigned)h[2] << 8 | h[3]);

        pos += 12 + n;
        if (pos > file_size) {
            return false;
        }
        if (memcmp(h + 4, "IEND", 4) == 0) {
            len = (size_t)(pos - at);
            return true;
        }
    }
    return false;
}

} // namespace

unsigned pack_rgb565(unsigned short v)
{
    if (v == 0xF81F) {
        return 0;
    }
    const unsigned r = (v >> 11 & 31), g = (v >> 5 & 63), b = (v & 31);

    return (r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16 | 0xff000000u;
}

SDL_Surface *to_straight_rgba(SDL_Surface *s)
{
    if (!s) {
        return nullptr;
    }
    bool had_alpha = SDL_ISPIXELFORMAT_ALPHA(s->format);

    if (SDL_ISPIXELFORMAT_INDEXED(s->format)) { /* a palette may carry a transparent colour */
        SDL_Palette *pal = SDL_GetSurfacePalette(s);

        for (int i = 0; pal && i < pal->ncolors; i++) {
            had_alpha = had_alpha || pal->colors[i].a != 255;
        }
    }
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);

    SDL_DestroySurface(s);
    if (!c) {
        return nullptr;
    }
    bool partly = false;

    for (int y = 0; y < c->h; y++) {
        unsigned char *row = (unsigned char *)c->pixels + (size_t)y * (size_t)c->pitch;

        for (int x = 0; x < c->w; x++) {
            partly = partly || (row[x * 4 + 3] > 0 && row[x * 4 + 3] < 255);
        }
    }
    const bool alpha_picture = had_alpha;
    bool premultiplied = false;

    if (alpha_picture && partly) {
        std::vector<float> ratios;

        for (int y = 0; y < c->h; y++) {
            const unsigned char *row = (const unsigned char *)c->pixels + (size_t)y * (size_t)c->pitch;

            for (int x = 0; x < c->w; x++) {
                const unsigned char *p = row + x * 4;

                if (p[3] > 0 && p[3] < 255) {
                    ratios.push_back((float)std::max({p[0], p[1], p[2]}) / (float)p[3]);
                }
            }
        }
        std::sort(ratios.begin(), ratios.end());
        premultiplied = ratios[(ratios.size() * 95) / 100 < ratios.size() ? (ratios.size() * 95) / 100 : 0] <= 3.0f;
    }
    for (int y = 0; y < c->h; y++) {
        unsigned char *row = (unsigned char *)c->pixels + (size_t)y * (size_t)c->pitch;

        for (int x = 0; x < c->w; x++) {
            unsigned char *p = row + x * 4;

            if (!alpha_picture) {
                p[3] = (p[0] >= 248 && p[1] < 4 && p[2] >= 248) ? 0 : 255;
            } else if (premultiplied && p[3] > 0) {
                for (int k = 0; k < 3; k++) {
                    p[k] = (unsigned char)std::min(255, p[k] * 255 / p[3]);
                }
            }
            if (p[3] == 0) {
                p[0] = p[1] = p[2] = 0;
            }
        }
    }
    return c;
}

const char *LegacyPack::kind_name(PackKind k)
{
    switch (k) {
    case PackKind::Gx00:
        return "gx00";
    case PackKind::PngLib:
        return "pnglib";
    case PackKind::LoosePng:
        return "loose png";
    case PackKind::LooseBmp:
        return "loose bmp";
    }
    return "";
}

bool LegacyPack::open(const std::string &folder, std::string &err)
{
    std::error_code ec;
    fs::path dir(folder);

    list.clear();
    root.clear();
    gx.close();
    png.close();
    if (fs::is_regular_file(dir, ec)) {
        dir = dir.parent_path();
    }
    if (!fs::is_directory(dir, ec)) {
        err = folder + ": not a folder";
        return false;
    }
    std::map<std::string, fs::path> names; /* lower case name -> the file */

    for (const auto &e : fs::directory_iterator(dir, ec)) {
        if (e.is_regular_file(ec)) {
            names[lower(e.path().filename().string())] = e.path();
        }
    }
    std::map<int, PackEntry> best; /* by number; lower rank wins */
    std::map<int, int> rank;
    auto offer = [&](const PackEntry &e, int r) {
        if (!rank.count(e.number) || r < rank[e.number]) {
            best[e.number] = e;
            rank[e.number] = r;
        }
    };

    /* gx00 */
    if (names.count("gx00.idx") && names.count("gx00.dat")) {
        gx_dat = names["gx00.dat"];
        const std::vector<unsigned char> b = slurp(names["gx00.idx"]);
        const long long size = (long long)fs::file_size(gx_dat, ec);

        for (size_t i = 0; i + 12 <= b.size() && i / 12 < 100000; i += 12) {
            int32_t v[3];

            memcpy(v, &b[i], 12);
            if (v[0] > 0 && v[0] <= 1000 && v[1] > 0 && v[1] <= 1000 && v[2] >= 0 &&
                (long long)v[2] + (long long)v[0] * v[1] * 2 <= size && i / 12 > 0) {
                PackEntry e;

                e.number = (int)(i / 12);
                e.kind = PackKind::Gx00;
                e.w = v[0];
                e.h = v[1];
                e.offset = v[2];
                offer(e, 3);
            }
        }
        gx.open(gx_dat, std::ios::binary);
    }
    /* pnglib */
    if (names.count("pnglib.idx") && names.count("pnglib.dat")) {
        png_dat = names["pnglib.dat"];
        const std::vector<unsigned char> b = slurp(names["pnglib.idx"]);
        const long long size = (long long)fs::file_size(png_dat, ec);

        png.open(png_dat, std::ios::binary);
        for (size_t i = 0; i + 4 <= b.size() && i / 4 < 100000; i += 4) {
            int32_t off;

            memcpy(&off, &b[i], 4);
            if (off > 0 && (long long)off + 33 <= size && i / 4 > 0) {
                unsigned char h[33];
                PackEntry e;

                if (read_bytes(png, off, h, 33) && png_size(h, e.w, e.h)) {
                    e.number = (int)(i / 4);
                    e.kind = PackKind::PngLib;
                    e.offset = off;
                    offer(e, 1);
                }
            }
        }
    }
    /* loose files: here and in a gfx folder */
    std::vector<fs::path> loose;

    for (const auto &kv : names) {
        loose.push_back(kv.second);
    }
    {
        for (const auto &d : fs::directory_iterator(dir, ec)) {
            if (d.is_directory(ec) && lower(d.path().filename().string()) == "gfx") {
                for (const auto &e : fs::directory_iterator(d.path(), ec)) {
                    loose.push_back(e.path());
                }
            }
        }
    }
    for (const fs::path &p : loose) {
        PackKind kind;
        const int nr = sprite_file_number(p, kind);

        if (nr > 0) {
            PackEntry e;

            e.number = nr;
            e.kind = kind;
            e.file = p;
            std::ifstream f(p, std::ios::binary);
            unsigned char h[33] = {};

            f.read((char *)h, 33);
            if (kind == PackKind::LoosePng) {
                png_size(h, e.w, e.h);
            } else {
                bmp_size(h, e.w, e.h);
            }
            offer(e, kind == PackKind::LoosePng ? 0 : 2);
        }
    }
    for (const auto &kv : best) {
        list.push_back(kv.second);
    }
    if (list.empty()) {
        err = dir.string() + ": no gx00, pnglib or NNNNN.png/.bmp graphics found";
        return false;
    }
    root = dir.string();
    return true;
}

SDL_Surface *LegacyPack::load(const PackEntry &e, std::string &err)
{
    if (e.kind == PackKind::Gx00) {
        std::vector<unsigned short> px((size_t)e.w * (size_t)e.h);

        if (!read_bytes(gx, e.offset, px.data(), px.size() * 2)) {
            err = "sprite " + std::to_string(e.number) + ": gx00.dat is cut short";
            return nullptr;
        }
        SDL_Surface *s = SDL_CreateSurface(e.w, e.h, SDL_PIXELFORMAT_RGBA32);

        if (!s) {
            err = SDL_GetError();
            return nullptr;
        }
        for (int y = 0; y < e.h; y++) {
            uint32_t *row = (uint32_t *)((unsigned char *)s->pixels + (size_t)y * (size_t)s->pitch);

            for (int x = 0; x < e.w; x++) {
                row[x] = pack_rgb565(px[(size_t)y * (size_t)e.w + (size_t)x]);
            }
        }
        return s;
    }
    SDL_Surface *s = nullptr;
    const std::string too_big =
            "sprite " + std::to_string(e.number) + ": no picture up to " + std::to_string(MAX_SIDE) + " pixels a side";

    if (e.kind == PackKind::PngLib) {
        if (e.w > MAX_SIDE || e.h > MAX_SIDE) { /* open() read the size from the PNG itself */
            err = too_big;
            return nullptr;
        }
        std::error_code ec;
        size_t len = 0;

        if (!png_length(png, e.offset, (long long)fs::file_size(png_dat, ec), len)) {
            err = "sprite " + std::to_string(e.number) + ": pnglib.dat holds no whole PNG there";
            return nullptr;
        }
        std::vector<unsigned char> buf(len);

        if (!read_bytes(png, e.offset, buf.data(), len)) {
            err = "sprite " + std::to_string(e.number) + ": pnglib.dat is cut short";
            return nullptr;
        }
        s = SDL_LoadPNG_IO(SDL_IOFromConstMem(buf.data(), len), true);
    } else if (!decodable(e.file, e.kind == PackKind::LoosePng)) {
        err = too_big;
        return nullptr;
    } else if (e.kind == PackKind::LoosePng) {
        s = SDL_LoadPNG(e.file.string().c_str());
    } else {
        s = SDL_LoadBMP(e.file.string().c_str());
    }
    if (!s) {
        err = "sprite " + std::to_string(e.number) + ": " + SDL_GetError();
        return nullptr;
    }
    SDL_Surface *out = to_straight_rgba(s);

    if (!out) {
        err = "sprite " + std::to_string(e.number) + ": cannot convert the picture";
    }
    return out;
}
