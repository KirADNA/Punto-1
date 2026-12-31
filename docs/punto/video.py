#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""PUNTO-1's video: what video.mjs played on the firmware, drawn at 1920 x 1080 in the look of its screen.

  web/emu/build.sh; mkdir T; node docs/punto/video.mjs build/emu/melodee.wasm T; python docs/punto/video.py T OUT.mp4

Needs Pillow and ffmpeg. A frame number after OUT (or several) writes those as OUT.<n>.png instead."""
import functools, json, math, multiprocessing, pathlib, subprocess, sys
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
HERE = pathlib.Path(__file__).resolve().parent
W, H, SX, SY, SZ, RX, RW = 1920, 1080, 80, 110, 720, 890, 950
THEMES = [((0, 0, 0), (255, 255, 255), (0xF4, 0xB7, 0x1E)), ((0x0C, 0x02, 0x20), (0xC4, 0xFA, 0xFF), (0xFF, 0x3D, 0xBE)), ((0x14, 0x02, 0), (0xFF, 0xE8, 0xCC), (0xFF, 0x5A, 0)),
          ((0, 0x0A, 0x22), (0xD6, 0xF4, 0xFF), (0, 0xE8, 0xC6)), ((0, 0x12, 0x06), (0xB4, 0xF0, 0x3C), (0xFF, 0xFF, 0xF0)), ((0xFF, 0xFC, 0xF2), (0, 0, 0), (0xE0, 0x38, 0))]
# the synth, measured on a picture of the real one: a body 690 x 415, here DK times as big
DX, DY, DK, AA = 884, 334, 1.375, 3
BTN = ["OCT-", "OCT+", "FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC"]
WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26]
BLACK = dict(zip([1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25], [0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14]))
def mix(a, b, k): return tuple(round(x + (y - x) * k) for x, y in zip(a, b))
@functools.lru_cache(None)
def font(size, weight=500):
    f = ImageFont.truetype(str(HERE.parent.parent / "assets/fonts/Rubik[wght].ttf"), size)
    f.set_variation_by_axes([weight])
    return f
@functools.lru_cache(None)
def disc(r, c):                                  # a smooth disc, as a mask of its own
    n = math.ceil(r) * 2 + 2
    m = Image.new("L", (n * 4, n * 4)); ImageDraw.Draw(m).ellipse([(n / 2 - r) * 4, (n / 2 - r) * 4, (n / 2 + r) * 4, (n / 2 + r) * 4], fill=255)
    return Image.new("RGB", (n, n), c), m.resize((n, n), Image.LANCZOS)
def dot(im, x, y, r, c):
    d, m = disc(r, c); im.paste(d, (round(x - d.width / 2), round(y - d.height / 2)), m)
@functools.lru_cache(None)
def tile(w, h, r, fill, line, under):
    im = Image.new("RGB", (w * 3, h * 3), under); ImageDraw.Draw(im).rounded_rectangle([0, 0, w * 3 - 1, h * 3 - 1], r * 3, fill=fill, outline=line, width=6)
    return im.resize((w, h), Image.LANCZOS)
def wrap(text, f, w):
    lines = [""]
    for word in text.split():
        t = (lines[-1] + " " + word).strip()
        if f.getlength(t) <= w: lines[-1] = t
        else: lines.append(word)
    return lines
def ease(x): x = min(max(x, 0), 1); return x * x * (3 - 2 * x)
def u(v): return round(v * DK * AA)                # its measures, drawn AA times finer
def shape(size, box, r):
    m = Image.new("L", size); ImageDraw.Draw(m).rounded_rectangle([u(v) for v in box], u(r), fill=255)
    return m
def shade(size, box, top, bottom):               # a grey that goes from top to bottom of the box
    y0, y1 = u(box[1]), u(box[3])
    g = Image.linear_gradient("L").resize((size[0], max(1, y1 - y0))); full = Image.new("L", size, bottom)
    full.paste(g.point(lambda v: round(top + (bottom - top) * v / 255)), (0, y0))
    if y0 > 0: full.paste(top, (0, 0, size[0], y0))
    return full
def part(im, box, r, top, bottom, edge=0, sink=0, drop=0):
    """a moulded part: its shade, a lit upper edge, the shadow it drops, or the one it lies in"""
    size = im.size; m = shape(size, box, r)
    if drop: im.paste((0, 0, 0), (0, u(drop * .6)), shape(size, box, r).filter(ImageFilter.GaussianBlur(u(drop))).point(lambda v: v * 6 // 10))
    im.paste(Image.merge("RGB", [shade(size, box, top + c, bottom + c) for c in (0, 0, 2)]), (0, 0), m)
    if edge:                                     # light from above: what the shape has and itself a little lower has not
        lit = ImageChops.subtract(m, ImageChops.offset(m, 0, u(.9))); im.paste((edge,) * 3, (0, 0), lit.filter(ImageFilter.GaussianBlur(AA * .4)))
        low = ImageChops.subtract(m, ImageChops.offset(m, 0, -u(.9))); im.paste((8, 8, 10), (0, 0), low.point(lambda v: v * 7 // 10))
    if sink: im.paste((0, 0, 0), (0, 0), ImageChops.multiply(m, ImageChops.invert(ImageChops.offset(m, 0, u(sink))).filter(ImageFilter.GaussianBlur(u(sink)))))
def shrink(im): return im.resize((im.width // AA, im.height // AA), Image.LANCZOS)
def bx(b): return (199.5 if b == 0 else 253.5, 350.5, 20.5, 12.5) if b < 2 else (534 + (b - 2) % 6 * 43.4, 297 + (b - 2) // 6 * 44, 18, 18)   # middle, half sides
def kx(k): return (185 + WHITE.index(k) * 39.35, 501) if k in WHITE else (185 + (BLACK[k] + .5) * 39.35, 434)
KNOBS = [("MASTER", None, 190, 221), ("SELECT", "SELECT", 263, 221), ("PRESETS", "PRESETS", 190, 294), ("ALGORITHM", "ALGORITHM", 263, 294)] + [(f"KNOB{q + 1}", f"K{q + 1}", 525 + q * 78.3, 221) for q in range(4)]
PX, PY = 100, 120                                # the sheet's corner on that picture (the body begins at 135, 155)
def on(v, w): return DX + (v - 135) * DK if w else DY + (v - 155) * DK
@functools.lru_cache(None)
def body():                                      # all that never moves, with its shadow: rgb and how solid
    size = (u(765), u(505)); im = Image.new("RGB", size, (0, 0, 0)); o = lambda a, b, c, d: (a - PX, b - PY, c - PX, d - PY)
    case = o(135, 155, 825, 570)
    part(im, case, 38, 74, 46, edge=128)
    grain = Image.effect_noise((size[0] // 2, size[1] // 2), 26).resize(size); im = Image.blend(im, ImageChops.overlay(im, Image.merge("RGB", [grain] * 3)), .5)
    part(im, o(312, 187, 476, 350), 19, 13, 9, edge=62)                              # the screen's glass
    for b in ((172, 334, 281, 367, 8), (503, 270, 780, 367, 9), (157, 392, 803, 543, 15)): part(im, o(*b[:4]), b[4], 24, 32, sink=3)
    d = ImageDraw.Draw(im)
    for name, _, x, y in KNOBS:
        part(im, o(x - 19, y - 19, x + 19, y + 19), 19, 20, 40, sink=2)
        d.text((u(x - PX), u(y - 32 - PY)), name, font=font(u(9.5), 500), fill=(205, 205, 208), anchor="mm")
    solid = shape(size, case, 38); shadow = ImageChops.offset(solid, 0, u(9)).filter(ImageFilter.GaussianBlur(u(10))).point(lambda v: v * 6 // 10)
    rgb = Image.composite(im, Image.new("RGB", size, (0, 0, 0)), solid)
    return shrink(rgb), shrink(ImageChops.lighter(solid, shadow))
def sprite(w, h, paint):                         # a small part on its own, then cut out by its mask
    size = (u(w), u(h)); im = Image.new("RGB", size, (26, 26, 28)); m = paint(im)
    return shrink(im), shrink(m)
@functools.lru_cache(None)
def knob(angle, hot):
    def paint(im):
        c = 20; part(im, (c - 15, c - 15, c + 15, c + 15), 15, 66, 22, drop=2)
        d = ImageDraw.Draw(im)
        for i in range(36):                      # the grip
            a = math.radians(angle + i * 10); g = round(46 - 34 * math.cos(a))
            d.line([u(c + math.sin(a) * 12.2), u(c - math.cos(a) * 12.2), u(c + math.sin(a) * 14.8), u(c - math.cos(a) * 14.8)], fill=(max(g, 12) if math.cos(a) < 0 else 96 - i % 2 * 8,) * 3 if math.cos(a) > .2 else (30, 30, 32), width=u(.9))
        part(im, (c - 12, c - 12, c + 12, c + 12), 12, 78, 40, edge=130)
        part(im, (c - 9.5, c - 9.5, c + 9.5, c + 9.5), 9.5, 44, 62)
        a = math.radians(angle); d = ImageDraw.Draw(im)
        d.line([u(c + math.sin(a) * 5), u(c - math.cos(a) * 5), u(c + math.sin(a) * 11.6), u(c - math.cos(a) * 11.6)], fill=hot or (238, 238, 240), width=u(2.2))
        if hot: d.ellipse([u(c - 17.4), u(c - 17.4), u(c + 17.4), u(c + 17.4)], outline=hot, width=u(1.3))
        return shape(im.size, (c - 18, c - 18, c + 18, c + 18), 18)
    return sprite(40, 40, paint)
@functools.lru_cache(None)
def button(name, w, h, held, lit):
    def paint(im):
        x, y = w + 3, h + 3; p = .8 if held else 0; box = (x - w + p, y - h + p, x + w - p, y + h - p)
        part(im, box, 5, 30 if held else 52, 24 if held else 33, edge=0 if held else 92, drop=0 if held else 1.6)
        if lit:                                  # lit from inside: brighter in the middle
            m = shape(im.size, (box[0] + 1.6, box[1] + 1.6, box[2] - 1.6, box[3] - 1.6), 4)
            im.paste(lit, (0, 0), m.point(lambda v: v * 78 // 100)); im.paste(mix(lit, (255, 255, 255), .35), (0, 0), ImageChops.multiply(m, m.filter(ImageFilter.GaussianBlur(u(5)))).point(lambda v: v * 45 // 100))
        ImageDraw.Draw(im).text((u(x), u(y)), name.replace("-", "\u2212"), font=font(u(9.6), 600), fill=(16, 14, 12) if lit else (240, 240, 242), anchor="mm")
        return shape(im.size, (x - w - 1.4, y - h - 1.4, x + w + 1.4, y + h + 1.4), 6)
    return sprite(2 * w + 6, 2 * h + 6, paint)
@functools.lru_cache(None)
def key(lit, held):
    def paint(im):
        x, y = 20, 35; p = 1 if held else 0
        part(im, (x - 17, y - 32.5, x + 17, y + 32.5), 17, 10, 16)
        part(im, (x - 14.5 + p, y - 30 + p, x + 14.5 - p, y + 30 - p), 14.5, 28 if held else 50, 22 if held else 30, edge=0 if held else 96)
        slot = shape(im.size, (x - 2.2, y - 17, x + 2.2, y + 17), 2.2)
        c = held or ((250, 250, 246) if lit else (96, 96, 100))
        if held or lit: im.paste(c, (0, 0), ImageChops.multiply(slot.filter(ImageFilter.GaussianBlur(u(5 if held else 2.5))).point(lambda v: min(255, v * (3 if held else 1))), shape(im.size, (x - 14, y - 29.5, x + 14, y + 29.5), 14)))
        im.paste(mix(c, (255, 255, 255), .55) if held else c, (0, 0), slot)
        return shape(im.size, (x - 17, y - 32.5, x + 17, y + 32.5), 17)
    return sprite(40, 70, paint)
@functools.lru_cache(None)
def glow(w, h, c, k):                            # light that falls around
    im = Image.new("L", (w + 80, h + 80)); ImageDraw.Draw(im).rounded_rectangle([40, 40, 40 + w, 40 + h], 12, fill=255)
    return Image.new("RGB", im.size, c), im.filter(ImageFilter.GaussianBlur(13)).point(lambda v: round(v * k))
def put(im, sp, x, y): im.paste(sp[0], (round(on(x, 1) - sp[0].width / 2), round(on(y, 0) - sp[0].height / 2)), sp[1])
def synth(im, now, before, scr, acc):
    b = body(); im.paste(b[0], (round(DX - (135 - PX) * DK), round(DY - (155 - PY) * DK)), b[1])
    n = round(119 * DK); im.paste(scr.resize((n, n), Image.LANCZOS), (round(on(394.5, 1) - n / 2), round(on(269, 0) - n / 2)))
    for name, e, x, y in KNOBS:
        v = now["turned"].get(e, 0) if e else 0
        put(im, knob(40 if not e else v * 18 % 360, acc if e and v != before.get(e, 0) else None), x, y)
    for i, name in enumerate(BTN):
        x, y, w, h = bx(i); held, lit = now["btns"] >> i & 1, now["lbtns"] >> i & 1
        c = mix(acc, (255, 255, 255), .5) if held else acc if lit else None
        if c: put(im, glow(round(w * 2 * DK), round(h * 2 * DK), acc, .55 if held else .3), x, y)
        put(im, button(name, w, h, held, c), x, y)
    for k in range(27):
        x, y = kx(k); held = now["keys"] >> k & 1
        if held: put(im, glow(round(29 * DK), round(60 * DK), acc, .6), x, y)
        put(im, key(now["lkeys"] >> k & 1, acc if held else None), x, y)
def name(im, k, bg, ink, acc, under, y=500):     # PUNTO . 1, its dot in the middle of the wall that opens
    d = ImageDraw.Draw(im); w = font(210, 600); a, b = w.getlength("PUNTO"), w.getlength("1"); x = W / 2 - (a + b + 110) / 2
    d.text((x, y), "PUNTO", font=w, fill=mix(bg, ink, k), anchor="lm"); dot(im, x + a + 55, y + 7, 22, mix(bg, acc, k)); d.text((x + a + 110, y), "1", font=w, fill=mix(bg, ink, k), anchor="lm")
    d.text((W / 2, y + 190), under[0], font=font(48), fill=mix(bg, ink, .7 * under[1]), anchor="mm")
    return x + a + 55, y + 7
def intro(ms):                                   # the firmware's own power-on (punto_intro), as wide as the film
    bg, ink, acc = THEMES[0]; im = Image.new("RGB", (W, H), bg); q = min(ms / 2200, 1)
    ox, oy = name(im, 1, bg, ink, acc, ("by Kir", 1)); st = 80
    for j in range(H // st + 2):
        for i in range(W // st + 2):
            x, y = i * st + (st // 2 if j & 1 else 0), j * st - 20
            v = math.hypot(x - ox, y - oy) / 1420 * 1024 + 1075 - q * 2150
            if v > 0: dot(im, x, y, round(min(v, 640) / 640 * 62 * 2) / 2, ink if (i + j * 2) % 5 else acc)
    return im
def frame(n):
    L, t = LOG["log"], n / LOG["fps"]
    if t < LOG["caps"][1]["at"] / 1000 - .35: return intro(t * 1000)
    now = L[n]; bg, ink, acc = THEMES[now["theme"]]
    im = Image.new("RGB", (W, H), bg); d = ImageDraw.Draw(im)
    with open(DIR / "screens.rgb", "rb") as f: f.seek(n * 172800); scr = Image.frombytes("RGB", (240, 240), f.read(172800))
    caps = LOG["caps"]; i = max(k for k, c in enumerate(caps) if c["at"] <= t * 1000)
    cap, since = caps[i], t - caps[i]["at"] / 1000
    first, last = caps[1]["at"] / 1000, caps[-1]["at"] / 1000
    if t >= last or t < first - .35:             # the name alone: the firmware's own power-on, and at the end
        if t < first:
            return Image.blend(intro(t * 1000), im, ease((t - first + .35) / .35))
        name(im, ease((t - last) / .5), bg, ink, acc, ("by Kir", ease((t - last - .5) / .5)))
        return im
    im.paste(tile(SZ + 28, SZ + 28, 26, bg, mix(bg, ink, .3), bg), (SX - 14, SY - 14)); im.paste(scr.resize((SZ, SZ), Image.NEAREST), (SX, SY))
    k, up = ease(since / .3), round(14 * (1 - ease(since / .3)))
    d.text((RX, 96 + up), cap["title"], font=font(72, 600), fill=mix(bg, ink, k), anchor="lt")
    for j, line in enumerate(wrap(cap["text"], font(34, 400), RW)): d.text((RX, 196 + up + 46 * j), line, font=font(34, 400), fill=mix(bg, ink, .75 * k), anchor="lt")
    synth(im, now, L[max(0, n - 9)]["turned"], scr, acc)
    # the way to the Punto: full when it comes; after it, all of them at once
    N, (one, two) = 72, [p / 1000 for p in LOG["puntos"]]
    start, end = (first, one) if t < one else (one, two) if t < two else (two, 2 * two - one)
    full = min(max((t - start) / (end - start), 0), 1) * N; burst = max(0, 1 - (t - start) / .7) if t >= one else 0
    for q in range(N):
        lit = max(ease((full - q) * 1.5), ease(burst * 2)); r = 3 + 8 * lit + 6 * burst
        dot(im, 91 + q * 24.45, 966 if q % 2 == 0 else 994, round(r * 2) / 2, mix(mix(bg, ink, .35), acc, round(lit * 8) / 8))
    k = ease((t - first) / .35)
    return im if k >= 1 else Image.blend(Image.new("RGB", (W, H), (0, 0, 0)), im, k)
def raw(n): return frame(n).tobytes()
DIR = pathlib.Path(sys.argv[1]); LOG = json.loads((DIR / "log.json").read_text())
if __name__ == "__main__":
    if len(sys.argv) > 3:
        for n in map(int, sys.argv[3:]): frame(n).save(f"{sys.argv[2]}.{n}.png")
        sys.exit()
    ff = subprocess.Popen(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(LOG["fps"]), "-i", "-",
                           "-f", "f32le", "-ar", "44100", "-ac", "2", "-i", str(DIR / "audio.f32"), "-af", f"volume=11dB,alimiter=limit=0.89:level=disabled,afade=t=out:st={LOG['seconds'] - 1.2:.2f}:d=1.2",
                           "-c:v", "libx264", "-crf", "17", "-preset", "medium", "-pix_fmt", "yuv420p", "-vf", "scale=out_color_matrix=bt709", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
                           "-c:a", "aac", "-b:a", "256k", "-metadata", "title=PUNTO-1", "-movflags", "+faststart", "-shortest", sys.argv[2]], stdin=subprocess.PIPE)
    with multiprocessing.Pool(6) as pool:
        for b in pool.imap(raw, range(len(LOG["log"])), chunksize=4): ff.stdin.write(b)
    ff.stdin.close(); sys.exit(ff.wait())
