#!/usr/bin/env python3
"""The one header every source file we own carries: Daniel Brockhaus's original
banner (kept as he wrote it), then the credit request for the openMerc
modernization.

    headers.py --check     list files without the header, exit 1 if there are any
    headers.py --fix       add it (or replace the original banner by it)

Covers the tracked .cpp .h .c .py .sh .js .css .html .rc .rh .vert .frag .glsl
.proto files and the Makefiles, except third_party/, generated proto/gen/ and
Resources/. Run from anywhere in the repo.
"""
import os
import re
import subprocess
import sys

MARKER = "modernized as openMerc by Dylan Yaga"
ORIGINAL = [
    "This file is part of 'Mercenaries of Astonia v2'",
    "Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)",
    "All rights reserved.",
]
CREDIT = [
    "openMerc, the 2026 modernization: Dylan Yaga.",
    "If you use this version, please credit both: \"based on the Mercenaries",
    "of Astonia engine by Daniel Brockhaus, " + MARKER + "\".",
    "Non-commercial use only, as the original licence asks.",
]
BODY = ORIGINAL + [""] + CREDIT

BLOCK = ("/" + "*" * 73 + "\n\n" + "".join("   " + l + "\n" if l else "\n" for l in BODY) +
         "\n " + "*" * 74 + "/\n")
HASH = "".join("# " + l + "\n" if l else "#\n" for l in BODY)
SLASH = "".join("// " + l + "\n" if l else "//\n" for l in BODY)
HTML = "<!--\n" + "".join("  " + l + "\n" if l else "\n" for l in BODY) + "-->\n"

OLD_BANNER = re.compile(r"/\*{10,}.*?Brockhaus.*?\*{10,}/[ \t]*\n?", re.S)
EXTS = {".cpp": BLOCK, ".h": BLOCK, ".c": BLOCK, ".js": BLOCK, ".css": BLOCK, ".rc": BLOCK, ".rh": BLOCK,
        ".py": HASH, ".sh": HASH, ".html": HTML, ".vert": SLASH, ".frag": SLASH, ".glsl": SLASH, ".proto": SLASH}


def files():
    top = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()
    out = subprocess.check_output(["git", "ls-files"], cwd=top, text=True).split("\n")
    for f in out:
        if not f or "third_party/" in f or "/proto/gen/" in f or f.startswith("Resources/"):
            continue
        base = os.path.basename(f)
        ext = os.path.splitext(f)[1]
        if ext in EXTS or base == "Makefile":
            yield top, f, (HASH if base == "Makefile" else EXTS[ext])


def fix_text(text, banner):
    if MARKER in text[:2000]:
        return text
    m = OLD_BANNER.match(text)
    if m:  # Daniel's own banner on top: the new one replaces it (it holds his text verbatim)
        return banner + "\n" + text[m.end():].lstrip("\n")
    pre = ""
    if banner is HASH and text.startswith("#!"):
        nl = text.index("\n") + 1
        pre, text = text[:nl], text[nl:]
    elif banner is HTML:
        m = re.match(r"<!doctype html>[ \t]*\n", text, re.I)
        if m:
            pre, text = text[:m.end()], text[m.end():]
    return pre + banner + ("\n" if text.strip() else "") + text


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else "--check"
    bad = []
    for top, f, banner in files():
        path = os.path.join(top, f)
        with open(path, encoding="utf-8", errors="surrogateescape") as fh:
            text = fh.read()
        if MARKER in text[:2000]:
            continue
        bad.append(f)
        if mode == "--fix":
            with open(path, "w", encoding="utf-8", errors="surrogateescape") as fh:
                fh.write(fix_text(text, banner))
    if mode == "--fix":
        print("headers added to %d files" % len(bad))
        return 0
    for f in bad:
        print("no header: " + f)
    return 1 if bad else 0


sys.exit(main())
