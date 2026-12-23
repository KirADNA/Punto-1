/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the sounds PRESETS goes through, a short list per track: loop 1 bass and rhythm, 2 lead, 3 special, Klek's
 * kits. gain: 64 as it is; they are levelled to be about as loud as each other (tests/punto_sound_test.c). */
#define PL_MAX 8u
typedef struct { const char *name; uint8_t engine, preset, gain; } punto_sound_t;
static const punto_sound_t PUNTO_SOUND[NPART][PL_MAX] = {
    {{"Tight Bass", ENGI_PROPHET, 151, 14}, {"Solid Bass", ENGI_FM6, 10, 92}, {"Rubber Bass", 3, 2, 92}, {"Clavinet", ENGI_FM6, 13, 55},
     {"Molten", ENGI_H1, 0, 42}, {"Growl", ENGI_H1, 1, 54}, {"Shred", ENGI_H1, 2, 79}, {"Quake", ENGI_H1, 3, 40}},
    {{"Synth Lead 1", ENGI_CZ, 52, 60}, {"Dirty Lead", ENGI_PROPHET, 88, 42}, {"Sync Lead", 3, 10, 61}, {"Theremin", ENGI_H1, 4, 48},
     {"Fuzz", ENGI_H1, 5, 44}, {"Glitch", ENGI_H1, 6, 40}, {"Chaos", ENGI_H1, 7, 40}, {"Leap", ENGI_H1, 8, 36}},
    {{"Old String Machine", ENGI_PROPHET, 129, 19}, {"Busted and Dusted", ENGI_PROPHET, 149, 84}, {"Robot Hamsters", ENGI_PROPHET, 64, 80},
     {"Seance", ENGI_H1, 9, 54}, {"Static", ENGI_H1, 10, 110}, {"Void", ENGI_H1, 11, 60}, {"Metal", ENGI_H1, 12, 46}, {"Noise", ENGI_H1, 13, 76}},
    {{"808", ENGI_DRUM, 0, 64}, {"909", ENGI_DRUM, 1, 58}, {"SID", ENGI_DRUM, 2, 160}, {"SID Digi", ENGI_DRUM, 3, 84},
     {"CR-78", ENGI_DRUM, 4, 90}, {"FM", ENGI_DRUM, 5, 62}},
};
static uint32_t punto_sounds(uint32_t t) { uint32_t n = 0; while (n < PL_MAX && PUNTO_SOUND[t][n].name) n++; return n; }
/* a sound that stacks its voices (UNISON) plays with one: five a note would take them from the other loops, and its
 * level would hang on how many are free */
static void punto_one_voice(track_t *t) { if (t->p[P_VOICE] == V_UNISON) t->p[P_VOICE] = V_LEGATO; }
