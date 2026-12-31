// SPDX-License-Identifier: GPL-3.0-only
// PUNTO-1: the manual's screens, taken from the firmware itself. node schermate.mjs melodee.wasm OUTDIR (writes *.ppm)
import fs from "node:fs";
import { open } from "./synth.mjs";
const [, , wasm, dir] = process.argv, STEP = 125, s = await open(wasm);
const shot = (name) => fs.writeFileSync(`${dir}/${name}.ppm`, Buffer.concat([Buffer.from("P6 240 240 255\n"), s.screen()]));
let T0 = 0;
const at = (n) => { const ms = T0 + n * STEP - s.now(); if (ms > 0) s.wait(ms); };
const play = (from, notes, mid) => {
  const ev = [];
  for (const [a, k, n] of notes) ev.push([a, k, 1], [a + n - 0.25, k, 0]);
  ev.sort((a, b) => a[0] - b[0] || a[2] - b[2]);
  for (const [a, k, on] of ev) { at(from + a + 0.08); s.key(k, on); if (mid && on && a === mid[0]) { s.wait(110); shot(mid[1]); } }
};
s.wait(3000); shot("avvio"); s.tap("HOME", 60, 1500);
s.tap("SEQ", 90, 300); s.turn("K2", -1, 200); s.turn("K4", 1, 200); s.wait(2000); shot("loop");
s.tap("SEQ", 90, 200);
s.down("REC"); T0 = s.now() + 16 * STEP; s.wait(90); s.up("REC"); s.wait(700); shot("conto");
play(0, [[0, 0, 2], [4, 0, 2], [6, 7, 2], [8, 10, 2], [10, 7, 2], [12, 3, 2], [14, 0, 3], [18, 0, 2], [20, 14, 2], [22, 13, 2], [24, 10, 2], [26, 3, 2]], [10, "notes-rec"]);
at(28.6); s.tap("REC", 90, 0); s.tap("SEQ"); s.turn("SELECT", 1); s.wait(250); s.turn("K2", -3, 200); at(41); s.tap("REC", 90, 0);
play(56, [[0, 24, 3], [3, 21, 1], [4, 20, 2], [6, 17, 2], [8, 14, 2], [10, 17, 3], [13, 20, 1], [14, 21, 4]], [8, "rec"]);
at(76.6); s.tap("REC", 90, 0); s.tap("HOME"); at(110); shot("mixer"); at(199); shot("punto");
fs.writeFileSync(`${dir}/log.json`, JSON.stringify({ log: [{ keys: 0, btns: 0, turned: { ...s.turned }, lkeys: s.ex.web_led_keys() >>> 0, lbtns: s.ex.web_led_buttons() >>> 0, theme: 0 }] }));   // (its lights, for mockup.py)

s.turn("SELECT", 2); s.turn("ALGORITHM", 20); shot("klek"); s.turn("SELECT", -3); s.wait(1700);
s.tap("SEQ"); s.tap("SEQ", 90, 400); s.turn("K1", 1); for (let i = 0; i < 30; i++) s.turn("K1", -1, 20); s.turn("K1", 5, 60); s.turn("K4", 1, 200); s.wait(400); shot("notes");
s.tap("GLO", 90, 300); s.turn("K1", 1, 200); s.wait(1700); shot("global"); s.turn("K1", -1); s.tap("GLO", 90, 1700); shot("look");
s.tap("EDIT", 90, 700); shot("sound-prophet"); s.tap("EDIT", 90, 700); shot("shape"); s.tap("EDIT", 90, 500); shot("effects"); s.tap("HOME");
const own = (select, preset, name) => { if (select) s.turn("SELECT", select); if (preset) s.turn("PRESETS", preset, 300); s.wait(1800); s.tap("HOME"); s.tap("EDIT", 90, 700); shot(name); s.tap("HOME"); };
own(0, 1, "sound-fm"); own(0, 1, "sound-sid"); own(1, 0, "sound-cz"); own(-1, 2, "sound");
s.down("FX"); s.wait(500); s.key(4, 1); s.wait(300); shot("perform"); s.key(4, 0); s.up("FX"); s.wait(300);
s.tap("LFO"); s.tap("ENV"); s.down("ARP"); s.wait(2000); shot("icone"); s.up("ARP"); s.tap("LFO"); s.tap("LFO"); s.tap("ENV"); s.wait(1500);
s.tap("PLAY", 60, 500); s.tap("SAVE", 90, 300); s.turn("K1", 1, 300); s.turn("K3", 1, 200); shot("song-nuovo"); s.tap("SAVE", 90, 600); s.turn("K2", 1, 200); s.wait(1800); shot("song");
s.tap("GLO"); s.tap("GLO", 90, 200);
for (const n of ["gold", "vapor", "lava", "abyss", "pocket", "paper"]) { s.wait(1700); shot("tema-" + n); s.turn("K1", 1, 100); }
