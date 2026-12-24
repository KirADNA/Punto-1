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
const UNDER = [[0, 4, 2], [3, 4, 1], [4, 4, 1], [5, 4, 1], [6, 0, 2], [8, 4, 2], [10, 0, 2], [13, 0, 1], [14, 0, 1], [17, 4, 2]];  // a fifth under LEAD, as a guitar would
// 28, 20 and 12 sixteenths long. Counted from step 84, where the second begins, they meet every 420: at 504 and at 924.
const TWO = 84, THREE = 144, P1 = TWO + 420, P2 = P1 + 420, END = P2 + 140;
cap("", "");
s.wait(3300); s.tap("HOME", 60, 60);
cap("Time comes first", "Choose the tempo, the beats and the bars. The first loop: two bars of 7/8.");
s.tap("GLO", 80, 200); s.turn("K4", 20, 70); s.wait(400);
s.tap("SEQ", 80, 400); s.turn("K2", -1, 400); s.turn("K4", 1, 400); s.wait(300);
s.down("REC"); T0 = s.now() + 16 * STEP; s.wait(90); s.up("REC");
cap("REC, and play", "A count of four, then the first loop is recorded. From one key to the next: a quarter tone.");
play(0, BASS); at(28.6); s.tap("REC", 80, 0);
at(34); cap("Second loop: 5/8", "A different length, over the first. Klek, the drummer, has already joined in.");
s.turn("SELECT", 1, 300); at(57); s.turn("K2", -3, 150);       // (from loop 1's next start after this the Punto is counted)
at(TWO - 20); s.tap("REC", 80, 0);
play(TWO, LEAD); at(TWO + 20.6); s.tap("REC", 80, 0);
at(106); cap("Third loop: 3/4", "Yet another length. The screen counts down to its start.");
s.turn("SELECT", 1, 300); s.turn("K2", -5, 160); s.turn("K3", -1, 300); at(THREE - 16); s.tap("REC", 80, 0);
play(THREE, SPEC); at(THREE + 12.6); s.tap("REC", 80, 0); s.tap("HOME");
cap("7/8 + 5/8 + 3/4", "Three loops drifting apart. The dots count how far they are from meeting again: that is the Punto.");
at(200); s.turn("K3", -20, 40); at(238);
cap("Klek", "Nobody programs him: he follows the first loop. PRESETS changes his drums, ALGORITHM how wild he gets.");
s.turn("SELECT", 1, 250); s.turn("PRESETS", 2, 700); s.turn("ALGORITHM", 20, 110); at(294);
cap("NOTES", "The recorded notes, one bar at a time. Pick one, retune it, move it, make it shorter: it goes on playing.");
s.turn("SELECT", -2, 200); s.tap("SEQ", 80, 250); s.tap("SEQ", 80, 700);
s.turn("K1", 1, 200); for (let i = 0; i < 40; i++) s.turn("K1", -1, 8); s.wait(200); s.turn("K1", 16, 90); s.wait(400);
s.turn("K3", 14, 90); s.wait(500); s.turn("K4", -1, 400); s.turn("K2", 1, 400); at(370);
cap("Change the sound", "The loop goes on. A new sound with PRESETS, then its own controls in EDIT.");
s.turn("SELECT", -1, 350); s.turn("PRESETS", 5, 330); at(396); s.tap("EDIT", 80, 500);
s.turn("K1", 24, 45); s.wait(250); s.turn("K1", -14, 45); s.turn("K2", 12, 45); at(446);
cap("Taglio", "Hold ARP: only the first loop is left. Let go, and the others come back one by one.");
s.tap("HOME", 80, 0); at(448); s.down("ARP"); at(480); s.up("ARP");        // (Klek is back at 490, loop 2 at the Punto, loop 3 at 588)
at(P1 - 6); cap("Il Punto", "All together, for an instant. Then they drift apart again.");
at(560); cap("Storto + Mantra", "Shift the drummer's accents. Let the loops change a little at every turn.");
s.tap("LFO", 80, 0); at(602); s.tap("ENV", 80, 0); at(664); s.tap("LFO", 80, 0); at(674); s.tap("LFO", 80, 0); at(684);
cap("FX", "The keyboard becomes effects on everything.");
s.down("FX"); at(692);
for (const [k, from, n] of [[4, 692, 6], [7, 700, 6], [9, 714, 12], [2, 728, 6], [18, 742, 12]]) { at(from); s.key(k, 1); at(from + n); s.key(k, 0); }
at(757); s.up("FX"); at(764);
cap("SONG", "Up to eight blocks, each with its own loops. The next one always enters on the Punto.");
s.tap("SAVE", 80, 700); s.turn("K1", 1, 700); s.turn("K3", 1, 700); s.tap("SAVE", 80, 1000); s.tap("SAVE", 80, 0); at(826);
cap("Six themes", "GOLD, VAPOR, LAVA, ABYSS, POCKET, PAPER.");
s.tap("GLO", 60, 60); s.tap("GLO", 60, 0); at(840);
for (let i = 1; i < 6; i++) { s.turn("K1", 1, 0); theme = i; at(840 + i * 12); }
s.turn("K1", -5, 40); theme = 0; s.wait(60); s.tap("HOME", 60, 0); at(P2 - 14);
cap("Block B", "It enters on the Punto. REC once more, and a second voice joins the second loop.");
s.turn("SELECT", 1, 60); at(P2 + 6); s.tap("REC", 80, 0); play(P2 + 20, UNDER); at(P2 + 40.6); s.tap("REC", 80, 0);
at(P2 + 56); cap("PUNTO-1", "Three loops, three meters, one drummer.");
at(END + 2); s.tap("PLAY", 60, 0);
cap("", "by Kir");
s.wait(3800);
fs.writeFileSync(`${dir}/audio.f32`, Buffer.concat(audio));
fs.writeFileSync(`${dir}/log.json`, JSON.stringify({ fps: FPS, caps, log, seconds: s.now() / 1000, T0, STEP, puntos: [T0 + P1 * STEP, T0 + P2 * STEP] }));
console.log(`${log.length} screens, ${(s.now() / 1000).toFixed(1)} s, T0 ${T0 | 0}`);
