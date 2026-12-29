#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Makes the enhanced (4x) graphics of FreeDink PS5 from the player's own game files.

The game finds an enhanced picture by the content of the original file, so nothing of the game itself is changed.
Real-ESRGAN (a separate program that needs a graphics card with Vulkan) does the enlarging; everything else is here.
Work is kept per picture: stopped half-way, the same command goes on where it was."""
import argparse, functools, glob, io, os, re, shutil, struct, subprocess, sys, tempfile, time, zipfile, zlib
from pathlib import Path
from multiprocessing import Pool, freeze_support
import numpy as np
from PIL import Image, ImageFilter

VERSION = "1.0.0"
RECIPE = 1                       # part of the work folder's name: a changed recipe starts afresh
S, PAD, MAGIC = 4, 16, b"FDHDART1"
MODEL = "realesrgan-x4plus"
FNV0, FNVP, M64 = 14695981039346656037, 1099511628211, (1 << 64) - 1

HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(HERE, "setup_gui"), os.path.join(HERE, "..", "engine", "setup_gui"), os.path.join(HERE, "..", "setup_gui")):
    if os.path.isdir(_p): sys.path.insert(0, _p); break
NO_WINDOW = {"creationflags": 0x08000000} if os.name == "nt" else {}          # the AI program is a console program

# ---- small things --------------------------------------------------------------------------------------------------
class Stop(Exception):
    """Something the player has to know; shown without a traceback."""
def fnv(b, h=FNV0):
    for c in b: h = (h ^ c) * FNVP & M64
    return h
def write(path, data):
    with open(path + ".tmp", "wb") as f: f.write(data)
    os.replace(path + ".tmp", path)
def qoi(a):
    """QOI chunks (qoiformat.org) of RGBA pixels, without header and end mark; the same bytes as the usual encoder."""
    p = np.ascontiguousarray(a).reshape(-1, 4); n = len(p); out = np.zeros((n, 5), np.uint8); size = np.zeros(n, np.int64)
    q = np.vstack([np.array([[0, 0, 0, 255]], np.uint8), p[:-1]]); v = p.view(np.uint32)[:, 0]
    same = v == q.copy().view(np.uint32)[:, 0]
    # runs of at most 62: written at their last pixel
    i = np.arange(n); start = np.maximum.accumulate(np.where(same, -1, i)); long = i - start           # 1, 2, 3 ... inside a run
    end = same & ((long % 62 == 0) | np.append(~same[1:], True))
    out[end, 0] = 0xc0 | (long[end] - 1) % 62; size[end] = 1
    k = np.flatnonzero(~same); c = p[k].astype(np.int32); d = q[k].astype(np.int32)
    h = (c[:, 0] * 3 + c[:, 1] * 5 + c[:, 2] * 7 + c[:, 3] * 11) & 63
    o = np.argsort(h, kind="stable"); hit = np.zeros(len(k), bool)           # the last pixel with the same place in the table
    if len(k): hit[o[1:]] = (h[o[1:]] == h[o[:-1]]) & (v[k][o[1:]] == v[k][o[:-1]])
    first = np.zeros(len(k), bool)
    if len(k): first[o] = np.append(True, h[o[1:]] != h[o[:-1]])
    hit |= first & (v[k] == 0)                                                # the table starts with zeros
    e = ((c - d + 128) & 255) - 128; r, g, b = e[:, 0], e[:, 1], e[:, 2]; rg, bg = ((r - g + 128) & 255) - 128, ((b - g + 128) & 255) - 128
    rg, bg = r - g, b - g
    alpha = c[:, 3] != d[:, 3]; small = (np.abs(e[:, :3] * 2 + 1) <= 4).all(1)
    luma = (g >= -32) & (g < 32) & (rg >= -8) & (rg < 8) & (bg >= -8) & (bg < 8)
    t = np.zeros((len(k), 5), np.uint8); z = np.zeros(len(k), np.int64); todo = np.ones(len(k), bool)
    def put(m, *cols):
        nonlocal todo
        m = m & todo; z[m] = len(cols); todo &= ~m
        for j, w in enumerate(cols): t[m, j] = (w if np.isscalar(w) else w[m]) & 255
    put(hit, h); put(alpha, 0xff, c[:, 0], c[:, 1], c[:, 2], c[:, 3]); put(small, 0x40 | (r + 2) << 4 | (g + 2) << 2 | (b + 2))
    put(luma, 0x80 | (g + 32), (rg + 8) << 4 | (bg + 8)); put(todo, 0xfe, c[:, 0], c[:, 1], c[:, 2])
    out[k] = t; size[k] = z
    return out[np.arange(5)[None] < size[:, None]].tobytes()
def write_pack(path, entries):
    """entries: key -> (w, h, flags, length, function that gives the bytes)"""
    keys = sorted(entries); off = 16 + 32 * len(keys); index = b""
    with open(path + ".tmp", "wb") as f:
        f.seek(off)
        for k in keys:
            w, h, flags, get = entries[k]; b = get(); index += struct.pack("<QIIIIQ", k, w, h, flags, len(b), off); f.write(b); off += len(b)
        f.seek(0); f.write(MAGIC + struct.pack("<II", S, len(keys)) + index)
    os.replace(path + ".tmp", path); return off

# ---- the game's files ----------------------------------------------------------------------------------------------
def folder_files(d):
    r = {}
    for p, _, fs in os.walk(d):
        for f in fs: q = os.path.join(p, f); r[os.path.relpath(q, d).replace("\\", "/").lower()] = q
    return r
def script_text(b):
    """A compressed script (.d) as text."""
    n = b[0] - 128 if b and b[0] > 127 else 0; pairs = [b[1 + 2 * i:3 + 2 * i] for i in range(n)]; out = bytearray(); st = list(b[1 + 2 * n if n else 0:][::-1])
    while st and len(out) < 4 << 20:
        c = st.pop()
        if c < 128: out.append(c)
        elif c - 128 < n and len(pairs[c - 128]) == 2: st += [pairs[c - 128][1], pairs[c - 128][0]]
        else: break
    return out.decode("latin1")
def numbers(t): return [int(v) for v in t if re.fullmatch(r"-?\d+", v)]
class Game:
    """The files as the game sees them: the campaign, or an add-on over the campaign."""
    def __init__(self, base, mod=None):
        self.base = folder_files(base); self.mod = folder_files(mod) if mod else {}; self.problems = []
        own = self.mod or self.base
        for need in ("dink.dat", "map.dat"):
            if need not in own: raise Stop(f"{mod or base} has no {need}: this is not a game folder.")
        if "dink.ini" not in own and "dink.ini" not in self.base: raise Stop("dink.ini is missing.")
        self.seqs = []; have = set()                                          # (path, flags); every way a path is loaded
        def add(line):
            t = line.replace("\\", "/").split()
            if len(t) < 3 or not t[0].lower().startswith("load_sequence"): return
            fl = {v.upper() for v in t[3:4]} & {"BLACK", "LEFTALIGN"}; key = (t[1].lower().lstrip("/"), "".join(sorted(fl)))
            if key not in have: have.add(key); self.seqs.append(key)
        ini = self.read("dink.ini").decode("latin1")
        for l in ini.splitlines(): add(l)
        for t in self.scripts():
            for l in re.findall(r'(load_sequence\w*[^"\r\n;]*)"', t, re.I): add(l)
        known = {p for p, _ in self.seqs}; files = set()                       # and pictures nothing here loads: another add-on may
        for d in (own,):
            for k in d:
                if k.startswith("graphics/") and k.endswith(".bmp"): files.add(k)
                if k.startswith("graphics/") and k.endswith("/dir.ff"): files.update(k[:-6] + n for n in self.archive(d[k]))
        for p in sorted({f[:-6] for f in files if re.search(r"\d\d\.bmp$", f)} - known): self.seqs.append((p, ""))
    def path(self, name): return self.mod.get(name) or self.base.get(name)
    def read(self, name):
        with open(self.path(name), "rb") as f: return f.read()
    @functools.lru_cache(None)
    def scripts(self):
        own = self.mod or self.base; r = []
        for k in sorted(own):
            if not k.startswith("story/"): continue
            with open(own[k], "rb") as f: b = f.read()
            if k.endswith(".d"): r.append(script_text(b))
            elif k.endswith(".c") and k[:-2] + ".d" not in own: r.append(b.decode("latin1"))
        return r
    @functools.lru_cache(None)
    def archive(self, path):
        with open(path, "rb") as f: b = f.read()
        if len(b) < 4: return {}
        n = struct.unpack("<I", b[:4])[0]; e = []
        if 4 + 17 * n > len(b): self.problems.append(f"damaged archive {path}"); return {}
        for i in range(n): e.append((struct.unpack_from("<I", b, 4 + i * 17)[0], b[8 + i * 17:21 + i * 17].split(b"\0")[0].decode("latin1").lower()))
        e = [x for i, x in enumerate(e) if x[0] or i == n - 1]                 # Mystery Island has an empty entry in the middle
        return {a[1]: b[a[0]:c[0]] for a, c in zip(e, e[1:])}
    @functools.lru_cache(None)
    def place(self, path):
        """Where the game takes a sequence from: (archive or None, folder of files)."""
        d, n = os.path.split(path)
        for own in (self.mod, self.base):
            if d + "/dir.ff" in own: return own[d + "/dir.ff"], own
            if path + "01.bmp" in own: return None, own
        return None, {}
    def frame_bytes(self, path, f):
        """The file of a frame and whether it comes from an archive."""
        ff, own = self.place(path); n = f"{path}{f:02d}.bmp"
        if ff: b = self.archive(ff).get(os.path.basename(n)); return (b, True) if b else (None, True)
        if n not in own: return None, False
        with open(own[n], "rb") as h: return h.read(), False
    def frame(self, path, flags, f):
        """Pixels, mask of what is drawn, key; None if there is no such picture."""
        b, packed = self.frame_bytes(path, f)
        if not b: return None
        try: i = Image.open(io.BytesIO(b)); a = np.array(i.convert("RGB"))
        except Exception as e: self.problems.append(f"{path}{f:02d}: {e}"); return None
        black, left = "BLACK" in flags, "LEFTALIGN" in flags and packed
        m = np.ones(a.shape[:2], bool) if left else a.max(2) > 0 if black else a.min(2) < 255
        return a, m, fnv(bytes([2 if left else 1 if black else 0]), fnv(b)), b
    @functools.lru_cache(None)
    def tileset(self, s):
        """Picture and content number of a set of ground tiles."""
        n = f"tiles/ts{s + 1:02d}.bmp"
        if not self.path(n): return None, 0
        b = self.read(n)
        try: return np.array(Image.open(io.BytesIO(b)).convert("RGB")), fnv(b)
        except Exception as e: self.problems.append(f"{n}: {e}"); return None, 0
    def tile(self, t):
        a, _ = self.tileset(t // 128); k = t % 128; o = np.zeros((50, 50, 3), np.uint8)
        if a is not None: p = a[k // 12 * 50:k // 12 * 50 + 50, k % 12 * 50:k % 12 * 50 + 50]; o[:p.shape[0], :p.shape[1]] = p
        return o
    def ground(self, ids):
        o = np.zeros((400, 600, 3), np.uint8)
        for i, t in enumerate(ids): o[i // 12 * 50:i // 12 * 50 + 50, i % 12 * 50:i % 12 * 50 + 50] = self.tile(t)
        return o
    def ground_key(self, ids):
        h = FNV0
        for t in ids: h = fnv(struct.pack("<QQ", self.tileset(t // 128)[1], t % 128), h)
        return h
    @functools.cached_property
    def map(self):
        """(ground tiles of each screen, indoors or not)"""
        own = self.mod or self.base
        with open(own["dink.dat"], "rb") as f: d = f.read()
        with open(own["map.dat"], "rb") as f: m = f.read()
        if len(d) < 20 + 3076 * 3: raise Stop("dink.dat is too short.")
        loc = struct.unpack_from("<769i", d, 20); ind = struct.unpack_from("<769i", d, 20 + 3076 * 2); g = {}
        for n in range(1, 769):
            o = (loc[n] - 1) * 31280
            if loc[n] <= 0: continue
            if o + 7700 > len(m): self.problems.append(f"screen {n} is missing in map.dat"); continue
            ids = tuple(struct.unpack_from("<i", m, o + 20 + 80 * i)[0] for i in range(96))
            if all(0 <= t < 41 * 128 for t in ids): g[n] = ids
            else: self.problems.append(f"screen {n} uses unknown ground")
        return g, ind
    def full_pictures(self):
        """Pictures of 640x480 shown over the whole screen."""
        own = self.mod or self.base; names = {k for k in own if k.startswith("tiles/") and k.endswith(".bmp") and not os.path.basename(k).startswith("ts")}
        for t in self.scripts():
            for p in re.findall(r'(?:show_bmp|copy_bmp_to_screen)\s*\(\s*"([^"]+)"', t, re.I): names.add(p.replace("\\", "/").lower())
        for n in sorted(names):
            if n not in own: continue
            with open(own[n], "rb") as f: b = f.read()
            try: i = Image.open(io.BytesIO(b)); size = i.size
            except Exception as e: self.problems.append(f"{n}: {e}"); continue
            if size == (640, 480): yield n, fnv(b"\2", fnv(b))
            else: self.problems.append(f"{n}: {size[0]}x{size[1]}, only 640x480 is enhanced")

# ---- the recipe ----------------------------------------------------------------------------------------------------
def nb(m): p = np.pad(m.astype(int), 1); return p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:]
def dg(m): p = np.pad(m.astype(int), 1); return p[:-2, :-2] + p[2:, 2:] + p[2:, :-2] + p[:-2, 2:]
def split_at(a, m, t):
    """Separates the dotted shadow from the body: body mask, shadow mask."""
    blk = m & (a.max(2) <= t); tr = ~m; edge = 4 - nb(np.ones_like(m))
    s = blk & (nb(tr) + edge >= 2) & (dg(blk) >= 1) & (nb(blk) <= 1)
    for _ in range(3): s |= blk & (dg(s) >= 1) & (nb(tr) + edge >= 1) & (nb(blk & ~s) == 0)
    if s.sum() < 12: return m, np.zeros_like(m)
    return m & ~s, s | (tr & (nb(s) >= 2))
def split(a, m):
    b, s = split_at(a, m, 8); left = b & (a.max(2) <= 16) & (nb(m) == 0) & (dg(m) >= 2)      # dots of very dark red (gold knights)
    return split_at(a, m, 16) if left.sum() >= 25 else (b, s)
def fill(a, m, pad=PAD):
    """Lets the colours at the outline run outwards, so that the enlarger sees no border."""
    a = np.pad(a.astype(float), ((pad, pad), (pad, pad), (0, 0))); k = np.pad(m, pad).copy(); a[~k] = 0
    if not k.any(): return np.full(a.shape, 128, np.uint8)
    H, W = k.shape
    while not k.all():
        P = np.pad(a, ((1, 1), (1, 1), (0, 0))); K = np.pad(k, 1).astype(float); s = np.zeros_like(a); n = np.zeros(k.shape)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                w = K[1 + dy:1 + dy + H, 1 + dx:1 + dx + W]; s += P[1 + dy:1 + dy + H, 1 + dx:1 + dx + W] * w[..., None]; n += w
        g = ~k & (n > 0); a[g] = s[g] / n[g][:, None]; k |= g
    return a.round().astype(np.uint8)
def clean(a, t=16):
    """Averages only neighbours of similar colour: takes dither dots away, keeps edges."""
    a = a.astype(float); P = np.pad(a, ((1, 1), (1, 1), (0, 0)), mode="edge"); s = np.zeros_like(a); w = np.zeros(a.shape[:2] + (1,)); H, W = a.shape[:2]
    for dy, dx, g in ((0, 0, 4), (0, 1, 2), (1, 0, 2), (0, -1, 2), (-1, 0, 2), (1, 1, 1), (1, -1, 1), (-1, 1, 1), (-1, -1, 1)):
        q = P[1 + dy:1 + dy + H, 1 + dx:1 + dx + W]; k = g * np.exp(-(np.abs(q - a).mean(2, keepdims=True) / t) ** 2); s += q * k; w += k
    return (s / w).round().astype(np.uint8)
def fix(u, o, r=2.0):
    """Puts back what the AI changed at the original size: the original's colours and shapes."""
    h, w = o.shape[:2]; e = o.astype(float) - u.reshape(h, S, w, S, 3).mean((1, 3))
    e = Image.fromarray(np.clip(e / 2 + 128, 0, 255).round().astype(np.uint8)).filter(ImageFilter.GaussianBlur(r)).resize((w * S, h * S), Image.BICUBIC)
    return np.clip(u + (np.array(e).astype(float) - 128) * 2, 0, 255).round().astype(np.uint8)
def sharp(u, am=.6, r=2.2, lim=10):
    i = Image.fromarray(u); a = u.astype(float); d = a - np.array(i.filter(ImageFilter.GaussianBlur(r))).astype(float)
    lo = np.array(i.filter(ImageFilter.MinFilter(5))).astype(float) - lim; hi = np.array(i.filter(ImageFilter.MaxFilter(5))).astype(float) + lim
    return np.clip(np.clip(a + am * d, lo, hi), 0, 255)
def soft(m, g):
    h, w = m.shape; i = Image.fromarray(np.pad(m, 4, mode="edge").astype(np.uint8) * 255).resize(((w + 8) * S, (h + 8) * S), Image.BICUBIC).filter(ImageFilter.GaussianBlur(1.6))
    return np.clip((np.array(i).astype(float) / 255 - .5) * g + .5, 0, 1)[4 * S:-4 * S, 4 * S:-4 * S]
def cut(a): return a[PAD * S:-PAD * S, PAD * S:-PAD * S]

# The AI takes sand grain for noise and smooths it away. A fine grain is put back on sand.
def blur(a, s, mode="edge"):
    r = int(3 * s + 1); k = np.exp(-np.arange(-r, r + 1) ** 2 / (2 * s * s)); k /= k.sum(); a = np.asarray(a, np.float32)
    for ax in (0, 1):
        p = np.pad(a, [(r, r) if i == ax else (0, 0) for i in (0, 1)], mode=mode); n = a.shape[ax]
        a = sum(w * (p[i:i + n] if ax == 0 else p[:, i:i + n]) for i, w in enumerate(k)).astype(np.float32)
    return a
@functools.lru_cache(None)
def grains():       # the same for every picture: the frames of moving water must match
    norm = lambda a: (a - a.mean()) / a.std(); r = np.random.default_rng(7); n = (S * 400, S * 600)
    fine = norm(.75 * norm(blur(r.standard_normal(n), .75, "wrap")) + .55 * norm(blur(r.standard_normal(n), 1.7, "wrap")))
    return np.where(fine < 0, fine * 1.15, fine * .85), np.clip(norm(blur(r.standard_normal(n), 1.2, "wrap")) - 2.9, 0, 1)
def sand(u, o, k=1.35):
    b = np.dstack([blur(o[..., c].astype(float), 2) for c in range(3)]); r, g, l = b[..., 0], b[..., 1], b[..., 2]
    m = (r > 165) & (g > 135) & (r - l > 35) & (r - l < 120) & (r - g > 5) & (r - g < 55); m = blur(np.minimum(blur(m.astype(float), 1.5), m), 1.2)
    if m.mean() < .002 or blur(m, 6).max() < .6: return u                     # dots in cave walls and flames are not sand
    zoom = lambda a: np.array(Image.fromarray(np.asarray(a, np.float32)).resize((a.shape[1] * S, a.shape[0] * S), Image.BILINEAR))
    y = o.astype(float).mean(2); hp = y - blur(y, 1.2); up = blur(zoom(hp), 1.0); amp = float(hp[m > .9].std()) if (m > .9).any() else 8.
    fine, dark = grains(); n = (fine * amp * .75 + up * .45 - dark * 38) * k * zoom(m)
    return (u + n[..., None] * np.array([1., .97, .86])).clip(0, 255).round().astype(np.uint8)

# ---- menu pictures (Dink HD's own format) --------------------------------------------------------------------------
def rtpack(path):
    with open(path, "rb") as f: b = f.read()
    if b[:7] != b"RTPACK\0"[:7] or len(b) < 32 or b[16] != 1: raise Stop(f"{path} is not a menu picture of Dink Smallwood HD.")
    return zlib.decompress(b[32:])
def rttex(p):
    """RGBA exactly as the game holds it, so that the key matches."""
    u = lambda o: struct.unpack_from("<I", p, o)[0]; h, w, oh, ow = u(8), u(12), u(20), u(24)
    if p[:6] != b"RTTXTR" or u(16) != 5121 or len(p) != 124 + w * h * 4 or ow > w or oh > h: raise Stop("A menu picture has an unknown format.")
    a = np.frombuffer(p, np.uint8, offset=124).reshape(h, w, 4)[::-1][:oh, :ow].astype(np.uint32); al = a[..., 3:]
    c = np.where(al > 0, (a[..., :3] * 255 + al // 2) // np.maximum(al, 1), 0)
    return np.dstack([np.minimum(c, 255), al]).astype(np.uint8)
def menu_pictures(folder):
    for name, f in (("pop_up", "large/pop_up.rttex"), ("arrow", "large/button_arrow_back.rttex"), ("font", "font_normalx2.rtfont")):
        path = os.path.join(folder, *f.split("/"))
        if not os.path.exists(path): continue
        p = rtpack(path)
        if name == "font":
            first, end, colors, pairs = (struct.unpack_from("<H", p, o)[0] for o in (18, 20, 24, 26)); p = p[152 + (end - first) * 32 + pairs * 6 + colors * 8:]
        yield name, rttex(p)

# ---- one picture before and after the AI ---------------------------------------------------------------------------
# job: (key in hex, kind, what)   kinds: sprite (path, flags, frame), ground (screen, water, fire), full (file), menu (name)
G = None; WORK = None; MENU = None
def start(base, mod, menu, work):
    global G, WORK, MENU
    G = Game(base, mod); WORK = work; MENU = dict(menu_pictures(menu)) if menu else {}
def moving(ids, w, f): return tuple(t + w * 128 if 896 <= t < 1024 else t + f * 128 if 2304 <= t < 2432 else t for t in ids)
def ground_wide(n, w, f):
    """A screen's ground with a strip of the real neighbours around it: no seams between screens."""
    g, ind = G.map; o = np.pad(G.ground(moving(g[n], w, f)), ((PAD, PAD), (PAD, PAD), (0, 0)), mode="reflect"); c, r = (n - 1) % 32, (n - 1) // 32; P = PAD
    if not ind[n]:
        for dx, dy, D, Q in ((-1, 0, np.s_[P:-P, :P], np.s_[:, -P:]), (1, 0, np.s_[P:-P, -P:], np.s_[:, :P]), (0, -1, np.s_[:P, P:-P], np.s_[-P:, :]), (0, 1, np.s_[-P:, P:-P], np.s_[:P, :])):
            q = (r + dy) * 32 + c + dx + 1
            if 0 <= c + dx < 32 and 0 <= r + dy < 24 and q in g and ind[q] == ind[n]: o[D] = G.ground(moving(g[q], w, f))[Q]
    return o
def full(name): return np.array(Image.open(io.BytesIO(G.read(name))).convert("RGB"))
def before(job):
    """The picture given to the AI."""
    key, kind, what = job
    if kind == "sprite":
        a, m, _, _ = G.frame(*what); b, _ = split(a, m); x = clean(fill(a, b if b.any() else m))
    elif kind == "ground": x = clean(ground_wide(*what))
    elif kind == "full": x = np.pad(clean(full(*what)), ((PAD, PAD), (PAD, PAD), (0, 0)), mode="reflect")
    else:
        a = MENU[what[0]]; x = np.pad(np.repeat(a[..., 3:], 3, 2), ((PAD, PAD), (PAD, PAD), (0, 0))) if what[0] == "font" else fill(a[..., :3], a[..., 3] > 0)
    return x
def prepare(job):
    Image.fromarray(before(job)).save(os.path.join(WORK, "in", job[0] + ".png"), compress_level=1)
def finish(job):
    """The AI's picture made into the finished one, in the work folder; returns an error text or None."""
    key, kind, what = job; p = os.path.join(WORK, "out", key + ".png")
    try:
        with Image.open(p) as i: u = np.array(i.convert("RGB"))
    except Exception as e: return f"{key}: the AI step gave no picture ({e})"
    flags = 1
    if kind == "sprite":
        path, fl, f = what; a, m, _, raw = G.frame(path, fl, f); b, sh = split(a, m)
        if not b.any(): b = m; sh = np.zeros_like(m)
        o = fill(a, b)
        if u.shape != (o.shape[0] * S, o.shape[1] * S, 3): return f"{key}: wrong size from the AI step"
        u = cut(sharp(fix(u, o))); A = np.ones(u.shape[:2]) if m.all() else soft(b, 4.2)
        B = soft(sh | (b & (nb(sh) > 0)), 1.2) * .5 if sh.any() else np.zeros_like(A)
        own = own_alpha(raw, m)
        if own is not None: A = soft(m & (own == 255), 4.2); B = soft(m, 4.2) * 131 / 255
        al = A + B * (1 - A); rgb = u * (A / np.maximum(al, 1e-6))[..., None]
        x = np.dstack([rgb, al * 255]).clip(0, 255).round().astype(np.uint8); x[x[..., 3] == 0] = 0; h, w = m.shape
        data = qoi(x); flags = int((x[..., 3] == 255).all())
    elif kind == "ground":
        o = ground_wide(*what); h, w = 400, 600
        if u.shape != (o.shape[0] * S, o.shape[1] * S, 3): return f"{key}: wrong size from the AI step"
        x = cut(sharp(fix(u, o)).round().astype(np.uint8)); ids = moving(G.map[0][what[0]], *what[1:])
        if not any(18 * 128 <= t < 23 * 128 for t in ids): x = sand(x, o[PAD:-PAD, PAD:-PAD])     # fire tiles look like sand
        parts = []; im = Image.fromarray(x)
        for i in range(8): b = io.BytesIO(); im.crop((0, i * h // 2, w * S, (i + 1) * h // 2)).save(b, "JPEG", quality=92, subsampling=0, optimize=True); parts.append(b.getvalue())
        data = struct.pack("<9I", 8, *map(len, parts)) + b"".join(parts); flags = 3
    else:
        o = before(job)
        if u.shape != (o.shape[0] * S, o.shape[1] * S, 3): return f"{key}: wrong size from the AI step"
        if kind == "full":
            x = cut(sharp(fix(u, o)).round().astype(np.uint8)); h, w = 480, 640
            if not G.mod and what[0] == "tiles/map1.bmp":                       # the campaign's map goes on beside the picture
                s = map_sides(full(*what), x)
                if s is not None:
                    x = s[1]; side = np.dstack([s[0], np.full(s[0].shape[:2], 255, np.uint8)])
                    write(os.path.join(WORK, "done", f"{fnv(b'sides', int(key, 16)):016x}"), struct.pack("<III", 214, 480, 1) + qoi(side))
            x = np.dstack([x, np.full(x.shape[:2], 255, np.uint8)])
        else:
            a = MENU[what[0]]; h, w = a.shape[:2]
            if what[0] == "font": m = cut(fix(u, o, 1.0)).mean(2); x = np.dstack([np.full(m.shape + (3,), 255, np.uint8), np.clip((m - 128) * 1.6 + 128, 0, 255).round().astype(np.uint8)])
            else:
                m = np.pad(a[..., 3], PAD); m = cut(np.array(Image.fromarray(m).resize((m.shape[1] * S, m.shape[0] * S), Image.BICUBIC)))
                x = np.dstack([cut(sharp(fix(u, o)).round().astype(np.uint8)), m]); x[x[..., 3] == 0] = 0
        data = qoi(x); flags = int((x[..., 3] == 255).all())
    write(os.path.join(WORK, "done", key), struct.pack("<III", w, h, flags) + data)
    os.remove(p); os.remove(os.path.join(WORK, "in", key + ".png"))
def own_alpha(b, m):
    """The choice box has its own transparency (a background of 131 of 255), the only such picture of the game."""
    if struct.unpack_from("<H", b, 28)[0] != 32: return None
    h, w = m.shape; a = np.frombuffer(b, np.uint8, offset=struct.unpack_from("<I", b, 10)[0], count=w * h * 4).reshape(h, w, 4)[::-1, :, 3]
    v = set(np.unique(a[m]).tolist()); return a if v <= {0, 131, 255} and 131 in v and 255 in v else None
def map_sides(small, big, P=128, B=107):
    """The straw of the campaign's map, one tile of 128x128, laid on beside the picture: (both sides, picture)."""
    o = small.astype(float); e = big.astype(np.float32); yy, xx = np.mgrid[0:480, 0:640]; g = o.mean(2)
    def box(m, r): return np.lib.stride_tricks.sliding_window_view(np.pad(m, r, mode="edge"), (2 * r + 1, 2 * r + 1)).mean((2, 3))
    t = np.zeros((P, P)); t[yy[10:138, 165:293] % P, xx[10:138, 165:293] % P] = g[10:138, 165:293]
    like = box((np.abs(g - t[yy % P, xx % P]) < 16).astype(float), 3); ok = box((like > .9).astype(float), 2) > .999
    if ok.mean() < .1: return None                                             # another map: no straw
    ok[10:138, 165:293] = True; Q = S * P; pad = np.full((4 * Q, 5 * Q, 3), np.nan, np.float32); pad[:1920, :2560] = np.where(ok.repeat(S, 0).repeat(S, 1)[:, :, None], e, np.nan)
    T = np.nanmedian(pad.reshape(4, Q, 5, Q, 3).transpose(0, 2, 1, 3, 4).reshape(20, Q, Q, 3), 0)
    X = np.arange(2560 + 2 * S * B) - S * B; X = np.where(X < 0, -1 - X, np.where(X >= 2560, 5119 - X, X)); Y = np.arange(1920)
    bar = T[Y[:, None] % Q, X[None] % Q]; whole = bar.copy(); whole[:, S * B:S * B + 2560] = e; near = (like > .75).repeat(S, 0).repeat(S, 1); n = 48
    for i in range(n):                                                         # the enlarger's border at the edge does not show
        a = 1 - (i + .5) / n
        for c in (i, 2559 - i): k = near[:, c]; whole[k, S * B + c] = a * bar[k, S * B + c] + (1 - a) * e[k, c]
    whole = whole.clip(0, 255).astype(np.uint8); return np.hstack([whole[:, :S * B], whole[:, -S * B:]]), whole[:, S * B:-S * B]

# ---- the whole job -------------------------------------------------------------------------------------------------
def list_jobs(g, menu=None, parts=("sprite", "ground", "full")):
    jobs = {}
    if "sprite" in parts:
        for path, flags in g.seqs:
            for f in range(1, 100):
                r = g.frame(path, flags, f)
                if r and r[1].any() and r[2] not in jobs: jobs[r[2]] = ("sprite", (path, flags, f))
    if "ground" in parts:
        for n, ids in g.map[0].items():
            for w in range(1 + any(896 <= t < 1024 for t in ids)):
                for f in range(1 + 4 * any(2304 <= t < 2432 for t in ids)): jobs.setdefault(g.ground_key(moving(ids, w, f)), ("ground", (n, w, f)))
    if "full" in parts:
        for n, k in g.full_pictures(): jobs.setdefault(k, ("full", (n,)))
    for n, a in (menu_pictures(menu) if menu else ()): jobs[fnv(a.tobytes())] = ("menu", (n,))
    return jobs
def find_ai(given):
    here = os.path.dirname(sys.executable) if getattr(sys, "frozen", False) else HERE; n = "realesrgan-ncnn-vulkan" + (".exe" if os.name == "nt" else "")
    if given: c = [given, os.path.join(given, n)]
    else: c = [os.path.join(here, "ai", n), os.path.join(here, n), shutil.which(n) or ""] + sorted(glob.glob(os.path.join(here, "ai", "**", n), recursive=True))
    for x in c:
        if x and os.path.isfile(x):
            if not os.path.isfile(os.path.join(os.path.dirname(x), "models", MODEL + ".bin")): raise Stop(f"The model {MODEL} is missing beside {x} (folder \"models\").")
            return x
    raise Stop("Real-ESRGAN was not found. Put the files of realesrgan-ncnn-vulkan in a folder \"ai\" beside this program, or use --ai.")
def clean_env():
    """Without the packaged program's own libraries: the graphics driver must load the system's."""
    e = dict(os.environ); old = e.pop("LD_LIBRARY_PATH_ORIG", None)
    if getattr(sys, "frozen", False) and os.name != "nt":
        e.pop("LD_LIBRARY_PATH", None)
        if old: e["LD_LIBRARY_PATH"] = old
    return e
def enlarge(ai, work, gpu):
    c = [ai, "-i", os.path.join(work, "in"), "-o", os.path.join(work, "out"), "-n", MODEL, "-s", str(S), "-f", "png"] + (["-g", str(gpu)] if gpu is not None else [])
    try: r = subprocess.run(c, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=os.path.dirname(ai) or None, env=clean_env(), **NO_WINDOW)
    except OSError as e: raise Stop(f"Real-ESRGAN could not be started: {e}")
    t = [l for l in r.stdout.decode("utf8", "replace").splitlines() if l.strip() and not re.fullmatch(r"\s*[\d.,]+%\s*", l)]
    if r.returncode or not os.listdir(os.path.join(work, "out")):
        raise Stop("The AI program (Real-ESRGAN) did not work on this PC. It needs a graphics card with Vulkan and a current driver.\n" + "\n".join(t[-6:]))
def build(name, base, mod, menu, jobs, a):
    """Everything for one art file. Returns its path."""
    to = os.path.join(os.path.abspath(a.out), name + ".pak"); os.makedirs(a.out, exist_ok=True)
    if set(jobs) <= pack_keys(to): print(f"{to} is already complete."); return to
    work = os.path.join(os.path.abspath(a.work), f"{name}-{RECIPE}"); done = os.path.join(work, "done")
    for d in ("in", "out"): shutil.rmtree(os.path.join(work, d), ignore_errors=True); os.makedirs(os.path.join(work, d))
    os.makedirs(done, exist_ok=True)
    need = sum({"sprite": 6e5, "ground": 2.4e6}.get(j[0], 1.4e7) for j in jobs.values()) + 1e9; free = shutil.disk_usage(work).free
    if free < need: raise Stop(f"Not enough free space for {name}: about {need / 1e9:.0f} GB are needed in {a.work}, {free / 1e9:.1f} GB are free.")
    todo = [(f"{k:016x}", *j) for k, j in jobs.items() if not os.path.exists(os.path.join(done, f"{k:016x}"))]
    print(f"{name}: {len(jobs)} pictures, {len(jobs) - len(todo)} already finished", flush=True); t0 = time.time(); bad = []; n = 0; spent = 0; weight = lambda js: sum(1.7 if j[1] == "ground" else 1 for j in js)
    if todo:
        ai = find_ai(a.ai)
        with Pool(a.processes, start, (base, mod, menu, work)) as pool:
            groups = [[j for j in todo if (j[1] == "ground") == g] for g in (False, True)]
            for group in groups:
                step = 24 if group and group[0][1] == "ground" else 200
                for i in range(0, len(group), step):
                    part = group[i:i + step]; pool.map(prepare, part, chunksize=2); enlarge(ai, work, a.gpu); bad += [e for e in pool.imap_unordered(finish, part) if e]; n += len(part); spent += weight(part)
                    left = (time.time() - t0) / spent * (weight(todo) - spent) / 60; print(f"  {n} of {len(todo)}" + (f", about {left + .5:.0f} min left" if n < len(todo) else ""), flush=True)
    for e in bad[:20]: print("  problem:", e)
    if bad: raise Stop(f"{len(bad)} pictures failed. Start the same command again; finished pictures are kept.")
    def entry(k):
        p = os.path.join(done, f"{k:016x}")
        with open(p, "rb") as f: w, h, fl = struct.unpack("<III", f.read(12))
        def get():
            with open(p, "rb") as f: return f.read()[12:]
        return w, h, fl, get
    keys = list(jobs) + [k for k in (fnv(b"sides", k) for k, j in jobs.items() if j[0] == "full") if os.path.exists(os.path.join(done, f"{k:016x}"))]
    size = write_pack(to, {k: entry(k) for k in keys}); shutil.rmtree(work, ignore_errors=True)
    try: os.rmdir(os.path.dirname(work))
    except OSError: pass
    print(f"Finished: {to}, {len(keys)} pictures, {size / 1e6:.0f} MB", flush=True); return to
def pack_keys(path):
    try:
        with open(path, "rb") as f:
            m, s, n = struct.unpack("<8sII", f.read(16)); b = f.read(32 * n)
            if m == MAGIC and s == S and len(b) == 32 * n: return {struct.unpack_from("<Q", b, 32 * i)[0] for i in range(n)}
    except (OSError, struct.error): pass
    return set()

# ---- where things are ----------------------------------------------------------------------------------------------
def child(d, name):
    try: return next((os.path.join(d, x) for x in os.listdir(d) if x.lower() == name), None)
    except OSError: return None
def is_game(d): return bool(d and os.path.isdir(d) and child(d, "dink.dat") and child(d, "map.dat"))
class Source:
    """The player's game: a Dink Smallwood HD folder, its "dink" folder, or what FreeDink Setup made."""
    def __init__(self, folder):
        folder = os.path.abspath(os.path.expanduser(folder)); self.base = self.zip = None; self.menu = None; self.mods = {}
        for d in (folder, child(folder, "freedink") or "", os.path.dirname(folder) if is_game(folder) else ""):
            if not d or not os.path.isdir(d): continue
            z = child(d, "freedink-assets.zip") or child(d, "freedink-assets.installed.zip"); n = child(d, "dink")
            if self.base is None and self.zip is None:
                if is_game(n): self.base = n
                elif z: self.zip = z
                elif is_game(d) and child(d, "dink.ini"): self.base = d
            for m in (child(d, "interface"), child(child(d, "hd") or "", "interface")):
                if m and not self.menu and os.path.isdir(m): self.menu = m
            q = child(d, "dmods")
            if q and os.path.isdir(q):
                for x in sorted(os.listdir(q)):
                    if is_game(os.path.join(q, x)): self.mods.setdefault(pak_name(x), os.path.join(q, x))
        if not (self.base or self.zip): raise Stop(f"No game was found in {folder}. Choose the folder where Dink Smallwood HD is installed, or the folder made by FreeDink PS5 Setup.")
    def unpacked(self, tmp):
        if self.base is None:
            to = os.path.join(tmp, "campaign")
            unzip(self.zip, to); self.base = to
        return self.base
def unzip(path, to):
    """Without the music and sounds, which are not needed here."""
    with zipfile.ZipFile(path) as z:
        if len(z.infolist()) > 20000 or sum(i.file_size for i in z.infolist()) > 4 << 30: raise Stop(f"{path} is too large.")
        for i in z.infolist():
            p = os.path.abspath(os.path.join(to, i.filename))
            if not (p + os.sep).startswith(os.path.abspath(to) + os.sep) or "\\" in i.filename: raise Stop(f"{path} is damaged.")
            if not re.search(r"(^|/)(sound|midi)/", i.filename, re.I): z.extract(i, to)
def pak_name(name):
    """The add-on's folder on the PS5, named as FreeDink itself names it when it installs one."""
    r = re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")[:64].rstrip("-")
    if not r: raise Stop(f"The add-on needs a folder name with letters or digits: {name}")
    if r in ("hdart", "pictures"): raise Stop(f"An add-on's folder cannot be called {r}; the game uses that name itself.")
    return r
def open_addon(path, tmp):
    """(name, folder) of an add-on: its folder, or the file it was downloaded as (.dmod, .zip)."""
    path = os.path.abspath(os.path.expanduser(path))
    if is_game(path): return pak_name(os.path.basename(path)), path
    if os.path.isdir(path):
        c = [os.path.join(path, x) for x in os.listdir(path) if is_game(os.path.join(path, x))]
        if len(c) == 1: return pak_name(os.path.basename(c[0])), c[0]
        raise Stop(f"{path} is not an add-on: dink.dat and map.dat are missing.")
    if not os.path.isfile(path): raise Stop(f"There is no add-on {path}.")
    import dmod_import as D
    to = tempfile.mkdtemp(dir=tmp)
    try:
        if zipfile.is_zipfile(path): unzip(path, to)
        else: D.unpack(Path(path), Path(to))
        root = D.game_root(Path(to)); files = D.files_for(root)
    except (ValueError, OSError, EOFError, zipfile.BadZipFile) as e: raise Stop(f"{path} could not be opened as an add-on: {e}")
    return pak_name(root.name if str(root) != to else D.title_for(files, Path(path).stem)), str(root)
def main(argv=None):
    p = argparse.ArgumentParser(prog="freedink-hd-art", description="Makes FreeDink PS5's enhanced graphics from your own game files.")
    p.add_argument("game", help="folder of Dink Smallwood HD, or the folder made by FreeDink PS5 Setup")
    p.add_argument("what", nargs="*", help="campaign, menus, names of add-ons in the game's dmods folder, or an add-on's folder or file; nothing: list what is there")
    p.add_argument("--out", default="hd", help="where the .pak files go (default: hd)"); p.add_argument("--work", help="unfinished work (default: hd-work beside --out)")
    p.add_argument("--ai", help="realesrgan-ncnn-vulkan, the program or its folder"); p.add_argument("--gpu", type=int, help="which graphics card, 0 is the first")
    p.add_argument("--processes", type=int, default=max(1, min(8, (os.cpu_count() or 2) - 1))); p.add_argument("--list", action="store_true", help="only count the pictures")
    p.add_argument("--version", action="version", version=VERSION); a = p.parse_args(argv); a.work = a.work or os.path.join(os.path.dirname(os.path.abspath(a.out)), "hd-work")
    src = Source(a.game)
    if not a.what: print("campaign\n" + ("menus\n" if src.menu else "") + "\n".join(src.mods)); return
    if not a.list: find_ai(a.ai)                                               # say so before the long part
    os.makedirs(a.work, exist_ok=True)
    for x in glob.glob(os.path.join(glob.escape(os.path.abspath(a.work)), "files-*")): shutil.rmtree(x, ignore_errors=True)      # from a stopped run
    with tempfile.TemporaryDirectory(prefix="files-", dir=a.work) as tmp: run(a, src, tmp)
    try: os.rmdir(a.work)
    except OSError: pass
def run(a, src, tmp):
    print("Reading the game...", flush=True); base = src.unpacked(tmp); mods = [(w, src.mods[w]) if w in src.mods else open_addon(w, tmp) for w in a.what if w not in ("campaign", "menus")]
    g = Game(base); campaign = list_jobs(g); plan = []
    if "campaign" in a.what: plan.append(("hdart", base, None, None, {k: j for k, j in campaign.items() if j[0] != "full"}, []))
    if "menus" in a.what:
        if not src.menu: print("The HD menu pictures are not in this folder: the menus stay as they are.")
        j = {k: v for k, v in campaign.items() if v[0] == "full"}; j.update(list_jobs(g, src.menu, ())); plan.append(("pictures", base, None, src.menu, j, []))
    for n, f in mods: m = Game(base, f); j = list_jobs(m); plan.append((n, base, f, None, {k: v for k, v in j.items() if k not in campaign}, m.problems))
    for n, b, f, m, j, prob in plan:
        c = {k: sum(v[0] == k for v in j.values()) for k in ("sprite", "ground", "full", "menu")}
        print(f"{n}: {c['sprite']} sprites, {c['ground']} screens of ground, {c['full']} full pictures, {c['menu']} menu pictures", flush=True)
        for x in dict.fromkeys(prob): print("  note:", x)
        if a.list: continue
        if j: build(n, b, f, m, j, a)
        else: print("  nothing of its own: the main game's file is enough")
def command(argv=None):
    try: main(argv); return 0
    except Stop as e: print(e, flush=True); return 1
    except KeyboardInterrupt: print("\nStopped. The same command goes on from here."); return 1
if __name__ == "__main__":
    freeze_support(); sys.exit(command())
