#!/usr/bin/env python3
"""Checks Base/ (the source graphics) against the unpacked package.

usage: verify_sources.py <Base dir> <unpacked package dir>
The package dir is extract_sprites' output (gx00/, pnglib/) plus loose/.
Every Base/gx00 BMP must reduce to its packed RGB565 sprite (the packer kept
the top 5/6/5 bits); pnglib and loose must be identical byte for byte, with
the same sprite numbers on both sides.
"""
import os
import sys

import numpy as np
from PIL import Image


def by_number(d):
    return {f[:5]: os.path.join(d, f) for f in os.listdir(d)}


def main():
    base, pkg = sys.argv[1:3]
    errors = []
    for sub in ("gx00", "pnglib", "loose"):
        src, packed = by_number(os.path.join(base, sub)), by_number(os.path.join(pkg, sub))
        if set(src) != set(packed):
            errors.append(f"{sub}: numbers differ: {sorted(set(src) ^ set(packed))[:10]}")
        for n in sorted(set(src) & set(packed)):
            if sub == "gx00":
                a = np.asarray(Image.open(src[n]).convert("RGB")) >> np.array([3, 2, 3], np.uint8)
                b = np.asarray(Image.open(packed[n]).convert("RGB")) >> np.array([3, 2, 3], np.uint8)
                ok = a.shape == b.shape and (a == b).all()
            else:
                ok = open(src[n], "rb").read() == open(packed[n], "rb").read()
            if not ok:
                errors.append(f"{sub}/{n}: differs from the package")
        print(f"{sub}: {len(src)} source files, {len(set(src) & set(packed))} checked against the package")
    for e in errors:
        print(e, file=sys.stderr)
    print("sources match the package" if not errors else f"{len(errors)} differences")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
