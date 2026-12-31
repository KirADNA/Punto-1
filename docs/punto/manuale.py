#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""PUNTO-1's manual: Markdown -> PDF, in the look of its screen. manuale.md is the Italian one, manual.md the English.

  python docs/punto/manuale.py manuale.md OUT.pdf            the PDF, with the pictures in docs/punto/img
  python docs/punto/manuale.py manuale.md OUT.pdf --screens  .. taken again first, from build/emu/melodee.wasm (web/emu/build.sh)

Needs a Mac (stampa.swift prints it with the system's WebKit); for --screens also Pillow and Node.
The Markdown it knows: # ## ###, paragraphs, - and 1. lists, | tables, > notes, **bold**, ![caption](picture),
{.sotto} under the cover's subtitle, {.copertina} after its picture, {.pagina} after a title that begins a page."""
import html, pathlib, re, subprocess, sys, tempfile
HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
CSS = """
@font-face { font-family: Rubik; src: url("FONT"); font-weight: 300 900; }
* { box-sizing: border-box; }
html, body { background: #000; } html { -webkit-print-color-adjust: exact; }
body { margin: 0; font: 400 9.3pt/1.5 Rubik; color: #e4e4e4; }
header { height: 170mm; display: flex; flex-direction: column; justify-content: center; break-after: page; }
header .big { font-weight: 600; font-size: 50pt; color: #fff; letter-spacing: -.01em; line-height: 1; white-space: nowrap; }
header .big i { display: inline-block; width: .2em; height: .2em; margin: 0 .1em .25em; border-radius: 50%; background: #f4b71e; }
header p { margin: 5mm 0 0; color: #9a9a9a; font-size: 11pt; }
header .dots { margin-bottom: 14mm; }
nav { break-after: page; } nav a { display: block; padding: 1.7mm 0; border-bottom: 1px solid #2c2c2c; color: #fff; text-decoration: none; font-weight: 500; } nav span { float: right; color: #f4b71e; }
h2 { font-size: 19pt; line-height: 1.15; font-weight: 600; color: #fff; margin: 9mm 0 4mm; break-after: avoid; }
h2::after { content: ""; display: block; height: 2.2mm; margin-top: 2.5mm;
  background: radial-gradient(circle at 1.1mm 1.1mm, #f4b71e .95mm, transparent 1.05mm) 0 0 / 4.2mm 2.2mm repeat-x; }
.keep { break-inside: avoid; } .keep.new { break-before: page; } .keep.new h2 { margin-top: 0; }
h3 { font-size: 11.5pt; font-weight: 600; color: #f4b71e; margin: 4mm 0 1.4mm; break-after: avoid; }
p { margin: 0 0 2.6mm; } strong { color: #fff; font-weight: 600; }
ul, ol { margin: 0 0 3mm; padding-left: 5mm; } li { margin-bottom: .9mm; break-inside: avoid; } li::marker { color: #f4b71e; font-weight: 600; }
table { width: 100%; border-collapse: collapse; margin: 1mm 0 4mm; font-size: 8.6pt; line-height: 1.4; }
th { text-align: left; color: #9a9a9a; font-weight: 500; padding: 1mm 3mm 1mm 0; border-bottom: 1px solid #f4b71e; }
td { padding: 1.4mm 3mm 1.4mm 0; border-bottom: 1px solid #2c2c2c; vertical-align: top; } td:first-child { color: #fff; font-weight: 500; white-space: nowrap; }
td:first-child:nth-last-child(5) { white-space: normal; width: 25%; }
table { break-inside: avoid; }
.pics { display: flex; gap: 4mm; margin: 2mm 0 4mm; break-inside: avoid; }
figure { margin: 0; width: 37.8mm; } figure img { width: 100%; display: block; border: 1px solid #444; border-radius: 1.6mm; }
figcaption { color: #9a9a9a; font-size: 7.6pt; line-height: 1.3; margin-top: 1.2mm; }
blockquote { margin: 3mm 0 4mm; padding: 2.5mm 4mm; background: #1b1b1b; border-radius: 2mm; break-inside: avoid; } blockquote p { margin: 0; }
"""
def inline(s):
    return re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", html.escape(s, quote=False))
def convert(md, words, page={}):
    out, toc = [], []
    for block in re.split(r"\n\s*\n", md.strip()):
        lines = block.split("\n")
        if block.startswith("# "): continue                      # the cover has it
        if "{.sotto}" in block or "{.copertina}" in block:
            if "{.sotto}" in block: cover = inline(lines[0])
            continue
        if m := re.match(r"(##+) (.+)", block):
            level, text, new = len(m[1]), m[2].removesuffix(" {.pagina}"), m[2].endswith("{.pagina}")
            if level == 2: toc.append(text)
            cls = ' class="new"' if new else ""
            out.append(f'<h{level}{cls} id="s{len(toc)}">{inline(text)}</h{level}>' if level == 2 else f"<h{level}>{inline(text)}</h{level}>")
        elif block.startswith("!["):
            for line in lines:
                figs = "".join(f'<figure><img src="{(HERE / p).as_uri()}"><figcaption>{inline(c)}</figcaption></figure>' for c, p in re.findall(r"!\[(.*?)\]\((.+?)\)", line))
                out.append(f'<div class="pics">{figs}</div>')
        elif block.startswith("|"):
            rows = [[inline(c.strip()) for c in l.strip().strip("|").split("|")] for l in lines]
            out.append("<table><thead><tr>" + "".join(f"<th>{c}</th>" for c in rows[0]) + "</tr></thead><tbody>" +
                       "".join("<tr>" + "".join(f"<td>{c}</td>" for c in r) + "</tr>" for r in rows[2:]) + "</tbody></table>")
        elif re.match(r"- |\d+\. ", block):
            tag = "ul" if block[0] == "-" else "ol"
            out.append(f"<{tag}>" + "".join(f"<li>{inline(re.sub(r'^(- |[0-9]+[.] )', '', l))}</li>" for l in lines) + f"</{tag}>")
        elif block.startswith(">"):
            out.append("<blockquote><p>" + inline(" ".join(l.lstrip("> ") for l in lines)) + "</p></blockquote>")
        else: out.append(f"<p>{inline(' '.join(lines))}</p>")
    # a title stays with what follows it (two titles: with what follows both)
    kept, i = [], 0
    while i < len(out):
        j = i
        while j < len(out) - 1 and out[j].startswith("<h"): j += 1
        new = ' new' if 'class="new"' in out[i] else ""
        kept.append(f'<div class="keep{new}">{"".join(out[i:j + 1])}</div>' if j > i else out[i])
        i = j + 1
    out = kept
    dots = "".join(f'<circle cx="{3 + i * 6.1:.1f}" cy="{3 if i % 2 == 0 else 10}" r="{2.6 if i < 13 else .6}" fill="{"#f4b71e" if i < 13 else "#777"}"/>' for i in range(20))
    head = f'<header><svg class="dots" viewBox="0 0 122 13" width="122mm">{dots}</svg><div class="big">PUNTO<i></i>1</div><p>{cover}</p><p>by Kir</p></header>'
    nav = "<nav><h2 style='margin-top:0'>" + words[1] + "</h2>" + "".join(f'<a href="#s{i + 1}">{inline(t)}<span>{page.get(t, "")}</span></a>' for i, t in enumerate(toc)) + "</nav>"
    font = (ROOT / "assets/fonts/Rubik[wght].ttf").as_uri()
    return toc, f'<!doctype html><html lang="{words[0]}"><meta charset="utf-8"><title>{words[2]}</title><style>{CSS.replace("FONT", font)}</style>{head}{nav}{"".join(out)}</html>'
def main():
    source, out = HERE / pathlib.Path(sys.argv[1]).name, pathlib.Path(sys.argv[2]).resolve()
    words = ("en", "Contents", "PUNTO-1, manual") if source.name == "manual.md" else ("it", "Indice", "PUNTO-1, manuale")
    with tempfile.TemporaryDirectory() as t:
        if "--screens" in sys.argv:
            from PIL import Image
            subprocess.run(["node", HERE / "schermate.mjs", ROOT / "build/emu/melodee.wasm", t], check=True)
            (HERE / "img").mkdir(exist_ok=True)
            for p in pathlib.Path(t).glob("*.ppm"):
                Image.open(p).resize((720, 720), Image.NEAREST).save(HERE / "img" / (p.stem + ".png"), optimize=True)
        tool, page, pages = f"{t}/stampa", pathlib.Path(t) / "manuale.html", {}
        subprocess.run(["swiftc", HERE / "stampa.swift", "-o", tool], check=True)
        for _ in range(2):                                        # (the second time with the index's page numbers)
            toc, text = convert(source.read_text(), words, pages)
            page.write_text(text)
            said = subprocess.run([tool, page, out, words[2], *toc], check=True, capture_output=True, text=True, timeout=60).stdout
            pages = {t: n for n, t in (l.split("\t") for l in said.splitlines() if "\t" in l)}
        if missing := [t for t in toc if t not in pages]: sys.exit(f"manuale: titles not found in the PDF: {missing}")
    print(f"{out}: {out.stat().st_size // 1024} KB")
if __name__ == "__main__": main()
