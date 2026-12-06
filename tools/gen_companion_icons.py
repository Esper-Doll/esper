#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# ESPER companion: its app icons (web/esper/icons): the {8/2} star of ESPER's HOME ring in the ESPER theme's red on
# black, drawn on a 32-pixel grid and scaled up whole (pixels, as on the keyboard). No dependencies.
#   python3 tools/gen_companion_icons.py
import math, os, struct, zlib

BG, FR, TX, DIM = (0, 0, 0), (255, 32, 32), (255, 228, 228), (79, 10, 10)


def grid(n, r):
    g = [[BG] * n for _ in range(n)]
    c = (n - 1) / 2

    def line(x0, y0, x1, y1, col):
        k = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
        for i in range(k + 1):
            x, y = round(x0 + (x1 - x0) * i / k), round(y0 + (y1 - y0) * i / k)
            if 0 <= x < n and 0 <= y < n:
                g[y][x] = col
    for a in range(48):                                   # a dotted ring, dim
        if a % 2:
            t = a * 2 * math.pi / 48
            x, y = round(c + (r + 3) * math.cos(t)), round(c + (r + 3) * math.sin(t))
            g[y][x] = DIM
    for a0 in (0, math.pi / 4):                           # two squares: the {8/2} star
        p = [(c + r * math.cos(a0 + i * math.pi / 2), c + r * math.sin(a0 + i * math.pi / 2)) for i in range(4)]
        for i in range(4):
            line(*p[i], *p[(i + 1) % 4], FR)
    for dx in (0, 1):
        for dy in (0, 1):
            g[int(c) + dy][int(c) + dx] = TX
    return g


def png(path, g, scale):
    n = len(g) * scale
    rows = b"".join(b"\0" + bytes(v for x in range(n) for v in g[y // scale][x // scale]) for y in range(n))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


out = os.path.join(os.path.dirname(__file__), "..", "web", "esper", "icons")
os.makedirs(out, exist_ok=True)
png(os.path.join(out, "icon-192.png"), grid(32, 11), 6)
png(os.path.join(out, "icon-512.png"), grid(32, 11), 16)
png(os.path.join(out, "icon-maskable-512.png"), grid(32, 8), 16)   # (smaller: inside the mask's safe circle)
print("icons:", sorted(os.listdir(out)))
