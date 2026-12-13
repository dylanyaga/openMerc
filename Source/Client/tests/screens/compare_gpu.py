#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Compares the frames of two replay runs (software and GPU renderer).

usage: compare_gpu.py SOFTWARE_DIR GPU_DIR [--big N] [--max-big-percent P] [--diffs DIR]

For every frame-NNNN.ppm both folders hold: the share of pixels where some channel differs by more than
N (default 40, the noise of 5/6/5 colours and the glow's rounding is far below that), and the mean
absolute difference. Exit status 1 when a frame has more than P percent such pixels (default 100: report
only). --diffs writes the worst frames' difference pictures (4x amplified).
"""
import argparse
import os
import sys

import numpy as np


def read_ppm(path):
    with open(path, "rb") as f:
        data = f.read()
    parts = data.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    return np.frombuffer(parts[3], dtype=np.uint8).reshape(h, w, 3)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("software")
    ap.add_argument("gpu")
    ap.add_argument("--big", type=int, default=40)
    ap.add_argument("--max-big-percent", type=float, default=100.0)
    ap.add_argument("--diffs")
    a = ap.parse_args()

    names = sorted(n for n in os.listdir(a.software) if n.endswith(".ppm") and os.path.exists(os.path.join(a.gpu, n)))
    if not names:
        print("no frames in both folders", file=sys.stderr)
        return 2
    rows = []
    for n in names:
        s = read_ppm(os.path.join(a.software, n)).astype(np.int16)
        g = read_ppm(os.path.join(a.gpu, n)).astype(np.int16)
        d = np.abs(s - g)
        big = float((d.max(axis=2) > a.big).mean() * 100)
        rows.append((n, big, float(d.mean()), d))
        print("%s  big %6.2f%%  mean %5.2f" % (n, big, d.mean()))
    worst = sorted(rows, key=lambda r: -r[1])[:5]
    print("worst:", ", ".join("%s %.2f%%" % (r[0], r[1]) for r in worst))
    print("average big %.2f%%, mean diff %.2f" % (sum(r[1] for r in rows) / len(rows), sum(r[2] for r in rows) / len(rows)))
    if a.diffs:
        os.makedirs(a.diffs, exist_ok=True)
        for n, big, mean, d in worst:
            img = np.clip(d * 4, 0, 255).astype(np.uint8)
            with open(os.path.join(a.diffs, "diff-" + n), "wb") as f:
                f.write(b"P6\n%d %d\n255\n" % (img.shape[1], img.shape[0]))
                f.write(img.tobytes())
    return 1 if any(r[1] > a.max_big_percent for r in rows) else 0


sys.exit(main())
