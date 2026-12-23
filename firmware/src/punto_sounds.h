/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the sounds PRESETS goes through, a short list per track: loop 1 bass and rhythm, 2 lead, 3 special, Klek's
 * kits. gain: 64 as it is; they are levelled to be about as loud as each other (tests/punto_sound_test.c).
 * fuzz: where the sound sets the track's FUZZ. kit: a kit of our own, on the one that its preset loads. */
#include "punto_sound.h"
#define PL_MAX 10u
typedef struct {
    int8_t e[7];                                 /* TUNE TONE DECY SNAP ACC KICK DRV */
    drum_patch_t drum;                           /* each drum's PITCH, DECAY, TONE (the snare's: SNAPPY), and how much softer */
} punto_kit_t;
typedef struct { const char *name; uint8_t engine, preset, gain, fuzz; const punto_kit_t *kit; } punto_sound_t;
/* Analogica: the 808's circuits as an older, plainer box: a short dry kick with its attack, darker metal, all of it
 * driven a little */
static const punto_kit_t PUNTO_ANALOG = {{70, 52, 40, 48, 100, 0, 44}, {{
    [D9_BD] = {3, 0, 0, 0}, [D9_SD] = {-3, 0, -10, 0}, [D9_LT] = {-3, 0, -14, 0}, [D9_MT] = {-3, 0, -14, 0}, [D9_HT] = {-3, 0, -14, 0},
    [D9_CP] = {0, 0, -20, 0}, [D9_CH] = {0, 0, -34, 0}, [D9_OH] = {0, -20, -34, 0}, [D9_CR] = {0, -16, -34, 0}, [D9_RD] = {0, -16, -34, 0}}}};
static const punto_sound_t PUNTO_SOUND[NPART][PL_MAX] = {
    {{"Tight Bass", ENGI_PROPHET, 151, 14}, {"Solid Bass", ENGI_FM6, 10, 92}, {"Rubber Bass", 3, 2, 92}, {"Clavinet", ENGI_FM6, 13, 55},
     {"Molten", ENGI_H1, 0, 42}, {"Growl", ENGI_H1, 1, 54}, {"Shred", ENGI_H1, 2, 79}, {"Quake", ENGI_H1, 3, 40}},
    {{"Elec. Guitar", ENGI_CZ, 11, 48}, {"Dirty Guitar", ENGI_CZ, 11, 50, 60},
     {"Synth Lead 1", ENGI_CZ, 52, 60}, {"Dirty Lead", ENGI_PROPHET, 88, 42}, {"Sync Lead", 3, 10, 61}, {"Theremin", ENGI_H1, 4, 48},
     {"Fuzz", ENGI_H1, 5, 44}, {"Glitch", ENGI_H1, 6, 40}, {"Chaos", ENGI_H1, 7, 40}, {"Leap", ENGI_H1, 8, 36}},
    {{"Reed Organ", ENGI_PROPHET, 175, 48}, {"Harpsicrud", ENGI_PROPHET, 106, 94}, {"Busted and Dusted", ENGI_PROPHET, 149, 84}, {"Data Storm", 3, 31, 92},
     {"Static", ENGI_H1, 10, 110}, {"Void", ENGI_H1, 11, 60}, {"Metal", ENGI_H1, 12, 46}, {"Noise", ENGI_H1, 13, 76}},
    {{"808", ENGI_DRUM, 0, 64}, {"909", ENGI_DRUM, 1, 58}, {"Analogica", ENGI_DRUM, 0, 86, 0, &PUNTO_ANALOG}, {"SID Digi", ENGI_DRUM, 3, 84},
     {"CR-78", ENGI_DRUM, 4, 90}, {"FM", ENGI_DRUM, 5, 62}},
};
static uint32_t punto_sounds(uint32_t t) { uint32_t n = 0; while (n < PL_MAX && PUNTO_SOUND[t][n].name) n++; return n; }
/* once a track has the sound's preset: what the list adds to it. was: the sound it had (0: none) */
static void punto_dress(uint32_t p, const punto_sound_t *s, const punto_sound_t *was)
{
    track_t *t = &trk[p];
    /* a sound that stacks its voices (UNISON) plays with one: five a note would take them from the other loops, and its
     * level would hang on how many are free */
    if (t->p[P_VOICE] == V_UNISON) t->p[P_VOICE] = V_LEGATO;
    /* the FUZZ is the sound's until the player moves it: then it is theirs, on every sound */
    if (psnd.v[p][PS_FUZZ] == (was ? was->fuzz : 0u)) psnd.v[p][PS_FUZZ] = s->fuzz;
    if (s->engine == ENGI_DRUM) {
        if (s->kit) for (uint32_t i = 0; i < 7u; i++) t->p[P_E1 + i] = s->kit->e[i];
        *drum_patch_of(p) = s->kit ? s->kit->drum : drum_patch_none;
    }
}
