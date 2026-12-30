#!/usr/bin/env python3
"""Exports a Commandos 2 .FNC colour font to PNG (read only). Needs numpy and Pillow.

  fnc.py sheet FONT_19_COLOR.FNC out.png            every character
  fnc.py text  FONT_19_COLOR.FNC out.png "HELLO"    one line of text

Format: characters (cp1252) at 4, a 16-byte entry per character at 272 (width, height, ...),
offsets at 3728, pictures from 4592 (same runs as .GRL), palette at 4596.
"""
import argparse
import struct
import sys

import numpy as np
from PIL import Image

HALF, FULL = 128, 255


def read(path):
    """Returns {character: RGBA array}."""
    b = open(path, "rb").read()
    if len(b) < 5364:
        raise ValueError("%s is not a .FNC colour font" % path)
    chars = b[4:260].rstrip(b"\0")
    pal = np.frombuffer(b, np.uint8, 768, 4596).reshape(256, 3)
    font = {}
    for k, code in enumerate(chars):
        w, h = struct.unpack_from("<2I", b, 272 + 16 * k)
        if w > 256 or h > 256:
            raise ValueError("%s is not a .FNC colour font" % path)
        start = 4592 + struct.unpack_from("<I", b, 3728 + 4 * k)[0]
        rows = struct.unpack_from("<%dI" % h, b, start + 4)
        im = np.zeros((h, w, 4), np.uint8)
        for y in range(h):
            o, x = start + 4 + 4 * h + rows[y], 0
            while x < w:
                x += b[o]
                o += 1
                for alpha in (HALF, FULL, HALF):
                    if x >= w:
                        break
                    c = b[o]
                    im[y, x : x + c, :3] = pal[np.frombuffer(b, np.uint8, c, o + 1)]
                    im[y, x : x + c, 3] = alpha
                    o += c + 1
                    x += c
        font[bytes([code]).decode("cp1252", "replace")] = im
    return font


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = a.add_subparsers(dest="cmd", required=True)
    for cmd, args in (("sheet", ()), ("text", ("text",))):
        c = s.add_parser(cmd)
        for x in ("fnc", "png") + args:
            c.add_argument(x)
    o = a.parse_args()
    font = read(o.fnc)
    if o.cmd == "text":
        missing = sorted(set(o.text) - set(font))
        if missing or not o.text:
            raise ValueError("not in this font: %s" % " ".join(missing) if missing else "empty text")
        im = np.hstack([font[c] for c in o.text])
    else:
        cw, ch = max(g.shape[1] for g in font.values()) + 4, max(g.shape[0] for g in font.values()) + 4
        im = np.zeros(((len(font) + 15) // 16 * ch, 16 * cw, 4), np.uint8)
        for i, g in enumerate(font.values()):
            y, x = i // 16 * ch, i % 16 * cw
            im[y : y + g.shape[0], x : x + g.shape[1]] = g
    Image.fromarray(im, "RGBA").save(o.png)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, IndexError, struct.error) as e:
        sys.exit("error: %s" % e)
