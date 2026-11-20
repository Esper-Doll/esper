#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# ESPER test bench: the screens tests/esper_test.c wrote (SHOTS=dir, PPM) as PNGs, 2x, plus one contact sheet.
#   tests/esper_shots.py build/esper_shots
import sys
from pathlib import Path
from PIL import Image, ImageDraw

d = Path(sys.argv[1])
ims = []
def with_pads(im, pads):                     # the screen, and the 16 pads under it (0..7 the top row)
    out = Image.new("RGB", (480, 480 + 132), (24, 24, 24))
    out.paste(im, (0, 0))
    dr = ImageDraw.Draw(out)
    for i, c in enumerate(pads):
        x, y = 8 + (i % 8) * 59, 488 + (i // 8) * 62
        rgb = tuple(min(255, int(int(c[k:k + 2], 16) * 1.0)) for k in (0, 2, 4))
        dr.rounded_rectangle((x, y, x + 52, y + 54), 6, fill=rgb, outline=(70, 70, 70))
    return out

for p in sorted(d.glob("*.ppm")):
    im = Image.open(p).resize((480, 480), Image.NEAREST)
    pf = p.with_suffix(".pads")
    if pf.exists():
        im = with_pads(im, pf.read_text().split())
    im.save(p.with_suffix(".png"))
    ims.append(im)
if ims:
    h = max(im.height for im in ims)
    sheet = Image.new("RGB", (480 * min(4, len(ims)), h * ((len(ims) + 3) // 4)))
    for i, im in enumerate(ims):
        sheet.paste(im, ((i % 4) * 480, (i // 4) * h))
    sheet.save(d / "sheet.png")
print(f"{len(ims)} screens -> {d}")
