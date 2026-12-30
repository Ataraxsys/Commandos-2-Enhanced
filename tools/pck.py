#!/usr/bin/env python3
"""Lists and extracts the files of a Commandos 2 .PCK archive (DATA.PCK).

  pck.py list    DATA.PCK [pattern]
  pck.py extract DATA.PCK folder [pattern]      pattern example: "DATA/MENUS/*.GRL"

Format: the index is at the start of the file, as 48-byte entries:
name (36 bytes), type (0 file, 1 folder, 255 end of folder), size, offset.
"""
import argparse
import fnmatch
import os
import struct
import sys


def entries(f):
    """Yields (path, offset, size) for each file."""
    end = os.fstat(f.fileno()).st_size
    folders = []
    while True:
        e = f.read(48)
        if len(e) < 48:
            raise ValueError("unexpected end of the index: not a Commandos 2 .PCK?")
        name = e[:36].split(b"\0")[0].decode("latin-1")
        kind, size, offset = e[36], *struct.unpack_from("<2I", e, 40)
        if kind == 255:
            if folders:
                folders.pop()
            if not folders:
                return
        elif name in ("", ".", "..") or "/" in name or "\\" in name or ":" in name:
            raise ValueError("invalid name in the index: not a Commandos 2 .PCK?")
        elif kind == 1:
            folders.append(name)
        elif kind == 0 and offset + size <= end:
            yield "/".join(folders + [name]), offset, size
        else:
            raise ValueError("invalid entry %r: not a Commandos 2 .PCK?" % name)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = p.add_subparsers(dest="cmd", required=True)
    a = s.add_parser("list", help="show the files")
    a.add_argument("pck")
    a.add_argument("pattern", nargs="?", default="*")
    a = s.add_parser("extract", help="copy the files out of the archive")
    a.add_argument("pck")
    a.add_argument("folder")
    a.add_argument("pattern", nargs="?", default="*")
    o = p.parse_args()
    with open(o.pck, "rb") as f:
        found = [e for e in entries(f) if fnmatch.fnmatchcase(e[0].upper(), o.pattern.upper())]
        for path, offset, size in found:
            if o.cmd == "list":
                print("%10d  %s" % (size, path))
                continue
            to = os.path.join(o.folder, *path.split("/"))
            os.makedirs(os.path.dirname(to), exist_ok=True)
            f.seek(offset)
            with open(to, "wb") as g:
                g.write(f.read(size))
    print("%d file(s)" % len(found), file=sys.stderr)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as e:
        sys.exit("error: %s" % e)
