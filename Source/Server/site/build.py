#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Build the public web site: site/pages/*.md -> <out>/*.html, plus site/static/.

    build.py <site-dir> <out-dir>

Pages are Markdown (the subset below) with a few header lines first
("title: ...", "menu: ...", "description: ..."), wrapped in layout.html.
home.md becomes index.html. Every internal link and image must exist, or
the build fails.

Markdown subset: # .. #### headings; paragraphs (a line ending in two
spaces breaks it); "- " lists (indent two spaces to nest); "> " quotes;
"---" a rule; lines starting with "<" are HTML, kept as they are up to the
next blank line; inline **bold**, *italic*, `code`, [text](url),
![alt](src). Python's standard library only.
"""
import html
import os
import re
import shutil
import sys

MENU = [  # (file, label): the header menu, in order
    ("index.html", "Home"), ("status.html", "Status"), ("who.html", "Who's Online"),
    ("rankings.html", "Rankings"), ("download.html", "Download"), ("manual.html", "Manual"),
    ("changes.html", "Changes"),
]
FOOTER = [
    ("terms.html", "Terms"), ("privacy.html", "Privacy"), ("bugs.html", "Bugs"),
    ("creators.html", "Creators"), ("contact.html", "Contact"), ("links.html", "Links"),
]


def inline(text):
    out = html.escape(text, quote=False)
    out = re.sub(r"`([^`]+)`", r"<code>\1</code>", out)
    out = re.sub(r"!\[([^\]]*)\]\(([^)\s]+)\)", r'<img src="\2" alt="\1">', out)
    out = re.sub(r"\[([^\]]+)\]\(([^)\s]+)\)", r'<a href="\2">\1</a>', out)
    out = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", out)
    out = re.sub(r"(?<![\w*])\*(?!\s)(.+?)(?<!\s)\*(?![\w*])", r"<em>\1</em>", out)
    return out


def paragraph(lines):
    parts = []
    for i, line in enumerate(lines):
        brk = line.endswith("  ") and i < len(lines) - 1
        parts.append(inline(line.strip()) + ("<br>" if brk else ""))
    return "<p>" + "\n".join(parts) + "</p>"


def list_block(lines):
    """nested lists from "- " items indented by two spaces per level"""
    out, stack = [], []
    for line in lines:
        indent = (len(line) - len(line.lstrip(" "))) // 2
        item = line.strip()[2:]
        while len(stack) > indent + 1:
            out.append("</li></ul>")
            stack.pop()
        if len(stack) < indent + 1:
            while len(stack) < indent + 1:
                out.append("<ul>")
                stack.append(True)
        else:
            out.append("</li>")
        out.append("<li>" + inline(item))
    while stack:
        out.append("</li></ul>")
        stack.pop()
    return "".join(out)


def markdown(text):
    blocks, lines = [], text.split("\n")
    i = 0
    while i < len(lines):
        line = lines[i]
        if not line.strip():
            i += 1
            continue
        m = re.match(r"(#{1,4}) (.*)", line)
        if m:
            n = len(m.group(1))
            anchor = re.sub(r"[^a-z0-9]+", "-", m.group(2).lower()).strip("-")
            blocks.append('<h%d id="%s">%s</h%d>' % (n, anchor, inline(m.group(2)), n))
            i += 1
            continue
        if line.strip() == "---":
            blocks.append("<hr>")
            i += 1
            continue
        group = []
        if line.startswith("<"):
            while i < len(lines) and lines[i].strip():
                group.append(lines[i])
                i += 1
            blocks.append("\n".join(group))
        elif line.lstrip().startswith("- "):
            while i < len(lines) and lines[i].strip() and (lines[i].lstrip().startswith("- ")):
                group.append(lines[i])
                i += 1
            blocks.append(list_block(group))
        elif line.startswith("> "):
            while i < len(lines) and lines[i].startswith(">"):
                group.append(lines[i][2:] if lines[i].startswith("> ") else "")
                i += 1
            blocks.append("<blockquote>" + markdown("\n".join(group)) + "</blockquote>")
        else:
            while i < len(lines) and lines[i].strip() and not re.match(r"(#{1,4} |---$|- |> |<)", lines[i].lstrip()):
                group.append(lines[i])
                i += 1
            blocks.append(paragraph(group))
    return "\n".join(blocks)


def page(path):
    text = open(path, encoding="utf-8").read()
    meta = {}
    head, _, body = text.partition("\n\n")
    for line in head.split("\n"):
        key, _, value = line.partition(":")
        meta[key.strip()] = value.strip()
    return meta, body


def nav(items, current):
    return "\n".join('<a href="%s"%s>%s</a>' % (f, ' aria-current="page"' if f == current else "", label)
                     for f, label in items)


def main():
    site, out = sys.argv[1], sys.argv[2]
    layout = open(os.path.join(site, "layout.html"), encoding="utf-8").read()
    if os.path.isdir(out):
        shutil.rmtree(out)
    shutil.copytree(os.path.join(site, "static"), out)
    built = []
    for name in sorted(os.listdir(os.path.join(site, "pages"))):
        if not name.endswith(".md"):
            continue
        meta, body = page(os.path.join(site, "pages", name))
        target = "index.html" if name == "home.md" else name[:-3] + ".html"
        doc = (layout.replace("{{title}}", html.escape(meta.get("title", "")))
               .replace("{{description}}", html.escape(meta.get("description", "")))
               .replace("{{menu}}", nav(MENU, target))
               .replace("{{footer}}", nav(FOOTER, target))
               .replace("{{content}}", markdown(body)))
        open(os.path.join(out, target), "w", encoding="utf-8").write(doc)
        built.append(target)

    # every internal link and image must exist
    broken = []
    for target in built:
        doc = open(os.path.join(out, target), encoding="utf-8").read()
        for ref in re.findall(r'(?:href|src)="([^"#?]+)', doc):
            if re.match(r"(https?:|mailto:|/api/)", ref):
                continue
            if not os.path.exists(os.path.join(out, ref.lstrip("/"))):
                broken.append("%s: %s" % (target, ref))
    if broken:
        sys.exit("site: broken links:\n  " + "\n  ".join(broken))
    print("site: %d pages in %s" % (len(built), out))


main()
