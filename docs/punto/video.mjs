// SPDX-License-Identifier: GPL-3.0-only
// PUNTO-1: what happens in the video, played on the firmware itself. node video.mjs melodee.wasm OUTDIR
// writes OUTDIR/screens.rgb (240 x 240, 30 a second), audio.f32 (stereo, 44100), log.json; video.py draws the film.
import fs from "node:fs";
import { open, RATE } from "./synth.mjs";
const [, , wasm, dir] = process.argv, FPS = 30, STEP = 15000 / 140;  // ms a sixteenth, at 140 BPM
const s = await open(wasm), log = [], caps = [], audio = [];
const out = fs.openSync(`${dir}/screens.rgb`, "w");
let theme = 0;
const shoot = () => {
  fs.writeSync(out, s.screen());
  log.push({ keys: s.keys >>> 0, btns: s.btns, turned: { ...s.turned }, lkeys: s.ex.web_led_keys() >>> 0, lbtns: s.ex.web_led_buttons() >>> 0, theme });
};
s.onframes = (l, r) => {
  const b = new Float32Array(l.length * 2);
  for (let i = 0; i < l.length; i++) { b[2 * i] = l[i]; b[2 * i + 1] = r[i]; }
  audio.push(Buffer.from(b.buffer));
  while (log.length < s.frames * FPS / RATE) shoot();
};
const cap = (title, text) => caps.push({ at: s.now(), title, text });
let T0 = 0;
const at = (step) => { const ms = T0 + step * STEP - s.now(); if (ms < -1) console.log(`late by ${-ms | 0} ms at step ${step}`); if (ms > 0) s.wait(ms); };
const play = (from, notes) => {                                      // [sixteenth, key, length]
  const ev = [];
  for (const [a, k, n] of notes) ev.push([a, k, 1], [a + n - 0.25, k, 0]);
  ev.sort((a, b) => a[0] - b[0] || a[2] - b[2]);
  for (const [a, k, on] of ev) { at(from + a + 0.08); s.key(k, on); }
};

// Three loops, 28, 20 and 12 sixteenths long, the last two counted from step 56: they meet again at 56 + 420 = 476, the end.
const PUNTO = 476;
cap("", "");
s.wait(2500); s.tap("HOME", 60, 60);
cap("Time comes first", "Choose the tempo, the beats and the bars. The first loop: two bars of 7/8.");
s.tap("GLO", 80, 120); s.turn("K4", 20, 70); s.wait(150);
s.tap("SEQ", 80, 250); s.turn("K2", -1, 250); s.turn("K4", 1, 250); s.wait(100);
s.down("REC"); T0 = s.now() + 16 * STEP; s.wait(90); s.up("REC");
cap("REC, and play", "A count of four, then the first loop is recorded. From one key to the next: a quarter tone.");
play(0, [[0, 0, 2], [4, 0, 2], [6, 7, 2], [8, 10, 2], [10, 7, 2], [12, 3, 2], [14, 0, 3], [18, 0, 2], [20, 14, 2], [22, 13, 2], [24, 10, 2], [26, 3, 2]]);
at(28.6); s.tap("REC", 80, 0);
cap("Second loop: 5/8", "A different length, over the first. Klek, the drummer, has already joined in.");
s.turn("SELECT", 1, 200); s.turn("K2", -3, 170); at(39.5); s.tap("REC", 80, 0);
play(56, [[0, 24, 3], [3, 21, 1], [4, 20, 2], [6, 17, 2], [8, 14, 2], [10, 17, 3], [13, 20, 1], [14, 21, 4]]);
at(76.6); s.tap("REC", 80, 0);
cap("Third loop: 3/4", "Yet another length. The screen counts down to its start.");
s.turn("SELECT", 1, 200); s.turn("K2", -5, 110); s.turn("K3", -1, 200); at(99.5); s.tap("REC", 80, 0);
play(116, [[0, 14, 4], [0, 24, 4], [4, 17, 4], [8, 13, 4]]);
at(128.6); s.tap("REC", 80, 0); s.tap("HOME");
cap("7/8 + 5/8 + 3/4", "Three loops drifting apart. The dots count how far they are from meeting again: that is the Punto.");
at(160); cap("Klek", "Nobody programs him: he follows the first loop. ALGORITHM sets how wild he gets.");
s.turn("SELECT", 1, 200); s.turn("ALGORITHM", 24, 100); at(196);
cap("NOTES", "The recorded notes, one bar at a time. Pick one, retune it, stretch it, move it, while it plays.");
s.turn("SELECT", -2, 100); s.tap("SEQ", 80, 200); s.tap("SEQ", 80, 700);
s.turn("K1", 1, 250); for (let i = 0; i < 25; i++) s.turn("K1", -1, 8); s.wait(300); s.turn("K1", 3, 220);
s.turn("K3", 4, 220); s.wait(300); s.turn("K4", 2, 260); s.wait(200); s.turn("K2", 1, 300); at(250);
cap("Change the sound", "The loop goes on. A new sound with PRESETS, then its own controls in EDIT.");
s.turn("SELECT", -1, 250); s.turn("PRESETS", 4, 260); at(264); s.tap("EDIT", 80, 450);
s.turn("K1", 20, 55); s.wait(100); s.turn("K1", -20, 35); s.turn("K4", 14, 25); at(300);
cap("Taglio", "Hold ARP: only the first loop is left. Let go, and the others come back one by one.");
s.tap("HOME", 80, 100); s.down("ARP"); at(321); s.up("ARP"); at(350);       // (Klek is back at 322; at 336 loops 1 and 2 begin together, and 2 is; 3 at 392)
cap("Storto + Mantra", "Shift the drummer's accents. Let the loops change a little at every turn.");
s.tap("LFO", 80, 1000); s.tap("ENV", 80, 0); at(380);
cap("FX", "The keyboard becomes effects on everything.");
s.down("FX"); s.wait(350);
for (const [k, n] of [[4, 4], [7, 4], [9, 6], [2, 4]]) { s.key(k, 1); s.wait(n * STEP); s.key(k, 0); s.wait(STEP); }
s.up("FX"); at(410);
cap("SONG", "Up to eight blocks, each with its own loops. The next one always enters on the Punto.");
s.tap("SAVE", 80, 350); s.turn("K1", 1, 350); s.turn("K3", 1, 350); s.tap("SAVE", 80, 500); s.tap("SAVE", 80, 0); at(438);
cap("Six themes", "GOLD, VAPOR, LAVA, ABYSS, POCKET, PAPER.");
s.tap("GLO", 60, 40); s.tap("GLO", 60, 40);
for (let i = 1; i < 6; i++) { s.turn("K1", 1, 0); theme = i; at(438 + i * 4); }
s.turn("K1", -5, 40); theme = 0; s.wait(60); s.tap("HOME", 60, 0); at(463);
cap("Il Punto", "Here they meet again.");
at(PUNTO + 28); s.tap("PLAY", 60, 0);
cap("PUNTO-1", "by Kir");
s.wait(3400);
fs.writeFileSync(`${dir}/audio.f32`, Buffer.concat(audio));
fs.writeFileSync(`${dir}/log.json`, JSON.stringify({ fps: FPS, caps, log, seconds: s.now() / 1000, punto: T0 + PUNTO * STEP }));
console.log(`${log.length} screens, ${(s.now() / 1000).toFixed(1)} s, T0 ${T0 | 0}`);
