#!/usr/bin/env python3
"""Converts the extracted graphics (Base/) into 8-bit RGBA PNGs (Converted/).

Every file keeps its name (only the extension becomes .png) and its folder
(gx00/, pnglib/, pnglib_drafts/, loose/). Transparency follows the client's renderer
(Source/Client/src/gfx/render.c), so each PNG shows what the game draws:

  * .bmp and RGB .png: the colour key is magenta as the 16-bit renderer sees
    it (RGB565 0xF81F: R >= 248, G < 4, B >= 248) -> alpha 0. The packer
    reduced the 24-bit source BMPs to RGB565 before the game compared, so
    this is exactly the set of pixels the game left out. For RGB .png,
    render_load_png itself only takes R > 250, G < 5, B > 250, but seven
    loose PNGs (17063, 17067-17072, 18000; the game doesn't ship them) use
    the RGB565-rounded 248,0,248 as their magenta.
  * RGBA .png: these came out of 3ds Max premultiplied (colour already mixed
    with black); render_load_png divides by alpha (min(255, c * 255 / a)).
    The same is done here, so the result is ordinary straight alpha.

Fully transparent pixels get RGB 0 (no magenta fringes when scaled later).
The PNGs are lossless; nothing is resampled.

usage: tools/convert_png.py [Base dir] [Converted dir] [-j N]
"""
import argparse
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image


def convert(src, dst):
    im = Image.open(src)
    im.load()
    if im.format == "PNG" and im.mode in ("RGBA", "LA") or (im.mode == "P" and "transparency" in im.info):
        a = np.asarray(im.convert("RGBA")).astype(np.uint32)
        rgb, alpha = a[..., :3], a[..., 3:4]
        safe = np.maximum(alpha, 1)
        rgb = np.where(alpha > 0, np.minimum(255, rgb * 255 // safe), rgb)
        out = np.concatenate([rgb, alpha], axis=2)
    else:
        rgb = np.asarray(im.convert("RGB")).astype(np.uint32)
        r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
        key = (r >= 248) & (g < 4) & (b >= 248)
        alpha = np.where(key, 0, 255)[..., None]
        out = np.concatenate([rgb, alpha], axis=2)
    out[out[..., 3] == 0] = 0
    Image.fromarray(out.astype(np.uint8), "RGBA").save(dst, optimize=True)


def job(args):
    src, dst = args
    try:
        convert(src, dst)
        return None
    except Exception as e:  # report and go on with the rest
        return f"{src}: {e}"


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("base", nargs="?", default=os.path.join(here, "..", "Base"))
    p.add_argument("out", nargs="?", default=os.path.join(here, "..", "Converted"))
    p.add_argument("-j", type=int, default=os.cpu_count())
    a = p.parse_args()

    jobs = []
    for root, _, files in os.walk(a.base):
        rel = os.path.relpath(root, a.base)
        for f in sorted(files):
            if f.lower().endswith((".bmp", ".png")):
                os.makedirs(os.path.join(a.out, rel), exist_ok=True)
                jobs.append((os.path.join(root, f), os.path.join(a.out, rel, os.path.splitext(f)[0] + ".png")))
    with ProcessPoolExecutor(a.j) as ex:
        errors = [e for e in ex.map(job, jobs, chunksize=64) if e]
    for e in errors:
        print(e, file=sys.stderr)
    print(f"converted {len(jobs) - len(errors)} of {len(jobs)} files into {a.out}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
