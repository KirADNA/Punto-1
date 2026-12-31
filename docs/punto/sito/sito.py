#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""PUNTO-1's site: one page, English, and its Italian twin in it/. The manual in it is docs/punto/manual.md and manuale.md
themselves, the synth at the top is the firmware (web/emu) on the video's drawing of the FM-1.

  web/emu/build.sh; mkdir T; node docs/punto/schermate.mjs build/emu/melodee.wasm T; python docs/punto/sito/sito.py T VIDEO.mp4

writes build/site. Needs Pillow, fontTools and ffmpeg."""
import html, json, pathlib, re, shutil, subprocess, sys
HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import video as v                                # (it reads T/log.json)
from manuale import inline
from PIL import Image
ROOT, DOC = HERE.parents[2], HERE.parent
OUT, REPO, SITE = ROOT / "build/site", "https://github.com/KirADNA/Punto-1", "https://kiradna.github.io/Punto-1/"

def parts():
    """the synth: at rest, all lit, all held, one knob; and where everything is, in % of the picture"""
    v.DK, m = 2, 40; w, h = 690 * v.DK + 2 * m, 415 * v.DK + 2 * m; v.DX = v.DY = m; acc = v.THEMES[0][2]
    b, at = v.body(), (round(m - (135 - v.PX) * v.DK), round(m - (155 - v.PY) * v.DK))
    alpha = Image.new("L", (w, h)); alpha.paste(b[1], at)
    for name, lit, held in (("synth", 0, 0), ("lit", 1, 0), ("held", 1, 1)):
        im = Image.new("RGB", (w, h)); im.paste(b[0], at, b[1])
        for i, n in enumerate(v.BTN):
            x, y, bw, bh = v.bx(i); v.put(im, v.button(n, bw, bh, held, v.mix(acc, (255, 255, 255), .5) if held else acc if lit else None), x, y)
        for k in range(27): v.put(im, v.key(lit, acc if held else None), *v.kx(k))
        if name == "synth": im.putalpha(alpha)
        im.save(OUT / f"{name}.webp", quality=88, method=6)
    rgb, a = v.knob(0, None); rgb = rgb.copy(); rgb.putalpha(a); rgb.save(OUT / "knob.webp", quality=90, method=6)
    def box(x, y, bw, bh): return [round(c, 3) for c in ((v.on(x - bw, 1)) / w * 100, v.on(y - bh, 0) / h * 100, 2 * bw * v.DK / w * 100, 2 * bh * v.DK / h * 100)]
    enc = {"SELECT": 0, "ALGORITHM": 1, "KNOB1": 2, "KNOB2": 3, "KNOB3": 4, "KNOB4": 5, "PRESETS": 6, "MASTER": -1}
    return {"keys": [box(*v.kx(k), 17, 32.5) for k in range(27)], "btns": [[n, *box(v.bx(i)[0], v.bx(i)[1], v.bx(i)[2] + 1.4, v.bx(i)[3] + 1.4)] for i, n in enumerate(v.BTN)],
            "knobs": [[n, enc[n], *box(x, y, 20, 20)] for n, _, x, y in v.KNOBS], "screen": box(394.5, 269, 59.5, 59.5)}

def slug(s): return re.sub(r"[^a-z0-9]+", "-", s.lower()).strip("-")
def cards(rows, pics):                           # SOUND: a card for each engine, its scene and its four knobs
    out = []
    for r, (_, p) in zip(rows[2:], pics):
        knobs = "".join(f'<li><small>KNOB {i + 1}</small>{re.sub(r"</strong> ?", "</strong><span>", c, count=1)}</span></li>' for i, c in enumerate(r[1:]))
        out.append(f'<div class="engine"><img src="@/{p}" alt="" width="240" height="240" loading="lazy"><h4>{r[0]}</h4><ul>{knobs}</ul></div>')
    return "".join(out)
def convert(md):
    """[(title, html)] a chapter"""
    chapters, pics = [], []
    for block in re.split(r"\n\s*\n", md.strip()):
        lines = block.split("\n")
        if block.startswith("# ") or "{.sotto}" in block or "{.copertina}" in block: continue
        if m := re.match(r"(##+) (.+)", block):
            text = m[2].removesuffix(" {.pagina}")
            if len(m[1]) == 2: chapters.append([text, ""]); continue
            put = f"<h3>{inline(text)}</h3>"
        elif block.startswith("!["):
            pics = re.findall(r"!\[(.*?)\]\((.+?)\)", block)
            if len(pics) == 4 and "sound-" in block: continue
            put = '<div class="pics">' + "".join(f'<figure><img src="@/{p}" alt="{html.escape(c)}" width="240" height="240" loading="lazy"><figcaption>{inline(c)}</figcaption></figure>' for c, p in pics) + "</div>"
        elif block.startswith("|"):
            rows = [[inline(c.strip()) for c in l.strip().strip("|").split("|")] for l in lines]
            if len(rows[0]) == 5: put = cards(rows, pics)
            else: put = '<div class="table"><table><thead><tr>' + "".join(f"<th>{c}</th>" for c in rows[0]) + "</tr></thead><tbody>" + "".join("<tr>" + "".join(f"<td>{c}</td>" for c in r) + "</tr>" for r in rows[2:]) + "</tbody></table></div>"
        elif re.match(r"- |\d+\. ", block):
            tag = "ul" if block[0] == "-" else "ol"
            put = f"<{tag}>" + "".join(f"<li>{inline(re.sub(r'^(- |[0-9]+[.] )', '', l))}</li>" for l in lines) + f"</{tag}>"
        elif block.startswith(">"): put = "<blockquote>" + inline(" ".join(l.lstrip("> ") for l in lines)) + "</blockquote>"
        else: put = f"<p>{inline(' '.join(lines))}</p>"
        chapters[-1][1] += put
    return chapters

def page(lang, where):
    t = json.loads((HERE / "testi.json").read_text())[lang]
    ch = convert((DOC / ("manual.md" if lang == "en" else "manuale.md")).read_text())
    by = dict((slug(a), b) for a, b in ch); special = t["special"]                  # what it is, installing, changelog, credits: elsewhere in the page
    manual = [(a, b) for a, b in ch if slug(a) not in special.values()]
    index = "".join(f'<a href="#{slug(a)}"><b>{i + 1:02d}</b>{inline(a)}</a>' for i, (a, _) in enumerate(manual))
    body = "".join(f'<section class="chapter" id="{slug(a)}"><h2><b>{i + 1:02d}</b>{inline(a)}</h2>{b}</section>' for i, (a, b) in enumerate(manual))
    log = re.split(r"(?=<h3>)", by[special["changelog"]]); log = log[1] + f'<details><summary>{t["older"]}</summary>{"".join(log[2:])}</details>'
    install = re.sub(r"<strong>(PUNTO-1-v[\d.]+\.fwsc)</strong>", rf'<a href="{REPO}/releases/latest">\1</a>', by[special["install"]])
    faq = "".join(f"<details><summary>{q}</summary><p>{a}</p></details>" for q, a in t["faq"])
    fill = {**{k: x for k, x in t.items() if isinstance(x, str)}, "lang": lang, "index": index, "manual": body, "install_text": install, "changelog_text": log, "about": by[special["about"]].split("<h3>")[0],
            "credits_text": re.sub(r"(?<!/)github\.com/[\w./-]*\w", r'<a href="https://\g<0>">\g<0></a>', by[special["credits"]]), "faq_text": faq, "say": html.escape(json.dumps(t["say"])), "place": html.escape(json.dumps(PLACE)), "repo": REPO, "site": SITE}
    text = (HERE / "pagina.html").read_text()
    text = re.sub(r"\{\{(\w+)\}\}", lambda m: fill[m[1]], text).replace("@/", where)
    if left := re.findall(r"\{\{\w+\}\}", text): sys.exit(f"sito: {left}")
    return text

if __name__ == "__main__":
    shutil.rmtree(OUT, ignore_errors=True); (OUT / "it").mkdir(parents=True)
    PLACE = parts()
    for f in ("pagina.css", "pagina.js"): shutil.copy(HERE / f, OUT)
    for f in ("melodee.wasm", "worklet.js"): shutil.copy(ROOT / "build/emu" / f, OUT)
    shutil.copytree(DOC / "img", OUT / "img"); Image.open(v.DIR / "punto.ppm").save(OUT / "img/poster.png", optimize=True)
    card = Image.new("RGB", (1200, 630)); syn = Image.open(DOC / "img/fm1.png"); syn = syn.resize((960, 598), Image.LANCZOS); card.paste(syn, (120, 16), syn); card.save(OUT / "card.jpg", quality=88)
    subprocess.run(["pyftsubset", ROOT / "assets/fonts/Rubik[wght].ttf", "--unicodes=U+0020-017F,U+2010-2026,U+2190-2193,U+2212,U+00D7", "--layout-features=*", f"--output-file={OUT / 'rubik.ttf'}"], check=True)
    shutil.copy(ROOT / "LICENSES/OFL-Rubik.txt", OUT); shutil.copy(ROOT / "LICENSE", OUT / "LICENSE.txt"); (OUT / ".nojekyll").touch()
    shutil.copy(sys.argv[2], OUT / "punto-1.mp4")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-ss", "75", "-i", sys.argv[2], "-frames:v", "1", "-q:v", "3", OUT / "video.jpg"], check=True)
    (OUT / "index.html").write_text(page("en", "")); (OUT / "it/index.html").write_text(page("it", "../"))
    print(f"{OUT}: {sum(f.stat().st_size for f in OUT.rglob('*') if f.is_file()) // 1024} KB")
