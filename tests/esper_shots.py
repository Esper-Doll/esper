#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# ESPER test bench: the screens tests/esper_test.c wrote (SHOTS=dir, PPM) as PNGs, 2x, plus one contact sheet.
#   tests/esper_shots.py build/esper_shots
import sys
from pathlib import Path
from PIL import Image

d = Path(sys.argv[1])
ims = []
for p in sorted(d.glob("*.ppm")):
    im = Image.open(p).resize((480, 480), Image.NEAREST)
    im.save(p.with_suffix(".png"))
    ims.append(im)
if ims:
    sheet = Image.new("RGB", (480 * min(4, len(ims)), 480 * ((len(ims) + 3) // 4)))
    for i, im in enumerate(ims):
        sheet.paste(im, ((i % 4) * 480, (i // 4) * 480))
    sheet.save(d / "sheet.png")
print(f"{len(ims)} screens -> {d}")
