// SPDX-License-Identifier: GPL-3.0-only
// PUNTO-1's site: the synth at the top (the firmware as WebAssembly, web/emu, on the drawing), the drifting loops, the index.
const $ = (id) => document.getElementById(id), root = document.body.dataset.root;
const synth = $("synth"), place = JSON.parse(synth.dataset.place), say = JSON.parse(synth.dataset.say);

/* ---- the firmware's six themes: chosen here or with THEME on the synth, the other follows */
const html = document.documentElement, menu = $("theme"), picks = [...menu.querySelectorAll("button")];
let theme = +html.dataset.theme || 0, told = 0, color = {};           // told: the last one the synth said
function setTheme(t) {
  theme = t;
  if (t) html.dataset.theme = t; else delete html.dataset.theme;
  try { localStorage.setItem("punto-theme", t); } catch (_) { /* (not kept, then) */ }
  const css = getComputedStyle(html);
  color = Object.fromEntries(["bg", "ink", "acc"].map((n) => [n, css.getPropertyValue("--" + n).trim()]));
  document.querySelector("meta[name=theme-color]").content = color.bg;
  picks.forEach((b, i) => b.setAttribute("aria-pressed", i === t));
  menu.querySelector("span").textContent = picks[t].textContent;
}
setTheme(theme);
picks.forEach((b, i) => b.addEventListener("click", () => { setTheme(i); send({ type: "theme", value: i }); if (still) paint(BEAT * 40.99); menu.open = false; menu.firstElementChild.focus({ preventScroll: true }); }));
addEventListener("pointerdown", (e) => { if (!menu.contains(e.target)) menu.open = false; });
menu.addEventListener("keydown", (e) => { if (e.key === "Escape") { menu.open = false; menu.firstElementChild.focus(); } });

/* ---- the panel */
function add(cls, [x, y, w, h], tag = "div") {
  const el = document.createElement(tag);
  el.className = cls;
  Object.assign(el.style, { left: `${x}%`, top: `${y}%`, width: `${w}%`, height: `${h}%` });
  el.style.setProperty("--bw", `${10000 / w}%`); el.style.setProperty("--bh", `${10000 / h}%`);       // its piece of the lit picture
  el.style.setProperty("--bx", `${x / (100 - w) * 100}%`); el.style.setProperty("--by", `${y / (100 - h) * 100}%`);
  synth.append(el);
  return el;
}
const screen = add("shot", place.screen, "canvas"), ctx = (screen.width = screen.height = 240, screen.getContext("2d")), img = ctx.createImageData(240, 240);
const keys = place.keys.map((b) => add("hit", b));
const buttons = place.btns.map(([name, ...b]) => { const el = add("hit btn", b); el.setAttribute("role", "button"); el.setAttribute("aria-label", name); return el; });
const NAMES = place.btns.map((b) => b[0]);
let master = 700;
const knobs = place.knobs.map(([name, id, ...b]) => {
  const el = add("dial", b), k = { el, id, angle: id < 0 ? -135 + 270 * master / 1023 : 0 };
  el.tabIndex = 0; el.setAttribute("role", "slider"); el.setAttribute("aria-label", name); el.setAttribute("aria-valuenow", "0");
  el.style.setProperty("--angle", `${k.angle}deg`);
  return k;
});
const light = (k, b) => { keys.forEach((el, i) => el.classList.toggle("lit", !!(k >>> i & 1))); buttons.forEach((el, i) => el.classList.toggle("lit", !!(b >>> i & 1))); };
const poster = new Image();
const rest = () => { if (poster.complete && poster.naturalWidth) ctx.drawImage(poster, 0, 0); light(0x7ffffff, 1 << NAMES.indexOf("HOME") | 1 << NAMES.indexOf("PLAY")); };
poster.onload = () => { if (!node) rest(); };
poster.src = root + "img/poster.png";

/* the computer keyboard, as a tracker: Z.. the first octave, Q.. the next; the row above each its black keys */
const TRACKER = { KeyZ: 0, KeyS: 1, KeyX: 2, KeyD: 3, KeyC: 4, KeyF: 5, KeyV: 6, KeyB: 7, KeyH: 8, KeyN: 9, KeyJ: 10, KeyM: 11, Comma: 12, KeyL: 13, Period: 14, Semicolon: 15, Slash: 16,
                  KeyQ: 12, Digit2: 13, KeyW: 14, Digit3: 15, KeyE: 16, Digit4: 17, KeyR: 18, KeyT: 19, Digit6: 20, KeyY: 21, Digit7: 22, KeyU: 23, KeyI: 24, Digit9: 25, KeyO: 26 };
const PRESS = { Enter: NAMES.indexOf("REC"), Space: NAMES.indexOf("PLAY"), KeyA: NAMES.indexOf("ARP"), KeyG: NAMES.indexOf("FX") };

/* ---- input */
let node = null, audio = null;
const send = (m) => node && node.port.postMessage(m);
const heldKeys = new Map(), heldBtns = new Map();
let keyMask = 0, btnMask = 0;
function sync() {
  let k = 0, b = 0;
  for (const v of heldKeys.values()) k |= 1 << v;
  for (const v of heldBtns.values()) b |= 1 << v;
  keys.forEach((el, i) => el.classList.toggle("held", !!(k & (1 << i))));
  buttons.forEach((el, i) => el.classList.toggle("held", !!(b & (1 << i))));
  if (k !== keyMask) send({ type: "keys", mask: (keyMask = k) });
  if (b !== btnMask) send({ type: "buttons", mask: (btnMask = b) });
}
const letGo = () => { heldKeys.clear(); heldBtns.clear(); sync(); };
function hold(el, map, v) {
  el.addEventListener("contextmenu", (e) => e.preventDefault());
  el.addEventListener("pointerdown", (e) => {
    if (!node) return;
    e.preventDefault(); synth.focus({ preventScroll: true });
    el.setPointerCapture(e.pointerId);
    map.set("p" + e.pointerId, v);
    sync();
  });
}
keys.forEach((el, i) => hold(el, heldKeys, i));
buttons.forEach((el, i) => hold(el, heldBtns, i));
for (const ev of ["pointerup", "pointercancel", "lostpointercapture"])
  synth.addEventListener(ev, (e) => { if (heldKeys.delete("p" + e.pointerId) | heldBtns.delete("p" + e.pointerId)) sync(); }, true);
function turn(k, n) {
  if (!n || !node) return;
  if (k.id < 0) {
    master = Math.max(0, Math.min(1023, master + n * 16));
    k.angle = -135 + 270 * master / 1023;
    send({ type: "master", value: master });
  } else {
    k.angle += n * 18;
    send({ type: "encoder", id: k.id, n });
  }
  k.el.style.setProperty("--angle", `${k.angle}deg`);
}
for (const k of knobs) {
  let drag = null;
  k.el.addEventListener("pointerdown", (e) => { if (!node) return; e.preventDefault(); synth.focus({ preventScroll: true }); k.el.setPointerCapture(e.pointerId); drag = { y: e.clientY, acc: 0 }; });
  k.el.addEventListener("pointermove", (e) => {
    if (!drag) return;
    drag.acc += drag.y - e.clientY; drag.y = e.clientY;
    const n = Math.trunc(drag.acc / 6);
    if (n) { drag.acc -= n * 6; turn(k, n); }
  });
  for (const ev of ["pointerup", "pointercancel", "lostpointercapture"]) k.el.addEventListener(ev, () => { drag = null; });
  k.el.addEventListener("keydown", (e) => {
    const n = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1 }[e.key];
    if (n && node) { e.preventDefault(); e.stopPropagation(); turn(k, n); }
  });
}
function onKey(e, down) {                        // (only while the synth has the focus: elsewhere the keys are the page's)
  const b = PRESS[e.code], k = TRACKER[e.code];
  if (!node || (k === undefined && b === undefined) || e.metaKey || e.ctrlKey || e.altKey) return;
  e.preventDefault();
  if (e.repeat) return;
  const map = b === undefined ? heldKeys : heldBtns;
  if (down) map.set(e.code, b === undefined ? k : b); else map.delete(e.code);
  sync();
}
synth.addEventListener("keydown", (e) => onKey(e, true));
synth.addEventListener("keyup", (e) => onKey(e, false));
synth.addEventListener("focusout", (e) => { if (!synth.contains(e.relatedTarget)) letGo(); });
addEventListener("blur", letGo);

/* ---- the firmware */
function draw(fb) {
  const d = img.data;
  for (let i = 0; i < 240 * 240; i++) {
    const c = ((fb[i] & 0xff) << 8) | (fb[i] >> 8);           // the panel's byte order
    d[4 * i] = (c >> 11) * 255 / 31; d[4 * i + 1] = ((c >> 5) & 63) * 255 / 63; d[4 * i + 2] = (c & 31) * 255 / 31; d[4 * i + 3] = 255;
  }
  ctx.putImageData(img, 0, 0);
}
const power = $("power"), status = $("status");
function off() {
  letGo();
  if (audio) audio.close();
  node = audio = null; keyMask = btnMask = 0;
  synth.classList.add("off"); screen.classList.add("shot"); power.textContent = say.on; rest();
}
power.addEventListener("click", async () => {
  status.textContent = "";
  if (node) return off();
  power.disabled = true; power.textContent = say.wait;
  try {
    audio = new AudioContext({ sampleRate: 44100, latencyHint: "interactive" });      // (made in the click, or a phone keeps it silent)
    audio.resume();
    const [wasm] = await Promise.all([fetch(root + "melodee.wasm").then((r) => { if (!r.ok) throw new Error(r.status); return r.arrayBuffer(); }), audio.audioWorklet.addModule(root + "worklet.js")]);
    told = theme;
    node = new AudioWorkletNode(audio, "melodee", { numberOfInputs: 0, outputChannelCount: [2] });
    node.connect(audio.destination);
    node.port.onmessage = ({ data: m }) => {
      if (m.type === "crash") { off(); status.textContent = say.stop + m.message; return; }
      if (!node) return;
      if (m.theme !== told) { told = m.theme; if (told !== theme) { setTheme(told); if (still) paint(BEAT * 40.99); } }
      if (m.fb) { screen.classList.remove("shot"); draw(m.fb); }
      light(m.keys, m.buttons);
    };
    node.port.postMessage({ type: "load", wasm, master, theme }, [wasm]);
    synth.classList.remove("off"); power.textContent = say.off; synth.focus({ preventScroll: true });
  } catch (err) { off(); status.textContent = say.fail + err.message; }
  power.disabled = false;
});

/* the video and the synth take turns */
const video = document.querySelector("video");
video.addEventListener("play", () => { letGo(); if (audio) audio.suspend(); });
for (const ev of ["pause", "ended"]) video.addEventListener(ev, () => { if (audio) audio.resume(); });
synth.addEventListener("pointerdown", () => { if (node && !video.paused) video.pause(); });

/* MIDI in from a controller */
let midi = null, midiIn = null;
const list = $("midiin");
if (!navigator.requestMIDIAccess) list.closest("p").hidden = true;
list.addEventListener("pointerdown", async () => {
  if (midi) return;
  try { midi = await navigator.requestMIDIAccess(); } catch (_) { return; }
  const fill = () => { const v = list.value; list.length = 1; for (const p of midi.inputs.values()) list.add(new Option(p.name, p.id)); list.value = v; };
  midi.onstatechange = fill; fill();
}, { once: true });
list.addEventListener("change", () => {
  if (midiIn) midiIn.onmidimessage = null;
  midiIn = midi && midi.inputs.get(list.value);
  if (midiIn) midiIn.onmidimessage = (e) => e.data[0] < 0xf0 && send({ type: "midi", data: Array.from(e.data) });
});

/* ---- il Punto: loops of 7, 5 and 3 beats, together again every 105 */
const drift = $("drift"), g = drift.getContext("2d"), LOOPS = [7, 5, 3], ALL = 105, BEAT = 150, still = matchMedia("(prefers-reduced-motion: reduce)").matches;
const dot = (x, y, r, c) => { g.fillStyle = c; g.beginPath(); g.arc(x, y, r, 0, 7); g.fill(); };
function paint(ms) {
  const t = ms / BEAT, n = Math.floor(t) % ALL, f = t % 1, since = t % ALL, flash = t >= ALL && since < 8 ? 1 - since / 8 : 0;
  g.clearRect(0, 0, 1080, 420);
  LOOPS.forEach((len, q) => {
    for (let i = 0; i < len; i++) {
      const on = n % len === i, y = 60 + q * 92;
      dot(40 + (i + .5) * 1000 / len, y, on ? 14 + 16 * (1 - f) : 7 + flash * 14, on ? (i === 0 ? color.acc : color.ink) : flash > .05 ? color.acc : `color-mix(in srgb, ${color.ink} 36%, ${color.bg})`);
    }
  });
  for (let i = 0; i < 35; i++) dot(30 + i * 30, i % 2 ? 384 : 356, flash ? 6 + 8 * flash : n >= i * 3 ? 8 : 3, flash || n >= i * 3 ? color.acc : `color-mix(in srgb, ${color.ink} 46%, ${color.bg})`);
}
if (still) paint(BEAT * 40.99);
else {
  let seen = false, from = null;
  const go = (now) => { if (!seen) { from = null; return; } from ??= now; paint(now - from); requestAnimationFrame(go); };
  new IntersectionObserver(([e]) => { const was = seen; seen = e.isIntersecting; if (seen && !was) requestAnimationFrame(go); }).observe(drift);
  paint(0);
}

/* ---- the index says where you are */
const links = new Map([...document.querySelectorAll(".index a")].map((a) => [a.hash.slice(1), a]));
const watch = new IntersectionObserver((all) => { for (const e of all) if (e.isIntersecting) { links.forEach((a) => a.classList.remove("here")); links.get(e.target.id).classList.add("here"); } }, { rootMargin: "-80px 0px -75% 0px" });
document.querySelectorAll(".chapter").forEach((c) => watch.observe(c));
