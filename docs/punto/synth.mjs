// SPDX-License-Identifier: GPL-3.0-only
// PUNTO-1 without a browser: build/emu/melodee.wasm run from a script, as fast as it goes. Its screens and lights and
// its sound, for the manual's pictures (schermate.mjs) and the video (video.mjs).
import fs from "node:fs";
export const RATE = 44100;
export const BTN = { "OCT-": 0, "OCT+": 1, FX: 2, SEL: 3, ENV: 4, LFO: 5, EDIT: 6, GLO: 7, HOME: 8, SAVE: 9, ARP: 10, SEQ: 11, PLAY: 12, REC: 13 };
export const ENC = { SELECT: 0, ALGORITHM: 1, K1: 2, K2: 3, K3: 4, K4: 5, PRESETS: 6 };
export async function open(wasm) {
  const stub = new Proxy({}, { get: () => () => 0 });
  const { instance } = await WebAssembly.instantiate(fs.readFileSync(wasm), { env: stub, wasi_snapshot_preview1: stub });
  const ex = instance.exports;
  ex._initialize();
  ex.web_boot(700);
  const s = { ex, frames: 0, keys: 0, btns: 0, turned: {}, onframes: null };
  // run for so many ms (on a count of samples, so that nothing drifts)
  s.wait = (ms) => {
    s.due = (s.due ?? 0) + ms * RATE / 1000;
    while (s.frames < Math.round(s.due)) {
      const n = Math.min(49, Math.round(s.due) - s.frames);        // 1470 = 30 * 49: a video frame is a whole number of these
      ex.web_render(n);
      s.frames += n;
      if (s.onframes) s.onframes(new Float32Array(ex.memory.buffer, ex.web_out_l(), n), new Float32Array(ex.memory.buffer, ex.web_out_r(), n));
    }
  };
  s.now = () => s.frames * 1000 / RATE;
  s.down = (b) => ex.web_buttons(s.btns |= 1 << BTN[b]);
  s.up = (b) => ex.web_buttons(s.btns &= ~(1 << BTN[b]));
  s.tap = (b, ms = 90, after = 160) => { s.down(b); s.wait(ms); s.up(b); s.wait(after); };
  s.turn = (e, n, each = 60) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_encoder(ENC[e], Math.sign(n)); s.turned[e] = (s.turned[e] ?? 0) + Math.sign(n); s.wait(each); } };
  s.key = (k, on) => ex.web_keys((s.keys = on ? s.keys | 1 << k : s.keys & ~(1 << k)) >>> 0);
  s.screen = () => {                                                // rgb, 240 x 240
    const fb = new Uint16Array(ex.memory.buffer, ex.web_fb(), 240 * 240), o = Buffer.alloc(240 * 240 * 3);
    for (let i = 0; i < fb.length; i++) {
      const c = ((fb[i] & 255) << 8) | (fb[i] >> 8);
      o[3 * i] = (c >> 11) * 255 / 31; o[3 * i + 1] = ((c >> 5) & 63) * 255 / 63; o[3 * i + 2] = (c & 31) * 255 / 31;
    }
    return o;
  };
  return s;
}
