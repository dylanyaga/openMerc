#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.
"""Packs a program with its files, for others to download.

  package.py OUT.zip|OUT.tar.gz FROM=TO...

TO is the name in the package, below one folder that is called like the package. FROM is a file, or a folder, of which
all pictures and text files are taken (*.png and *.toml, nothing hidden). With ! before it a file can be started
(!FROM=TO); a zip file keeps that for Linux too. Nothing is copied anywhere first, and the same files give the same
names, order and rights on every machine.
"""
import io
import os
import sys
import tarfile
import time
import zipfile
from pathlib import Path

KINDS = {".png", ".toml"}


def below(folder):
    """the files of a folder, in the order of their names"""
    for path in sorted(folder.rglob("*")):
        inside = path.relative_to(folder)
        if path.suffix in KINDS and path.is_file() and not any(p.startswith(".") for p in inside.parts):
            yield path, inside


def wanted(arguments):
    """(file, name in the package, can it be started)"""
    for a in arguments:
        source, _, name = a.removeprefix("!").partition("=")
        path = Path(source)
        if path.is_dir():
            files = [(p, f"{name}/{i.as_posix()}", False) for p, i in below(path)]
            if not files:
                sys.exit(f"package: no pictures or text files in {source}")
            yield from files
        elif name and path.is_file():
            yield path, name, a.startswith("!")
        else:
            sys.exit(f"package: there is no {source}" if name else f"package: FROM=TO, not {a}")


def write_zip(out, top, files):
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for path, name, starts in files:
            info = zipfile.ZipInfo(f"{top}/{name}", time.localtime(path.stat().st_mtime)[:6])
            info.compress_type = zipfile.ZIP_DEFLATED
            info.create_system = 3  # Unix: the rights count
            info.external_attr = (0o100755 if starts else 0o100644) << 16
            z.writestr(info, path.read_bytes())


def write_tar(out, top, files):
    with tarfile.open(out, "w:gz") as t:
        for path, name, starts in files:
            info = tarfile.TarInfo(f"{top}/{name}")
            data = path.read_bytes()
            info.size = len(data)
            info.mtime = int(path.stat().st_mtime)
            info.mode = 0o755 if starts else 0o644
            t.addfile(info, io.BytesIO(data))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out = Path(sys.argv[1])
    write = write_zip if out.suffix == ".zip" else write_tar
    top = out.name.removesuffix(".zip").removesuffix(".tar.gz")
    files = list(wanted(sys.argv[2:]))
    out.parent.mkdir(parents=True, exist_ok=True)
    half = out.with_name(out.name + ".part")
    write(half, top, files)
    os.replace(half, out)
    print(f"{out}: {len(files)} files, {out.stat().st_size / 1e6:.0f} MB")


if __name__ == "__main__":
    main()
