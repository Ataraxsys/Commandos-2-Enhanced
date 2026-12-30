#!/usr/bin/env python3
"""Converts Commandos 2 .GRL pictures (menus, interface) to PNG and back. Needs numpy and Pillow.

  grl.py list   MENU.GRL
  grl.py unpack MENU.GRL folder
  grl.py pack   MENU.GRL folder NEW.GRL     original + edited PNG files -> new file

Pictures you did not edit are copied as they are. Edited ones get a new 256-colour palette,
must keep their size, and have three levels of opacity: none, half, full.
The few pictures with several palettes (animated cursor, uniforms) can be unpacked, not edited.

Format: "GFRL", 5 integers (100, pictures, palettes, 64, 44), a 64-byte entry per picture
(name, offset, size, palette, format, width, height, origin x and y), a 44-byte entry per palette
(name, offset, size, colours), then the data. Each line is a series of runs:
transparent, half opaque, opaque, half opaque, and so on.
"""
import argparse
import os
import re
import struct
import sys

import numpy as np
from PIL import Image

HALF, FULL = 128, 255


def read(path):
    """Returns (header, pictures); a picture is a dict with name, data, palette, fields."""
    b = open(path, "rb").read()
    if b[:4] != b"GFRL" or len(b) < 24:
        raise ValueError("%s is not a .GRL file" % path)
    head = struct.unpack_from("<5I", b, 4)
    n, np_ = head[1:3]
    if head[3:] != (64, 44) or 24 + 64 * n + 44 * np_ > len(b):
        raise ValueError("%s: unknown kind of .GRL" % path)
    base = 24 + 64 * n + 44 * np_
    pictures = []
    for i in range(n):
        o = 24 + 64 * i
        off, size, pal, *rest = struct.unpack_from("<8I", b, o + 32)
        if pal >= np_:
            raise ValueError("%s: picture %d has no palette" % (path, i))
        q = 24 + 64 * n + 44 * pal
        po, ps, colours = struct.unpack_from("<3I", b, q + 32)
        pictures.append(dict(name=b[o : o + 32], data=b[base + off : base + off + size], palname=b[q : q + 32],
                             palette=b[base + po : base + po + ps], colours=colours, rest=rest))
    return head, pictures


def title(p):
    return p["name"].split(b"\0")[0].decode("latin-1")


def decode(p):
    """Returns an RGBA array."""
    fmt, w, h = p["rest"][:3]
    d = p["data"]
    if fmt != 2 or len(p["palette"]) < 768:
        raise ValueError("picture %s: format %d is not supported" % (title(p), fmt))
    pal = np.frombuffer(p["palette"], np.uint8, 768).reshape(256, 3)
    rows = struct.unpack_from("<%dI" % h, d, 4)
    im = np.zeros((h, w, 4), np.uint8)
    for y in range(h):
        o, x = 4 + 4 * h + rows[y], 0
        while x < w:
            x += d[o]
            o += 1
            for alpha in (HALF, FULL, HALF):
                if x >= w:
                    break
                c = d[o]
                im[y, x : x + c, :3] = pal[np.frombuffer(d, np.uint8, c, o + 1)]
                im[y, x : x + c, 3] = alpha
                o += c + 1
                x += c
    return im


def encode(im):
    """RGBA array -> (data, palette)."""
    h, w = im.shape[:2]
    alpha = np.where(im[:, :, 3] < 64, 0, np.where(im[:, :, 3] < 192, HALF, FULL))
    seen = im[:, :, :3][alpha > 0]
    index, pal = np.zeros((h, w), np.uint8), bytes(768)
    if len(seen):
        colours, inverse = np.unique(seen, axis=0, return_inverse=True)
        if len(colours) > 256:
            q = Image.fromarray(seen[None]).quantize(256, Image.Quantize.MEDIANCUT, kmeans=2, dither=Image.Dither.NONE)
            pal, index[alpha > 0] = bytes(q.getpalette()), np.asarray(q)[0]
        else:
            pal, index[alpha > 0] = colours.tobytes(), inverse.reshape(-1)
        pal = pal[:768].ljust(768, b"\0")
    rows, out = [], bytearray()
    for y in range(h):
        rows.append(len(out))
        x = 0
        while x < w:
            for level in (0, HALF, FULL, HALF):
                if x >= w:
                    break
                e = x
                while e < w and e - x < 255 and alpha[y, e] == level:
                    e += 1
                out.append(e - x)
                if level:
                    out += index[y, x:e].tobytes()
                x = e
    return struct.pack("<I%dI" % h, len(out), *rows) + bytes(out), pal


def write(path, head, pictures):
    n = len(pictures)
    table, palettes, data, pals = b"", b"", b"", b""
    total = sum(len(p["data"]) for p in pictures)
    for i, p in enumerate(pictures):
        table += p["name"] + struct.pack("<8I", len(data), len(p["data"]), i, *p["rest"])
        palettes += p["palname"] + struct.pack("<3I", total + len(pals), len(p["palette"]), p["colours"])
        data += p["data"]
        pals += p["palette"]
    with open(path, "wb") as f:
        f.write(b"GFRL" + struct.pack("<5I", head[0], n, n, 64, 44) + table + palettes + data + pals)


def png_name(i, p):
    return "%03d_%s.png" % (i, re.sub(r"[^A-Za-z0-9._-]", "_", title(p)))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = a.add_subparsers(dest="cmd", required=True)
    for cmd, args in (("list", ()), ("unpack", ("folder",)), ("pack", ("folder", "new"))):
        c = s.add_parser(cmd)
        for x in ("grl",) + args:
            c.add_argument(x)
    o = a.parse_args()
    head, pictures = read(o.grl)
    if o.cmd == "unpack":
        os.makedirs(o.folder, exist_ok=True)
    edited = 0
    for i, p in enumerate(pictures):
        if o.cmd == "list":
            print("%4d  %4dx%-4d  %s" % (i, p["rest"][1], p["rest"][2], title(p)))
            continue
        png = os.path.join(o.folder, png_name(i, p))
        if o.cmd == "unpack":
            Image.fromarray(decode(p), "RGBA").save(png)
        elif os.path.exists(png):
            new, old = np.asarray(Image.open(png).convert("RGBA")), decode(p)
            if new.shape != old.shape:
                raise ValueError("%s must stay %dx%d" % (png, old.shape[1], old.shape[0]))
            if not np.array_equal(new, old):
                if len(p["palette"]) != 768:
                    raise ValueError("%s has several palettes and cannot be edited" % png)
                p["data"], p["palette"] = encode(new)
                p["colours"] = 256
                edited += 1
    if o.cmd == "pack":
        if os.path.exists(o.new) and os.path.samefile(o.grl, o.new):
            raise ValueError("choose another name: the original file is never overwritten")
        write(o.new, head, pictures)
        print("%d picture(s), %d edited" % (len(pictures), edited))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, IndexError, struct.error) as e:
        sys.exit("error: %s" % e)
