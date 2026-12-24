#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""PUNTO-1's video: what video.mjs played on the firmware, drawn at 1920 x 1080 in the look of its screen.

  web/emu/build.sh; mkdir T; node docs/punto/video.mjs build/emu/melodee.wasm T; python docs/punto/video.py T OUT.mp4

Needs Pillow and ffmpeg. A frame number after OUT (or several) writes those as OUT.<n>.png instead."""
import functools, json, math, multiprocessing, pathlib, subprocess, sys
from PIL import Image, ImageDraw, ImageFont
HERE = pathlib.Path(__file__).resolve().parent
W, H, SX, SY, SZ, RX, RW = 1920, 1080, 80, 110, 720, 890, 950
THEMES = [((0, 0, 0), (255, 255, 255), (0xF4, 0xB7, 0x1E)), ((0x0C, 0x02, 0x20), (0xC4, 0xFA, 0xFF), (0xFF, 0x3D, 0xBE)), ((0x14, 0x02, 0), (0xFF, 0xE8, 0xCC), (0xFF, 0x5A, 0)),
          ((0, 0x0A, 0x22), (0xD6, 0xF4, 0xFF), (0, 0xE8, 0xC6)), ((0, 0x12, 0x06), (0xB4, 0xF0, 0x3C), (0xFF, 0xFF, 0xF0)), ((0xFF, 0xFC, 0xF2), (0, 0, 0), (0xE0, 0x38, 0))]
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
def knob(im, d, x, y, r, name, angle, hot, bg, ink, acc):
    d.text((x, y - r - 20), name, font=font(17, 600), fill=acc if hot else mix(bg, ink, .62), anchor="mm")
    dot(im, x, y, r, acc if hot else mix(bg, ink, .4)); dot(im, x, y, r - 3, mix(bg, ink, .13))
    a = math.radians(angle)
    d.line([x + math.sin(a) * r * .45, y - math.cos(a) * r * .45, x + math.sin(a) * r * .82, y - math.cos(a) * r * .82], fill=acc if hot else ink, width=5)
def frame(n):
    L, t = LOG["log"], n / LOG["fps"]
    now = L[n]; bg, ink, acc = THEMES[now["theme"]]
    im = Image.new("RGB", (W, H), bg); d = ImageDraw.Draw(im)
    with open(DIR / "screens.rgb", "rb") as f: f.seek(n * 172800); scr = Image.frombytes("RGB", (240, 240), f.read(172800))
    caps = LOG["caps"]; i = max(k for k, c in enumerate(caps) if c["at"] <= t * 1000)
    cap, since = caps[i], t - caps[i]["at"] / 1000
    first, last = caps[1]["at"] / 1000, caps[-1]["at"] / 1000
    if t >= last or t < first - .35:             # the name alone: the firmware's own power-on, and at the end
        if t < first:
            im.paste(scr.resize((960, 960), Image.NEAREST), (480, 60))
            return im
        k = ease((t - last) / .5); w = font(170, 600)
        a, b = w.getlength("PUNTO"), w.getlength("1"); x = W / 2 - (a + b + 90) / 2
        d.text((x, 500), "PUNTO", font=w, fill=mix(bg, ink, k), anchor="lm"); dot(im, x + a + 45, 506, 18, mix(bg, acc, k)); d.text((x + a + 90, 500), "1", font=w, fill=mix(bg, ink, k), anchor="lm")
        k = ease((t - last - .5) / .5); d.text((W / 2, 660), "by Kir", font=font(46), fill=mix(bg, ink, .7 * k), anchor="mm")
        return im
    im.paste(tile(SZ + 28, SZ + 28, 26, bg, mix(bg, ink, .3), bg), (SX - 14, SY - 14)); im.paste(scr.resize((SZ, SZ), Image.NEAREST), (SX, SY))
    k, up = ease(since / .3), round(14 * (1 - ease(since / .3)))
    d.text((RX, 96 + up), cap["title"], font=font(72, 600), fill=mix(bg, ink, k), anchor="lt")
    for j, line in enumerate(wrap(cap["text"], font(34, 400), RW)): d.text((RX, 196 + up + 46 * j), line, font=font(34, 400), fill=mix(bg, ink, .75 * k), anchor="lt")
    # the synth
    top = 372; box = mix(bg, ink, .07)
    im.paste(tile(RW, 474, 24, box, mix(bg, ink, .22), bg), (RX, top))
    names = [("MASTER", None, 80, 78), ("SELECT", "SELECT", 200, 78), ("PRESETS", "PRESETS", 80, 180), ("ALGORITHM", "ALGORITHM", 200, 180)] + [(f"KNOB {q + 1}", f"K{q + 1}", 440 + q * 135, 78) for q in range(4)]
    before = L[max(0, n - 9)]["turned"]
    for name, e, x, y in names:
        v = now["turned"].get(e, 0) if e else 0
        knob(im, d, RX + x, top + y, 27, name, 45 if not e else v * 18, e is not None and v != before.get(e, 0), box, ink, acc)
    for b, name in enumerate(BTN):
        if b < 2: x, y, w = 326 - 24, 132 + b * 54, 72
        else: x, y, w = 398 + (b - 2) % 6 * 88, 132 + (b - 2) // 6 * 54, 78
        held, lit = now["btns"] >> b & 1, now["lbtns"] >> b & 1
        fill = ink if held else acc if lit else mix(bg, ink, .16)
        im.paste(tile(w, 44, 10, fill, fill, box), (RX + x, top + y))
        d.text((RX + x + w / 2, top + y + 22), name, font=font(17, 600), fill=bg if held or lit else mix(bg, ink, .85), anchor="mm")
    p = (RW - 40) / 16
    for q, key in enumerate(WHITE):
        held, lit = now["keys"] >> key & 1, now["lkeys"] >> key & 1
        c = acc if held else mix(bg, ink, .8 if lit else .5)
        im.paste(tile(round(p) - 8, 112, 10, c, c, box), (round(RX + 24 + q * p), top + 342))
    for key, after in BLACK.items():
        held, lit = now["keys"] >> key & 1, now["lkeys"] >> key & 1
        c = acc if held else mix(bg, ink, .55 if lit else .3)
        im.paste(tile(round(p) - 12, 72, 10, c, c, box), (round(RX + 26 + (after + .5) * p), top + 258))
    # the way to the Punto: full when it comes; after it, all of them at once
    N, end = 72, LOG["punto"] / 1000
    full = min(max((t - first) / (end - first), 0), 1) * N
    for q in range(N):
        on = ease((full - q) * 1.5); r = 3 + 8 * on + (5 * max(0, 1 - (t - end) / .6) if t >= end else 0)
        dot(im, 91 + q * 24.45, 950 if q % 2 == 0 else 978, round(r * 2) / 2, mix(mix(bg, ink, .35), acc, round(on * 8) / 8))
    k = ease((t - first + .35) / .35)
    return im if k >= 1 else Image.blend(Image.new("RGB", (W, H), (0, 0, 0)), im, k)
def raw(n): return frame(n).tobytes()
DIR = pathlib.Path(sys.argv[1]); LOG = json.loads((DIR / "log.json").read_text())
if __name__ == "__main__":
    if len(sys.argv) > 3:
        for n in map(int, sys.argv[3:]): frame(n).save(f"{sys.argv[2]}.{n}.png")
        sys.exit()
    ff = subprocess.Popen(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(LOG["fps"]), "-i", "-",
                           "-f", "f32le", "-ar", "44100", "-ac", "2", "-i", str(DIR / "audio.f32"), "-af", f"volume=5dB,alimiter=limit=0.89:level=disabled,afade=t=out:st={LOG['seconds'] - 1.2:.2f}:d=1.2",
                           "-c:v", "libx264", "-crf", "17", "-preset", "medium", "-pix_fmt", "yuv420p", "-vf", "scale=out_color_matrix=bt709", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
                           "-c:a", "aac", "-b:a", "256k", "-metadata", "title=PUNTO-1", "-movflags", "+faststart", "-shortest", sys.argv[2]], stdin=subprocess.PIPE)
    with multiprocessing.Pool(6) as pool:
        for b in pool.imap(raw, range(len(LOG["log"])), chunksize=4): ff.stdin.write(b)
    ff.stdin.close(); sys.exit(ff.wait())
