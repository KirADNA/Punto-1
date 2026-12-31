#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The FM-1 with PUNTO-1 on it: the video's drawing of the synth, with the firmware's own screen and lights at the Punto.

  web/emu/build.sh; mkdir T; node docs/punto/schermate.mjs build/emu/melodee.wasm T; python docs/punto/mockup.py T OUT.png

Needs Pillow."""
import sys
from PIL import Image
import video as v                                # (it reads T/log.json)
v.DK, M = 2, 40                                  # twice the picture it was measured on; the room around it, for its shadow
W, H = 690 * v.DK + 2 * M, 415 * v.DK + 2 * M
v.DX = v.DY = M
now = v.LOG["log"][0]
im = Image.new("RGB", (W, H)); v.synth(im, now, now["turned"], Image.open(v.DIR / "punto.ppm").convert("RGB"), v.THEMES[0][2])
alpha = Image.new("L", (W, H)); alpha.paste(v.body()[1], (round(M - (135 - v.PX) * v.DK), round(M - (155 - v.PY) * v.DK)))
im.putalpha(alpha); im.save(sys.argv[2], optimize=True)
