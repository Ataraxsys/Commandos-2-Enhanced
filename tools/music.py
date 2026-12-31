#!/usr/bin/env python3
"""Rebuilds 31 of the 44 pieces of music of Commandos 2 in 44 kHz, from the soundtrack sold with the game on GOG.

  music.py game_folder soundtrack

game_folder: where DATA.PCK and DATA2.PCK are. soundtrack: the GOG zip, or a folder with its 29 tracks (MP3, or FLAC/WAV).
Writes DATA/SONIDOS/M_*.WAV in the game folder (about 500 MB). The game reads these files before the archives, which are not changed.
To go back, delete them.

Each piece keeps the length and the volume of the game's own, so that it loops at the same place. Where the soundtrack differs, mostly at
the end, the game's music takes over. The other 13 pieces have no match in the soundtrack.

Needs numpy, and ffmpeg in the PATH.
"""
import argparse
import io
import os
import shutil
import subprocess
import sys
import tempfile
import wave
import zipfile
from concurrent.futures import ThreadPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import numpy as np

import pck

RATE = 44100
# lengths of the 29 tracks, in seconds: they are recognised by it, whatever their name
LENGTHS = (174.92, 98.38, 205.56, 162.09, 171.73, 132.47, 241.84, 135.03, 146.81, 119.85, 145.69, 69.33, 113.69, 190.10, 84.22, 90.07,
           130.30, 107.60, 193.57, 134.25, 176.15, 138.58, 141.19, 136.28, 79.96, 100.05, 60.53, 142.21, 394.92)
# game music: track, then "from this second: shift in the track"
PIECES = {
    "BH_RY": (10, "0:.608"), "BH_SBN": (7, "0:177.956"), "BU_AGU": (2, "0:.621"), "BU_EXT": (19, "0:.604"), "BU_INT": (25, "0:.604"),
    "CREDIT": (15, "0:.631"), "CZ_EXT": (20, "0:.608"), "CZ_INT": (21, "0:68.358"), "ECL": (16, "0:.607"), "HL_AGU": (7, "0:107.760"),
    "HL_EXT": (1, "0:.108"), "HL_INT": (29, "0:207.646 41:166.961"),
    "IS_AGU": (18, "0:.608 4:48.609 8:.608 11:48.609 17:.608 23:48.609 25:.608 30:48.609"), "IS_EXT": (4, "0:.312"),
    "IS_INT": (13, "0:.608"),
    "KW_AGU": (28, "0:.575 3:78.573 13:.575 17:78.573 23:.575 29:78.573 30:.575 37:78.573 46:.575"), "KW_EXT": (11, "0:.608"),
    "MENU": (27, "0:.618"), "PA_EXT": (5, "0:.235"), "PA_INT": (21, "0:.608"), "PT_EXT": (6, "0:-6.997"), "PT_INT": (23, "0:.614"),
    "RY_AGU": (3, "0:.608"), "RY_EXT": (3, "0:67.012"), "RY_INT": (21, "0:.608"), "SB_DIA": (22, "0:.608"), "SB_INT": (23, "0:76.812"),
    "SB_NOC": (17, "0:.608"), "SH_EXT": (24, "0:.608"), "TU": (9, "0:44.270"), "TU_2": (14, "0:42.045"),
}
GAME_FROM = {"IS_INT": 92}  # the track has another ending from this second on


def read_wav(f):
    with wave.open(f) as w:
        if w.getsampwidth() != 2 or w.getnchannels() != 2:
            raise ValueError("unexpected sound format")
        return np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2) / 32768.0, w.getframerate()


def fast_len(n):
    p = 1 << int(np.ceil(np.log2(n)))
    return min(v for v in (p, p * 3 // 4, p * 5 // 8, p * 9 // 16) if v >= n)


def double(x):
    """22 to 44 kHz"""
    n = fast_len(len(x))
    f = np.fft.rfft(x, n, axis=0)
    g = np.zeros((n + 1, 2), complex)
    g[:len(f)] = f * 2
    return np.fft.irfft(g, 2 * n, axis=0)[:2 * len(x)]


def low(x):
    """what a 22 kHz file can hold, to compare the two"""
    n = fast_len(len(x))
    f = np.fft.rfft(x, n, axis=0)
    f[np.fft.rfftfreq(n, 1 / RATE) > 10500] = 0
    return np.fft.irfft(f, n, axis=0)[:len(x)]


def rms(x):
    return np.sqrt((x**2).mean())


def shift_of(a, b, at, end, shift, reach):
    """exact shift, around the expected one"""
    u0 = max(at, reach - shift, 0)
    u1 = min(end, len(b) - shift - reach, u0 + 30 * RATE)
    if u1 - u0 < RATE // 2:
        return shift
    x, y = a[u0:u1], b[u0 + shift - reach:u1 + shift + reach]
    n = fast_len(len(x) + len(y))
    c = np.fft.irfft((np.fft.rfft(y, n, axis=0) * np.conj(np.fft.rfft(x, n, axis=0))).sum(1), n)[:2 * reach + 1]
    return shift - reach + int(c.argmax())


def build(name, game, track):
    a, rate = read_wav(io.BytesIO(game))
    if rate != RATE // 2:
        raise ValueError("M_%s.WAV: unexpected rate %d" % (name, rate))
    a, b = double(a), read_wav(track)[0]
    length, al, bl = len(a), low(a), low(b)
    parts = [(int(float(t) * RATE), int(round(float(s) * RATE))) for t, s in (p.split(":") for p in PIECES[name][1].split())]
    out, outl, weight, fade = np.zeros((length, 2)), np.zeros((length, 2)), np.zeros(length), 441
    late = 0
    for i, (at, shift) in enumerate(parts):
        end = parts[i + 1][0] if i + 1 < len(parts) else length
        # decoders do not all start at the same sample: the first part gives the difference
        s = shift_of(al, bl, at, end, shift + late, 60 if i else 2205)
        late = late if i else s - shift
        v0, v1 = max(at - fade, -s, 0), min(end + fade, len(b) - s, length)
        w = np.ones(v1 - v0)
        if v0 > 0:
            w[:2 * fade] = np.linspace(0, 1, 2 * fade)
        if v1 < length:
            w[-2 * fade:] = np.minimum(w[-2 * fade:], np.linspace(1, 0, 2 * fade))
        out[v0:v1] += b[v0 + s:v1 + s] * w[:, None]
        outl[v0:v1] += bl[v0 + s:v1 + s] * w[:, None]
        weight[v0:v1] += w
    full = weight > .99
    gain = np.sqrt((al[full]**2).sum() / (outl[full]**2).sum())
    rest = (1 - np.minimum(weight, 1))[:, None]
    out, outl = out * gain + a * rest, outl * gain + al * rest
    # quarters of a second where the volumes differ: the game's music, with a 0.2 s fade
    q = RATE // 4
    n = (length + q - 1) // q
    bad = np.zeros(n, bool)
    for i in range(n):
        x, y = rms(al[i * q:(i + 1) * q]), rms(outl[i * q:(i + 1) * q])
        bad[i] = max(x, y) > 1.5e-3 and abs(20 * np.log10((y + 1e-5) / (x + 1e-5))) > 3
    bad = np.convolve(bad, np.ones(3), "same") > 0
    if bad[-8:].any():
        bad[n - 8 + int(np.argmax(bad[-8:])):] = True
    if bad[:8].any():
        bad[:8 - int(np.argmax(bad[:8][::-1]))] = True
    if name in GAME_FROM:
        bad[GAME_FROM[name] * 4:] = True
    k = np.repeat(bad.astype(float), q)[:length]
    c = RATE // 5
    cs = np.concatenate([[0], np.cumsum(np.pad(k, (c // 2, c - c // 2), "edge"))])
    k = ((cs[c:] - cs[:-c]) / c)[:length, None]
    return np.clip(np.round((out * (1 - k) + a * k) * 32767), -32768, 32767).astype("<i2")


def decode(ffmpeg, src, to):
    subprocess.run([ffmpeg, "-v", "fatal", "-nostdin", "-y", "-i", src, "-map", "0:a:0", "-ac", "2", "-ar", str(RATE), "-c:a", "pcm_s16le",
                    "-f", "wav", to], check=True)
    with wave.open(to) as w:
        return w.getnframes() / RATE


def tracks(ffmpeg, soundtrack, tmp, jobs):
    """decodes the soundtrack; returns {track number: file}"""
    ext = (".mp3", ".flac", ".wav")
    files = []
    if os.path.isdir(soundtrack):
        for d, _, names in os.walk(soundtrack):
            files += [os.path.join(d, n) for n in names if n.lower().endswith(ext)]
    else:
        with zipfile.ZipFile(soundtrack) as z:
            for i, m in enumerate(m for m in z.infolist() if m.filename.lower().endswith(ext)):
                files.append(os.path.join(tmp, "in%d%s" % (i, os.path.splitext(m.filename)[1])))
                with z.open(m) as f, open(files[-1], "wb") as g:
                    shutil.copyfileobj(f, g)
    out = [os.path.join(tmp, "%d.wav" % i) for i in range(len(files))]
    found = {}
    with ThreadPoolExecutor(jobs) as x:
        for f, t in zip(out, x.map(lambda p: decode(ffmpeg, *p), zip(files, out))):
            i = min(range(len(LENGTHS)), key=lambda i: abs(LENGTHS[i] - t))
            if abs(LENGTHS[i] - t) < .1:
                found.setdefault(i + 1, f)
    return found


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("game")
    p.add_argument("soundtrack")
    p.add_argument("--out", help="write the files in this folder instead of the game's")
    p.add_argument("--force", action="store_true", help="replace files that are already there")
    o = p.parse_args()
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise ValueError("ffmpeg not found: install it first")
    to = o.out or os.path.join(o.game, "DATA", "SONIDOS")
    there = [n for n in PIECES if os.path.exists(os.path.join(to, "M_%s.WAV" % n))]
    if there and not o.force:
        raise ValueError("%d of the files are already in %s: add --force to replace them" % (len(there), to))
    game = {}
    for archive in ("DATA.PCK", "DATA2.PCK"):
        with open(os.path.join(o.game, archive), "rb") as f:
            for path, offset, size in list(pck.entries(f)):
                name = path.upper().rpartition("/M_")[2][:-4]
                if name in PIECES and path.upper() == "DATA/SONIDOS/M_%s.WAV" % name:
                    f.seek(offset)
                    game[name] = f.read(size)
    if len(game) < len(PIECES):
        raise ValueError("music missing from DATA.PCK and DATA2.PCK: " + ", ".join(sorted(set(PIECES) - set(game))))
    jobs = min(4, os.cpu_count() or 1)
    with tempfile.TemporaryDirectory() as tmp:
        print("reading the soundtrack...", flush=True)
        found = tracks(ffmpeg, o.soundtrack, tmp, jobs)
        missing = sorted({t for t, _ in PIECES.values()} - set(found))
        if missing:
            raise ValueError("tracks not recognised in the soundtrack: " + ", ".join(map(str, missing)))
        os.makedirs(to, exist_ok=True)

        def one(name):
            sound = build(name, game[name], found[PIECES[name][0]])
            part = os.path.join(to, "M_%s.WAV.part" % name)
            with open(part, "wb") as f, wave.open(f, "wb") as w:
                w.setnchannels(2)
                w.setsampwidth(2)
                w.setframerate(RATE)
                w.writeframes(sound.tobytes())
            os.replace(part, part[:-5])
            return "M_%s.WAV" % name

        with ThreadPoolExecutor(jobs) as x:
            for line in x.map(one, PIECES):
                print(line, flush=True)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, zipfile.BadZipFile, subprocess.CalledProcessError) as e:
        sys.exit("error: %s" % e)
