# PUNTO-1

Firmware manual, version 0.6
{.sotto}

![](img/avvio.png){.copertina}

## What it is

PUNTO-1 is a firmware for the M-VAVE FM-1 synthesizer. It turns it into an instrument for composing with **three loops of different lengths** and a drummer who follows them on his own.

One loop can be in 7/8, another in 5/8, another in 4/4. They go round together, drift apart, and at a certain moment all start again in the same instant. That moment is called **Il Punto** (Italian for "the point"), and it gives the instrument its name.

The keys begin in **quarter tones**: from one key to the next there is half a semitone. You can choose another scale, a different one for each loop.

It is inspired by **Angine de Poitrine**: their stacked loops, odd meters and quarter tones. It is an unofficial homage: the band is not involved in the project.

PUNTO-1 is a modified version of Melodee: the sound engines are Melodee's, the interface and the way of playing are new. It is an independent project, not an official M-VAVE product.

### PUNTO-1's own words

| Word | Meaning |
|---|---|
| Loop | A recording that repeats. There are three: BASS, LEAD and SPEC |
| Il Punto | The instant in which all the loops start again together. Plural: Punti |
| Klek | The drummer. You don't program him, he listens and follows |
| Klekiness | How wild Klek is, from 0 to 100 |
| Taglio | "Cut": only the first loop is left, while you hold the button |
| Storto | "Crooked": Klek's accents move, the length stays the same |
| Mantra | The loops change a little at each repeat, then go back to what they were |

## The first two minutes

1. Switch on and press **HOME**.
2. Press **SEQ**. KNOB 2 sets how many beats the loop has, KNOB 3 how long a beat lasts, KNOB 4 how many bars.
3. Press **REC**. After a count of four the recording starts: play.
4. Press **REC** again when you are done. The loop repeats and Klek begins to play.
5. Turn **SELECT** to the second loop, choose a different number of beats and press **REC**. The screen counts down to the start.
6. Watch the dots at the top: when they reach the end, that is the Punto.

![The count before recording](img/conto.png) ![Recording the second loop](img/rec.png) ![The Punto](img/punto.png)

## The screen

![What you see](img/icone.png) ![The MIXER page](img/mixer.png)

From top to bottom:

- **Icons.** The note and the letter of the block that plays, then quarter tone, Mantra, Storto and Taglio. They are yellow when the function is on. Notices appear on the right.
- **Time and state.** The selected loop's time (for example 7/8 x2) and what it is doing: FERMO (stopped), PLAY, REC, OVERDUB. On the EDIT and NOTES pages there is the track's name.
- **The Punto's dots.** They fill up until the Punto. The number tells how many quarter notes are left.
- **The four tracks.** Three loops and Klek, each with its own beats. An empty circle means that the track is silent for now.
- **The page's name.** The dots on the right tell how many pages that button has, and which one you are on.
- **The four knobs.** What KNOB 1, 2, 3 and 4 do right now.

## The buttons

| Button | Tap | Hold |
|---|---|---|
| **HOME** | Volumes of the four tracks | |
| **SEQ** | The loop's time; again: NOTES | |
| **GLO** | General settings; again: look; again: credits | Battery |
| **EDIT** | Changes the sound | |
| **FX** | The keyboard becomes effects; again: done | Effects while you hold it |
| **SAVE** | SONG page, the blocks of the piece | 1 second, stopped: saves everything |
| **PLAY** | Start and stop | Turns SONG on and off |
| **REC** | Records; again: stops recording | 1.5 seconds: clears the loop. 5 seconds: all of them |
| **ARP** | | Taglio |
| **SEL** | | A quarter tone up |
| **ENV** | Mantra on or off | |
| **LFO** | Storto, one more shift at each tap | |
| **OCT− / OCT+** | The keyboard's octave; both: back to zero | |

The other knobs:

- **MASTER** is the overall volume, click included.
- **SELECT** chooses the track: loop 1, 2, 3 or Klek.
- **PRESETS** changes the selected track's sound.
- **ALGORITHM** sets the Klekiness.

## Recording a loop {.pagina}

![SEQ: the LOOP page](img/loop.png)

The **LOOP** page (SEQ button) is where the loop gets its shape:

| Knob | What it chooses |
|---|---|
| KNOB 1 **SCALE** | The scale, while the loop is empty |
| KNOB 2 **BEATS** | How many beats in a bar |
| KNOB 3 **VALUE** | How long a beat is: 1/4, 1/8, 1/16. Only while empty |
| KNOB 4 **BARS** | How many bars: 1, 2, 4 or 8 |

You choose the bars on the first loop. For the others the instrument works them out, so that the Punto is not too far away: that is why a padlock appears.

**REC** records. When stopped, it starts after a count of four; if other loops are playing, it waits for the right moment and the screen counts down. The first pass lasts as long as you chose. After that the recording goes on and new notes are added (OVERDUB), until you press REC again or change page.

**Playing over a loop.** If you play the keyboard on a track that is already going, its loop falls silent and leaves you room. It comes back from its start when you stop.

> The memory holds 1024 notes in all, shared by all the blocks. When it is full, MEMORY FULL appears.

### The scales

Each loop has its own scale, and each key is the scale's next note.

| On the screen | Scale |
|---|---|
| 24 | Quarter tones (the initial one) |
| 12 | Semitones, like a piano |
| MAJ, MIN, HARM | Major, minor, harmonic minor |
| DOR, PHRY, MIX | Dorian, Phrygian, Mixolydian |
| PEN, MPEN, BLUES | Major pentatonic, minor pentatonic, blues |
| RAST, BAYATI, HIJAZ, SABA, SIKAH | Scales of the Arab tradition |
| PELOG, SLEND | Pelog and Slendro, from the gamelan |
| BOHL | Bohlen-Pierce |

From 24, KNOB 1 to the left leads to 12 and the classic scales, to the right to the other scales. The classic scales begin on C: for another key use **KEY** on GLO.

After recording, the scale can no longer change: clear the loop first. **SEL** held raises by a quarter tone the notes that begin while you hold it, whether played by you or by the loop.

## NOTES: note by note {.pagina}

![A selected note](img/notes.png) ![While recording](img/notes-rec.png)

Press **SEQ** a second time. The page shows the loop one bar at a time; the strip at the top shows all the bars. Bars longer than 8/4 are split into 4/4 pieces.

| Knob | What it does |
|---|---|
| KNOB 1 **STEP** | Goes from place to place and from note to note |
| KNOB 2 **MOVE** | Moves the note earlier or later |
| KNOB 3 **PITCH** | Changes the note along the scale. A + means a quarter tone higher |
| KNOB 4 **LEN** | Changes the length. OFF removes the note; on an empty place it creates one |

- You can edit while the music plays, but not while recording.
- Until you touch KNOB 1 the view follows the music. To make it follow again, press SEQ twice.
- If you remove a note by mistake, turn LEN back up at once in the same place: it returns.
- To add a note on top of another one (a chord), use REC.
- To see the notes while you record, open NOTES and then press REC.
- Klek's hits can be looked at, not edited.

## Klek {.pagina}

![Klek and the Klekiness](img/klek.png)

Klek comes in when the first loop is closed. He divides the bar into groups of two and three: 7/8 becomes 2+2+3. With two loops or more he builds up to the Punto and marks it.

**ALGORITHM** sets the Klekiness. At 0 almost only the kicks are left; at 50 he keeps plain time; at 100 he does everything he can. The parts come in little by little. In a piece each block begins with its own Klekiness: you set it on the SONG page.

To silence him, turn his volume down on HOME, KNOB 4.

## Playing live

- **Taglio (ARP held).** Only the first loop is left. When you let go, the others come back one at a time.
- **Storto (LFO).** Each tap shifts Klek's accents from the next bar on: 2+2+3 becomes 3+2+2, then 2+3+2. Then they are straight again.
- **Mantra (ENV).** At each repeat a loop changes one small thing: a note is silent, jumps an octave or trades places with its neighbour. At the Punto everything is back as it was. The recorded notes do not change. If the Punto is very close, the return comes after about eight repeats.

### FX: the keyboard becomes effects

![FX](img/perform.png)

Tap **FX** to go in and out, or hold it. Each key is an effect on the whole sound while you hold it; the screen tells which key does what.

| Keys | Effects, from left to right |
|---|---|
| White | LOOP 1/4, 1/8, 1/16, 1/32, STUTTER, REVERSE, STOP, HALF, LOW PASS, HIGH PASS, PHONE, CRUSH, ALIAS, GATE, ECHO, WOBBLE |
| Black | KILL LOW, KILL MID, KILL HI, REWIND, OCT UP, FLANGE, PAN, FREEZE, 1/8T, MONO, FADE |

The knobs set the delay (DELAY, REPEATS) and the reverb (ROOM, TONE).

## The sound {.pagina}

![SOUND](img/sound.png) ![SHAPE](img/shape.png) ![EFFECTS](img/effects.png)

**PRESETS** changes the selected track's sound:

| Track | Sounds |
|---|---|
| 1 BASS | Tight Bass, Solid Bass, Rubber Bass, Clavinet, Molten, Growl, Shred, Quake |
| 2 LEAD | Elec. Guitar, Dirty Guitar, Synth Lead 1, Dirty Lead, Sync Lead, Theremin, Fuzz, Glitch, Chaos, Leap |
| 3 SPEC | Data Storm, Metal, Noise, Clang, Laser FX, Coin Pluck, Reed Organ, Harpsicrud |
| K KLEK | 808, 909, Analog, SID Digi, CR-78, FM |

**EDIT** shapes it, one page after the other:

- **SOUND**: four controls of that sound's own, with a drawing that shows what they change. Klek does not have it.
- **SHAPE**: CUTOFF and RESO for the filter, ATK and REL for the attack and the tail.
- **EFFECTS**: FUZZ, DELAY, REVERB and CHOR for that track.

### SOUND: what the knobs do

![Elec. Guitar](img/sound-cz.png) ![Rubber Bass](img/sound-sid.png) ![Tight Bass](img/sound-prophet.png) ![Solid Bass](img/sound-fm.png)

| Sounds | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| Elec. Guitar, Dirty Guitar, Synth Lead 1, Clang | **BRIGHT** brightness | **MOVE** the sound moves by itself | **DETUNE** a second voice, out of tune | **LEN** length |
| Rubber Bass, Sync Lead, Data Storm, Laser FX, Coin Pluck | **WAVE** shape: TRI, SAW, PULSE, NOISE | **WIDTH** from nasal to full | **RESO** the sound whistles | **DRIVE** distortion |
| Tight Bass, Dirty Lead, Reed Organ, Harpsicrud | **WIDTH A** from nasal to full, first oscillator | **WIDTH B** the same, second oscillator | **MIX** more of one or of the other | **TUNE** the second one's pitch |
| Solid Bass, Clavinet | **FEED** rougher | **DEPTH** more metallic | **RATIO** from warm to bell | **DETUNE** wider |

The sounds from Molten to Quake, from Theremin to Leap, Metal and Noise have four controls of their own. On Glitch, **SHAKE** sets how many steps of the pattern jump an octave or are cut in two: at 0 the note stays still.

If a knob's name is dim, it does nothing to that sound. For example, WIDTH only works with WAVE on PULSE.

## GLO: general settings

![GLOBAL](img/global.png) ![LOOK](img/look.png)

| GLOBAL page | What it does |
|---|---|
| KNOB 1 **QUANT** | Puts the three loops in time: OFF, 1/16, 1/8 and the triplets 1/16T and 1/8T |
| KNOB 2 **SWING** | How much the rhythm swings, from 0 to 100 |
| KNOB 3 **KEY** | The key of loops and keyboard: a note, from G to F#. C is where it begins |
| KNOB 4 **BPM** | The tempo |

QUANT only changes what you hear: the notes stay recorded as you played them, and with OFF they go back to their place.

| LOOK page | What it does |
|---|---|
| KNOB 1 **THEME** | The screen's colours |
| KNOB 2 **TOY** | A secret. It is up to you to find where it hides |
| KNOB 3 **LIGHTS** | OFF all dark, ACTIVE keyboard and active buttons, ON all lit |

**GLO held** shows the battery, from BATTERY 0/3 to 3/3, or USB POWER.

### The themes

![GOLD](img/tema-gold.png) ![VAPOR](img/tema-vapor.png) ![LAVA](img/tema-lava.png)
![ABYSS](img/tema-abyss.png) ![POCKET](img/tema-pocket.png) ![PAPER](img/tema-paper.png)

## SONG: a piece made of blocks {.pagina}

![A new block](img/song-nuovo.png) ![Two blocks](img/song.png)

A piece has up to eight blocks, from A to H. Each block has its own three loops with their lengths and scales, its own Storto and its own Klekiness. Sounds, volumes, effects and BPM are shared by all.

| Knob | What it does |
|---|---|
| KNOB 1 **BLOCK** | Chooses the block; the last one, **+**, creates a new one |
| KNOB 2 **PUNTI** | How many Punti the block lasts. As you turn, the seconds appear at the top right |
| KNOB 3 **KLEK** | The Klekiness the block begins with, from 0 to 100 |
| KNOB 3 **FROM** | Only on **+**: empty block or copy |
| KNOB 4 **ACTIVE** | Whether SONG plays it or skips it |

- **Creating**: go to **+** and press SAVE.
- **Changing block**: when stopped it opens at once. While playing, SAVE launches it at the next Punto; pressing again cancels.
- **Letting the piece run**: hold **PLAY**. The note at the top turns yellow and the blocks follow one another, then start again. The music never stops.

**ALGORITHM** changes the Klekiness live only: another block brings its own level, the same block repeating keeps the live one. A copy takes the copied block's level, an empty block begins at 50.

A block cannot be deleted: you can empty it (REC held for 5 seconds) or switch it off with KNOB 4. An empty block cannot be launched while the music plays.

## A MIDI keyboard {.pagina}

Connect the keyboard's MIDI output to the FM-1's MIDI input.

- **Keys**: they play the track chosen with **SELECT**, in the loop's scale, and are recorded. Any channel will do, except 10.
- **Pads**: on channel 10 they always play Klek. He stops while you play and comes back by himself at the next bar. The pads are not recorded.
- **Knobs**: eight, from CC 21 to CC 28, on any channel.

| CC | Knob of the FM-1 |
|---|---|
| 21 | MASTER |
| 22 | SELECT |
| 23 | PRESETS |
| 24 | ALGORITHM |
| 25, 26, 27, 28 | KNOB 1, 2, 3, 4 |

KNOB 1–4 follow the open page, like the real ones. The first touch changes nothing: from there the value moves with the knob and reaches both ends together with it. The synth's own MASTER stays the loudest: from here you can only lower it.

### Launchkey Mini MK4

1. In Novation Components import **PUNTO-1-Launchkey-Mini-MK4.syx** as a Custom Mode for the knobs and send it to the keyboard.
2. On the keyboard choose that Custom Mode for the knobs and **Drum** mode for the pads.

## Saving {.pagina}

Stop the music and hold **SAVE** for one second: blocks, sounds and settings are saved. At the next power-on you find everything again. There is only one memory: each time it replaces what was there before.

## Installing and recovering

1. **Make a backup** of your FM-1 before installing.
2. Charge the battery and connect the synth with a USB data cable.
3. Install the file **PUNTO-1-v0.6.fwsc** with your update program, for example FM-SWITCH. The program may call it FM-1_900, like Melodee.
4. Do not unplug the cable or switch off until it has finished.

> **If something goes wrong:** switch off, hold **OCT−** alone and switch on again. The synth goes into update mode and you can install a firmware again.

PUNTO-1 comes without warranty: you install it at your own risk.

## Changelog

### 0.6

- Every sound of BASS, LEAD and SPEC has the SOUND page, with four controls and a drawing.
- Elec. Guitar and Dirty Guitar stop when you let the key go.
- Glitch keeps time with the BPM.
- New in SPEC: Clang, Laser FX, Coin Pluck. Busted Dusted, Static and Void stay only in music already saved.
- KEY is a note.

### 0.5.2

- A MIDI keyboard plays the track chosen with SELECT, its pads play Klek.
- The eight knobs of a MIDI controller move the FM-1's.
- A ready-made layout for the Novation Launchkey Mini MK4.

### 0.5.1

- Nine classic scales, besides the microtonal ones.
- Each block of the piece has its own Klekiness, on KNOB 3 of the SONG page.
- The block's seconds are shown at the top right.

### 0.5

- New NOTES page: the loop note by note, even while it plays.
- The notes appear as you record them.
- Two equal notes in the same place sound only once.
- More contrast in the VAPOR, LAVA, ABYSS, POCKET and PAPER themes.

### 0.4.2

- QUANT: quantization on playback only, with triplets.
- LIGHTS moves to the LOOK page.

### 0.4.1

- After the first trial on the synth: lights OFF, ACTIVE and ON.
- The click follows the MASTER volume.
- REC goes on until you press it again or change page.
- EDIT shows the track's number and name.

### 0.4

- SONG: up to eight blocks, launched on the Punto or automatically.
- New row of icons, with the block's letter.
- Six bugs fixed.

### 0.3

- A scale for each loop, quarter tones to begin with.
- Every page has a name.

### 0.2

- GLO held shows the battery.
- MEMORY FULL notice and nine fixes.

### 0.1

- First version: three loops, the Punto, Klek, Taglio, Storto, Mantra, FX and six themes.

## Credits {.pagina}

**PUNTO-1** · by Kir. Licence GPL-3.0-only, no warranty.

PUNTO-1 is a modified **Melodee 1.6.1**. © 2026 Kerem Kilic, Ellic Studio, GPL-3.0. github.com/keremimo/melodee

Melodee is in turn a modified **Felucca**. Leo Kuroshita (@kurogedelic), Hügelton Instruments, GPL-3.0. github.com/hugelton/Felucca

| Part | Authors and licence |
|---|---|
| H1 (Molten, Theremin, Void and the others) | Jake Handy, MIT |
| OPTIMIST, BLE MIDI | w0ts and contributors, GPL-3.0-only |
| CrispyZebra, waveforms | Leo Kuroshita, GPL-3.0 |
| Klattsch, voice | Tony Gies, MIT |
| DaisySP | Electrosmith, Emilie Gillet, MIT |
| uPD933, CZ | Devin Acker, BSD-3-Clause |
| Dexed and msfa, FM | Pascal Gauthier, GPL-3.0; Google Inc., Apache-2.0 |
| reSID | Dag Lem, GPL-2.0-or-later |
| Rings | Emilie Gillet, MIT |
| Rubik, the typeface | The Rubik Project Authors, SIL OFL 1.1 |
| VSCO-2 CE and VCSL, samples | Versilian Studios, CC0 1.0 |

Voice research: Dennis H. Klatt (1980); Hillenbrand, Getty, Clark and Wheeler (1995).

The list is also on the instrument, at GLO's third tap. M-VAVE and FM-1 are trademarks of their respective owners.
