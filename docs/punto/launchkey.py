#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""PUNTO-1's layout for a Novation Launchkey Mini MK4: an encoder Custom Mode to load in Novation Components.

  python launchkey.py OUT.syx              CC 21-28 on channel 1, where each knob is (firmware/src/midi_knobs.c)
  python launchkey.py --check SAMPLE.syx   reads a layout exported from Components and builds it again: must be the same

The format is read from an exported layout, not from a document of Novation's:
  header, 20 length name, for each of the 16 encoders 49 n 02 KIND 00 (20 | channel) WAY min CC max 00 (40 n: nothing),
  then its label, (60 | length) n text."""
import pathlib, sys
HEAD = bytes.fromhex("f0002029021305004501 7f00050105044007 00".replace(" ", ""))
ABSOLUTE = (0x22, 0x00)
KNOBS = ("Master", "Select", "Presets", "Klekiness", "Knob 1", "Knob 2", "Knob 3", "Knob 4")
def build(name, knobs):
    """knobs: 16 of None or (label, channel 0..15, cc, min, max, (kind, way))"""
    out = bytearray(HEAD) + bytes([0x20, len(name)]) + name.encode("ascii")
    for n, k in enumerate(knobs):
        out += bytes([0x40, n]) if not k else bytes([0x49, n, 2, k[5][0], 0, 0x20 | k[1], k[5][1], k[3], k[2], k[4], 0])
    for n, k in enumerate(knobs):
        out += bytes([0x60 | len(k[0]) if k else 0x60, n]) + (k[0].encode("ascii") if k else b"")
    assert all(b < 0x80 for b in out[1:]) and len(name) < 32 and all(not k or len(k[0]) < 16 for k in knobs)
    return bytes(out) + b"\xf7"
def read(d):
    assert d[:len(HEAD)] == HEAD and d[len(HEAD)] == 0x20 and d[-1] == 0xF7, "not a layout of this kind"
    at = len(HEAD) + 2; name = d[at:at + d[at - 1]].decode("ascii"); at += len(name)
    ctl, label = {}, {}
    while d[at] != 0xF7:
        t, n = d[at], d[at + 1]
        if t == 0x49: c = d[at + 2:at + 11]; assert c[0] == 2 and c[2] == 0 and c[8] == 0; ctl[n] = (c[3] & 0x1F, c[6], c[5], c[7], (c[1], c[4])); at += 11
        elif t == 0x40: ctl[n] = None; at += 2
        elif t & 0x70 == 0x60: label[n] = d[at + 2:at + 2 + (t & 15)].decode("ascii"); at += 2 + (t & 15)
        else: sys.exit(f"byte {at}: {t:02x}?")
    return name, [ctl[n] and (label[n], *ctl[n]) for n in range(16)]
def main():
    if sys.argv[1] == "--check":
        d = pathlib.Path(sys.argv[2]).read_bytes(); name, knobs = read(d); print(name)
        for n, k in enumerate(knobs):
            if k: print(f"  {n + 1:2} {k[0]:10} channel {k[1] + 1:2} CC {k[2]:3} {k[3]}..{k[4]} kind {k[5][0]:02x} way {k[5][1]:02x}")
        sys.exit(0 if build(name, knobs) == d else "NOT the same")
    pathlib.Path(sys.argv[1]).write_bytes(build("PUNTO-1", [(t, 0, 21 + n, 0, 127, ABSOLUTE) for n, t in enumerate(KNOBS)] + [None] * 8))
if __name__ == "__main__": main()
