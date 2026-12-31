#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The README's banner: the name, the author and the FM-1 (img/fm1.png, by mockup.py), a little tilted, on the power-on's dots.

  python docs/punto/banner.py        writes docs/punto/img/banner.png. Needs Pillow."""
import math, pathlib
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
HERE = pathlib.Path(__file__).resolve().parent
W, H, S = 1600, 720, 2                           # drawn S times as big
INK, ACC, GRAY = (255, 255, 255), (0xF4, 0xB7, 0x1E), (156, 156, 156)
def font(size, weight):
    f = ImageFont.truetype(str(HERE.parent.parent / "assets/fonts/Rubik[wght].ttf"), size * S); f.set_variation_by_axes([weight]); return f
im = Image.new("RGB", (W * S, H * S)); d = ImageDraw.Draw(im)
def dot(x, y, r, c): d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=c)
CX, CY, st = 1165, 360, 40
for j in range(H // st + 2):                     # a wave of dots that comes out from behind the synth
    for i in range(W // st + 2):
        x, y = i * st + (st // 2 if j & 1 else 0), j * st
        r = 16 * min(1, max(0, 1 - (math.hypot((x - CX) / 1.3, y - CY) - 270) / 210))
        if x < 810: r *= min(1, max(0, (x - 640) / 170))      # (the words' side stays empty)
        if r > 1: dot(x, y, r, ACC if (i + 2 * j) % 5 else INK)
syn = Image.open(HERE / "img/fm1.png").convert("RGBA"); w = 900 * S
syn = syn.resize((w, round(w * syn.height / syn.width)), Image.LANCZOS).rotate(7, Image.BICUBIC, expand=True)
at = (CX * S - syn.width // 2, CY * S - syn.height // 2)
body = syn.getchannel("A").point(lambda v: 255 if v > 250 else 0)
sh = Image.new("L", im.size); sh.paste(body, (at[0], at[1] + 22 * S)); sh = sh.filter(ImageFilter.GaussianBlur(26 * S))
im.paste((0, 0, 0), (0, 0), sh.point(lambda v: v * 9 // 10)); im.paste(syn, at, syn)
d = ImageDraw.Draw(im); X, base, f = 76, 366, font(122, 600)
d.text((X * S, base * S), "PUNTO", font=f, fill=INK, anchor="ls"); x = X + d.textlength("PUNTO", font=f) / S
dot(x + 24, base - 43, 13.5, ACC); d.text(((x + 45) * S, base * S), "1", font=f, fill=INK, anchor="ls")
d.text(((X + 5) * S, (base + 62) * S), "by Kir", font=font(34, 500), fill=ACC, anchor="ls")
for k, t in enumerate(("Three loops of different lengths,", "and a drummer who follows them.")): d.text(((X + 5) * S, (base + 126 + 38 * k) * S), t, font=font(27, 400), fill=INK, anchor="ls")
d.text(((X + 5) * S, (base - 132) * S), "Firmware for the M-VAVE FM-1", font=font(24, 400), fill=GRAY, anchor="ls")
mask = Image.new("L", im.size); ImageDraw.Draw(mask).rounded_rectangle((0, 0, W * S - 1, H * S - 1), 28 * S, fill=255); im.putalpha(mask)
im.resize((W, H), Image.LANCZOS).save(HERE / "img/banner.png", optimize=True)
