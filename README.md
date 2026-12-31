![PUNTO-1, firmware for the M-VAVE FM-1, by Kir](docs/punto/img/banner.png)

# PUNTO-1

**Three loops of different lengths, and a drummer who follows them.** PUNTO-1 is a firmware for the M-VAVE FM-1 synthesizer.

One loop can be in 7/8, another in 5/8, another in 4/4. They go round together, drift apart, and at a certain moment all start again in the same instant. That moment is **Il Punto**, Italian for "the point".

It is inspired by **Angine de Poitrine**: their stacked loops, odd meters and quarter tones. It is an unofficial homage: the band is not involved in the project.

PUNTO-1 is a modified version of **[Melodee](https://github.com/keremimo/melodee)** 1.6.1 by Kerem Kilic (Ellic Studio), which is in turn based on **[Felucca](https://github.com/hugelton/Felucca)** by Leo Kuroshita, Hügelton Instruments. The hardware support and nearly all the sound engines and effects come from there. The interface and the way of playing are new. This is an independent project: M-VAVE and the authors of Melodee and Felucca are not involved in it.

## What it does

- **Three loops**, BASS, LEAD and SPEC, each with its own meter, length and scale.
- **Klek**, a drummer you don't program: he listens and follows. *Klekiness* is how wild he is.
- **Quarter tones** from the start, plus other microtonal scales and nine classic ones.
- **NOTES**: a loop note by note, also while it plays.
- **SONG**: up to eight blocks, one after the other.
- **EDIT**: for the three loops, four controls of the sound's own, in a drawing that shows what they change. Then filter and effects.
- **MIDI keyboard**: keys for the selected track, pads for Klek, eight knobs.

| Loops | Sound | Notes | Song |
|---|---|---|---|
| ![HOME](docs/punto/img/mixer.png) | ![SOUND](docs/punto/img/sound-sid.png) | ![NOTES](docs/punto/img/notes.png) | ![SONG](docs/punto/img/song.png) |

## Install

> Version 0.6 has been tried on a real FM-1. 0.6.1 only changes the name it gives to update programs. You still install it at your own risk, without warranty.

1. **Make a backup** of your FM-1.
2. Charge the battery and connect the synth with a USB data cable.
3. Download the `.fwsc` file from [Releases](https://github.com/KirADNA/Punto-1/releases) and install it with your update program, for example FM-SWITCH. The program may call it FM-1_753.
4. Do not unplug the cable or switch off until it has finished.

**If something goes wrong:** switch off, hold **OCT−** alone and switch on again. The synth goes into update mode and you can install a firmware again.

If your FM-1 has another custom firmware, first read [Melodee's notes on switching](docs/MELODEE.md) and its [boot protection and limits](docs/BOOT-SAFETY.md). Melodee's web installer installs Melodee, not PUNTO-1.

## Manual

The PDF manuals, in English and Italian, are in [Releases](https://github.com/KirADNA/Punto-1/releases). Their text is here too: [English](docs/punto/manual.md), [Italian](docs/punto/manuale.md).

## Changelog

What changed in each version is in [CHANGELOG.md](CHANGELOG.md).

## Build

It is built like Melodee: see [BUILDING.md](BUILDING.md) for what you need, then

```
./build.sh
tests/run_tests.sh
```

The package is `build/melodee.fwsc`. PUNTO-1's own code is in `firmware/src/punto_*`, with a few changes in Melodee's files. The browser version is built by `web/emu/build.sh`.

Melodee's release automations are kept, switched off, in `.github/workflows-melodee`.

## Licence and credits

[GPL-3.0-only](LICENSE), like Melodee and Felucca. Some parts keep their own licences: see [LICENSING.md](LICENSING.md) and [LICENSES](LICENSES/).

- PUNTO-1's modifications: Copyright (C) 2026 Kir
- Melodee: Copyright (C) 2026 Kerem Kilic (Ellic Studio)
- Felucca: Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
- The h1 synths: Jake Handy, MIT

The [manual](docs/punto/manual.md#credits-pagina) and [Melodee's README](docs/MELODEE.md#credits) list everyone else whose work is in here.

M-VAVE and FM-1 are trademarks of their respective owners.
