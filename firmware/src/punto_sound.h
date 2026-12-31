/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: a track's sound and effects (EDIT) and what the shared ones are like (FX).
 *
 * Every knob is 0..100 and works the same on every engine, FM6 and CZ-1 (which have no filter) and Klek included:
 *   CUT, RES        a low-pass on the whole track (100, 0: not there, bit-identical)
 *   ATK             the notes swell in, 0 (their own attack) to 2 s
 *   REL             0: the sound's own release, else 1..100 from short to long (Melodee's NOTE TAIL)
 *   FUZZ            the track's own, before the filter
 *   DELAY, REVERB, CHORUS   how much of the track goes to each: one of each, shared (Melodee's three SPLIT buses)
 * A shared effect runs while a track sends to it and for some seconds after (its tail); then it costs nothing. */
#ifndef PUNTO_SOUND_H
#define PUNTO_SOUND_H
enum { PS_CUT, PS_RES, PS_ATK, PS_REL, PS_FUZZ, PS_DELAY, PS_REVERB, PS_CHORUS, PS_N };
enum { PB_CHORUS, PB_DELAY, PB_REVERB };         /* the buses: Melodee's slots 1..3 */
enum { PM_TIME, PM_REPEAT, PM_SIZE, PM_TONE, PM_N };   /* the shared effects' knobs (FX) */
#define PD_DIVS 6u                               /* the delay's times, in a quarter's twelfths */
static const uint8_t PD_TWELFTHS[PD_DIVS] = {3, 4, 6, 8, 9, 12};   /* 1/16 1/8T 1/8 1/4T 1/8. 1/4 */
#define PD_LEN 8192u                             /* its line: 0.74 s at a quarter of the rate, mono, 16 KiB */
static struct {
    volatile uint8_t v[NPART][PS_N];             /* 0..100 */
    volatile int8_t own[NPART][4];               /* the sound's own knobs (punto_own.h) */
    volatile uint8_t m[PM_N];                    /* PM_TIME 0..PD_DIVS-1, the others 0..100 */
    volatile uint8_t trim[NPART];                /* the sound's level, 64: as it is (punto_sounds.h) */
    uint16_t tail[3];                            /* blocks a bus still runs */
    int16_t cut[NPART];                          /* the cutoff now (0..127 << 8), gliding */
    float f[NPART][4];                           /* the filter: the middle's and the sides' states */
    int32_t hp[NPART], lp[NPART], dc[NPART];     /* the fuzz's */
    float in[NPART], out[NPART], gain[NPART];    /* .. its peaks before and after, and what evens them out */
} psnd = {.trim = {64, 64, 64, 64}, .v = {{100}, {100}, {100}, {100}}, .m = {4, 40, 60, 60}, .cut = {127 << 8, 127 << 8, 127 << 8, 127 << 8}};
/* the voices' (in the pool: the fixed RAM is nearly full) */
static struct {
    uint8_t trim[NPART][NVOICE];                 /* the sound's level, from the attack: a sound going away keeps its own */
    int16_t rise[NPART][NVOICE];                 /* the attack, Q15 */
} pvox __attribute__((section(".pool")));
/* the key: semitones, -12..12, for all that the loops and the keyboard begin from now on; not Klek */
#define PK_LOW (-5)                              /* KEY is a note: G below C .. F# above it, each once */
#define PK_HIGH 6
static volatile int8_t punto_key;
/* quarter tones above its key at which a track last began each note (SEL; a recorded note keeps its own) */
static uint8_t punto_quarter[NPART][128] __attribute__((section(".pool")));
/* Mantra (punto_mantra.c): what recorded note i plays instead of itself; 0: itself */
#define PD_ON 0x8000u
#define PD_SILENT 0xC000u
#define PD_QUARTER 0x80u                         /* .. a quarter tone up; the low seven bits: the note */
static uint16_t punto_drift[RECORD_MAX] __attribute__((section(".pool")));
/* voice.c: voice i of part p starts from silence; its gain over this block's end */
static inline void punto_trim_from(uint32_t p, uint32_t i) { if (p < NPART) pvox.trim[p][i] = psnd.trim[p]; }
static inline void punto_rise_from(uint32_t p, uint32_t i) { if (p < NPART) pvox.rise[p][i] = 0; }
static int32_t punto_rise(uint32_t p, uint32_t i, int32_t amp)
{
    uint32_t a = psnd.v[p][PS_ATK];
    int32_t r = pvox.rise[p][i];
    if (r >= 32767) return amp;
    /* a^2 / 5 ms: 100: 2 s. A block is CTL samples */
    r = a ? r + 1 + (int32_t)(32767u * 5u * CTL / (FS / 1000u) / (a * a)) : 32767;
    if (r > 32767) r = 32767;
    pvox.rise[p][i] = (int16_t)r;
    return (amp * r) >> 15;
}
#endif
