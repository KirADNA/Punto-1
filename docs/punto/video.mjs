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

// The music, ours: one mode for everyone (keys: 4 the root, 7 a neutral second, 10 a minor third, 14 the fourth, 18 the
// fifth, 20 a minor sixth, 24 the seventh), so that the loops agree wherever they drift; quarter tones on the way.
const BASS = [[0, 4, 2], [3, 4, 1], [4, 10, 2], [6, 7, 2], [8, 4, 2], [10, 0, 1], [11, 0, 1], [12, 4, 2],
              [14, 4, 2], [17, 4, 1], [18, 10, 2], [20, 7, 2], [22, 14, 1], [23, 15, 1], [24, 16, 1], [25, 17, 1], [26, 18, 2]];
const LEAD = [[0, 18, 2], [3, 18, 1], [4, 20, 1], [5, 18, 1], [6, 14, 2], [8, 18, 2], [10, 14, 2], [13, 14, 1], [14, 10, 1], [15, 7, 1], [16, 4, 3]];
const SPEC = [[0, 4, 1], [2, 18, 1], [4, 24, 1], [6, 18, 1], [8, 4, 1], [10, 18, 1]];
const MORE = [[2, 24, 1], [12, 18, 1], [16, 4, 1]];                      // where LEAD, a sound of one note at a time, leaves room
// 28, 20 and 12 sixteenths long. Counted from step 56, where the second begins, they meet every 420: at 476, and at 896, the end.
const TWO = 56, THREE = 116, P1 = TWO + 420, P2 = P1 + 420;
cap("", "");
s.wait(2900); s.tap("HOME", 60, 60);
cap("Time comes first", "Quarter tones, or a classic scale. Then the beats and the bars: the first loop is two bars of 7/8.");
s.tap("GLO", 80, 150); s.turn("K4", 20, 70); s.wait(250);
s.tap("SEQ", 80, 300); s.turn("K1", -2, 420); s.wait(250); s.turn("K1", 2, 200); s.turn("K2", -1, 350); s.turn("K4", 1, 350); s.wait(150);
s.down("REC"); T0 = s.now() + 16 * STEP; s.wait(90); s.up("REC");
cap("REC, and play", "A count of four, then the first loop is recorded. From one key to the next: a quarter tone.");
play(0, BASS); at(28.6); s.tap("REC", 80, 0);
cap("Second loop: 5/8", "Another sound, and a different length. Klek, the drummer, has already joined in.");
s.turn("SELECT", 1, 150); s.turn("K2", -3, 120); at(38); s.tap("REC", 80, 0); s.turn("PRESETS", 6, 130);
play(TWO, LEAD); at(TWO + 20.6); s.tap("REC", 80, 0);
cap("Third loop: 3/4", "Yet another length. The screen counts down to its start.");
s.turn("SELECT", 1, 200); s.turn("PRESETS", 5, 80); s.turn("K2", -5, 90); s.turn("K3", -1, 180); at(THREE - 16.5); s.tap("REC", 80, 0);
play(THREE, SPEC); at(THREE + 12.6); s.tap("REC", 80, 0); s.tap("HOME");
cap("7/8 + 5/8 + 3/4", "Three loops drifting apart. The dots count how far they are from meeting again: that is the Punto.");
at(150); s.turn("K3", 12, 70); s.wait(300); s.turn("K2", 12, 70); at(192);
cap("Klek", "Nobody programs him: he follows the first loop. PRESETS changes his drums, ALGORITHM how wild he gets.");
s.turn("SELECT", 1, 250); s.turn("PRESETS", 2, 600); s.turn("ALGORITHM", 20, 100); at(238);
cap("NOTES", "The recorded notes, one bar at a time. Pick one, retune it, move it, make it shorter: it goes on playing.");
s.turn("SELECT", -2, 200); s.tap("SEQ", 80, 250); s.tap("SEQ", 80, 600);
s.turn("K1", 1, 200); for (let i = 0; i < 40; i++) s.turn("K1", -1, 8); s.wait(200); s.turn("K1", 16, 80); s.wait(300);
s.turn("K3", 14, 80); s.wait(400); s.turn("K4", -1, 350); s.turn("K2", 1, 350); at(308);
cap("PRESETS + KEY", "Another sound, and the loop goes on. Another key, and all of them move.");
s.turn("SELECT", -1, 300); s.turn("PRESETS", 5, 260); at(334); s.tap("GLO", 80, 300); s.turn("K3", 3, 160); at(355); s.turn("K3", -3, 120); at(370);
cap("SONG", "Up to eight blocks, each with its own loops. The next one always enters on the Punto.");
s.tap("SAVE", 80, 600); s.turn("K1", 1, 600); s.turn("K3", 1, 600); s.tap("SAVE", 80, 900); s.tap("SAVE", 80, 0); at(418);
cap("Taglio", "Hold ARP: only the first loop is left. Let go, and the others come back one by one.");
s.tap("HOME", 80, 0); at(420); s.down("ARP"); at(452); s.up("ARP");        // (Klek is back at 462, loop 2 at the Punto, loop 3 at 560)
at(P1 - 6); cap("Il Punto", "All together, for an instant. Block B enters, and they drift apart again.");
at(P1 + 44); cap("Overdub", "REC once more: new notes join the second loop, while it plays.");
s.turn("SELECT", 1, 200); at(P1 + 62); s.tap("REC", 80, 0); play(P1 + 80, MORE); at(P1 + 100.6); s.tap("REC", 80, 0); at(P1 + 104);
cap("SOUND", "Every sound has four knobs of its own, and one scene that shows what each of them does.");
s.turn("PRESETS", -4, 40); s.tap("EDIT", 80, 500);                          // Synth Lead 1: a wave that bends, gets a double, grows shorter
s.turn("K1", 15, 40); s.wait(350); s.turn("K3", 23, 40); s.wait(250); s.turn("K4", -10, 40); at(P1 + 142);
s.turn("PRESETS", 1, 500); s.turn("K1", 9, 40); s.wait(250); s.turn("K2", 17, 40); s.wait(250); s.turn("K3", -9, 40); at(P1 + 179);      // Dirty Lead: two rows of blocks
s.turn("PRESETS", 1, 500); s.turn("K3", 16, 40); s.wait(150); s.turn("K4", 22, 32); s.wait(150); s.turn("K1", 1, 300); s.turn("K2", 9, 40); at(P1 + 216);   // Sync Lead: teeth, then towers
cap("Storto + Mantra", "Shift the drummer's accents. Let the loops change a little at every turn.");
s.turn("PRESETS", 2, 40); s.tap("HOME", 60, 0); at(P1 + 224); s.tap("LFO", 80, 0); at(P1 + 236); s.tap("ENV", 80, 0); at(P1 + 262); s.tap("LFO", 80, 0); at(P1 + 270); s.tap("LFO", 80, 0); at(P1 + 280);
cap("FX", "The keyboard becomes effects on everything.");
s.down("FX"); at(P1 + 284);
for (const [k, from, n] of [[4, 284, 6], [7, 292, 6], [9, 302, 10], [2, 315, 6], [18, 325, 12]]) { at(P1 + from); s.key(k, 1); at(P1 + from + n); s.key(k, 0); }
at(P1 + 339); s.up("FX"); at(P1 + 344);
cap("Six themes", "GOLD, VAPOR, LAVA, ABYSS, POCKET, PAPER.");
s.tap("GLO", 60, 60); s.tap("GLO", 60, 0); at(P1 + 350);
for (let i = 1; i < 6; i++) { s.turn("K1", 1, 0); theme = i; at(P1 + 350 + i * 6); }
s.turn("K1", -5, 40); theme = 0; s.wait(60); s.tap("HOME", 60, 0); at(P2 - 36);
cap("PUNTO-1", "Three loops, three meters, one drummer. And here they meet again.");
at(P2 + 2); s.tap("PLAY", 60, 0); at(P2 + 8);
cap("", "by Kir");
s.wait(3200);
fs.writeFileSync(`${dir}/audio.f32`, Buffer.concat(audio));
fs.writeFileSync(`${dir}/log.json`, JSON.stringify({ fps: FPS, caps, log, seconds: s.now() / 1000, T0, STEP, puntos: [T0 + P1 * STEP, T0 + P2 * STEP] }));
console.log(`${log.length} screens, ${(s.now() / 1000).toFixed(1)} s, T0 ${T0 | 0}`);
