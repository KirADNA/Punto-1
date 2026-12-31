/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: a track's sound and effects (firmware/src/punto_sound.c) on every engine, their memory and cost. */
#define MELODEE_PUNTO 1
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <math.h>
#include <time.h>
#ifdef __APPLE__                                 /* instructions, not time: the same at every run */
#include <libproc.h>
#include <sys/resource.h>
#include <unistd.h>
static double spent(void) { struct rusage_info_v4 r; proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&r); return (double)r.ri_instructions; }
#else
static double spent(void) { return (double)clock(); }
#endif
static int check(const char *what, int ok) { printf("punto sound: %-80s %s\n", what, ok ? "ok" : "FAIL"); return ok ? 0 : 1; }
static float pcm[FS * 8];
static uint32_t npcm;
/* the engine with the sound a track has at power-on (SID: its second) */
static void sound(uint32_t t, uint32_t engine)
{
    uint32_t pi = 1;
    for (uint32_t k = 0; k < NPART; k++) if (trk_def_engine(k) == engine) pi = trk_def_preset(k);
    host_preset(&trk[t], engine, pi);
}
static void reset(uint32_t engine)
{
    static const __typeof__(psnd) clean = {.trim = {64, 64, 64, 64}, .v = {{100}, {100}, {100}, {100}}, .m = {4, 40, 60, 60}, .cut = {127 << 8, 127 << 8, 127 << 8, 127 << 8}};
    host_tracks_init();
    memset(&punto.loop, 0, sizeof punto.loop);
    for (uint32_t k = 0; k < NLOOP; k++) punto.loop[k].len = 8, punto.loop[k].div = 1;
    song.g[G_BPM] = 120;
    sound(0, engine);
    int32_t o[2 * CTL];
    memset(&psnd, 0, sizeof psnd);
    for (uint32_t i = 0; i < NPART; i++) psnd.v[i][PS_CUT] = 100, psnd.trim[i] = 64;
    for (uint32_t i = 0; i < 200; i++) mix_block(o, CTL);
    fx_clear_all();
    memcpy(&psnd, &clean, sizeof psnd);
    for (uint32_t i = 0; i < 200; i++) mix_block(o, CTL);
    npcm = 0;
}
/* most tests want a loop of one pass: REC again as soon as it has gone round (0: nobody presses it) */
static int one_pass = 1;
static void close_pass(void)
{
    static uint8_t was_[NLOOP];
    for (uint32_t k = 0; k < NLOOP; k++) {
        if (one_pass && was_[k] == PT_REC && punto.loop[k].state == PT_DUB) punto_disarm(k);
        was_[k] = punto.loop[k].state;
    }
}
static void run(double s)
{
    for (uint32_t k = 0; k < (uint32_t)(s * FS); k += CTL) {
        int32_t o[2 * CTL];
        mix_block(o, CTL);
        close_pass();
        for (uint32_t i = 0; i < CTL && npcm < NELEM(pcm); i++) pcm[npcm++] = (float)o[2 * i];
    }
}
static double level(double from, double to)
{
    double e = 0; uint32_t a = (uint32_t)(from * FS), b = (uint32_t)(to * FS), i;
    for (i = a; i < b; i++) e += (double)pcm[i] * pcm[i];
    return sqrt(e / (b - a));
}
static double treble(double from, double to)     /* how much of it is high: the differences' share */
{
    double e = 0, d = 0; uint32_t a = (uint32_t)(from * FS), b = (uint32_t)(to * FS), i;
    for (i = a + 1; i < b; i++) { e += (double)pcm[i] * pcm[i]; d += (double)(pcm[i] - pcm[i - 1]) * (pcm[i] - pcm[i - 1]); }
    return e > 0 ? sqrt(d / e) : 0;
}
static double peak(void) { double p = 0; for (uint32_t i = 0; i < npcm; i++) p = fmax(p, fabs(pcm[i])); return p; }
static void play(uint32_t engine, uint32_t what, int v, uint32_t note, double held, double after)
{
    reset(engine);
    if (what < PS_N) psnd.v[0][what] = (uint8_t)v;
    run(0.2); npcm = 0;
    input_on(&trk[0], note, 100); run(held); input_off(&trk[0], note); run(after);
}
static int test_engines(void)
{
    static const struct { uint32_t e; const char *name; } E[] = {{ENGI_PROPHET, "Prophet"}, {ENGI_FM6, "FM6"}, {ENGI_CZ, "CZ-1"}, {3, "SID"}};
    int bad = 0;
    char b[100];
    for (uint32_t k = 0; k < NELEM(E); k++) {
        uint32_t e = E[k].e;
        play(e, PS_N, 0, 57, 1, 1);
        double body = level(0.02, 0.5), late = level(0.4, 0.9), hi = treble(0.1, 0.9), pk = peak();
        play(e, PS_CUT, 30, 57, 1, 1);
        double dark = treble(0.1, 0.9), dl = level(0.1, 0.9);
        play(e, PS_CUT, 0, 57, 1, 1);
        double shut = level(0.1, 0.9);
        snprintf(b, sizeof b, "%s: CUT darkens it (%.3f -> %.3f)", E[k].name, hi, dark);
        bad += check(b, (dark < hi * 0.8 || shut < body * 0.4) && dl > 0 && shut < late);
        play(e, PS_ATK, 80, 57, 1.6, 0.5);
        double slow0 = level(0.02, 0.15), slow1 = level(1.3, 1.55);
        play(e, PS_N, 0, 57, 1.6, 0.5);
        snprintf(b, sizeof b, "%s: ATK swells", E[k].name);
        bad += check(b, slow0 < level(0.02, 0.15) * 0.3 && slow1 > level(1.3, 1.55) * 0.7);
        play(e, PS_REL, 5, 57, 0.5, 2.5);
        double sh = level(0.7, 1.5);
        play(e, PS_REL, 90, 57, 0.5, 2.5);
        double lg = level(0.7, 1.5);
        snprintf(b, sizeof b, "%s: REL short and long (%.0f, %.0f)", E[k].name, sh, lg);
        bad += check(b, lg > 20 * (sh + 1) || (lg > 4 * (sh + 1) && late < body * 0.5));
        play(e, PS_FUZZ, 70, 57, 1, 1);
        double fl = level(0.02, 0.5);
        snprintf(b, sizeof b, "%s: FUZZ, no louder than twice (%.2f)", E[k].name, fl / body);
        bad += check(b, fl > body * 0.4 && fl < body * 2.2 && fabs(treble(0.1, 0.9) / hi - 1) > 0.1);
        play(e, PS_RES, 100, 57, 1, 1);
        snprintf(b, sizeof b, "%s: RES full, bounded", E[k].name);
        bad += check(b, peak() < 8 * pk && peak() > 0);
    }
    return bad;
}
static uint32_t crc(void) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < npcm; i++) h = (h ^ (uint32_t)(int32_t)pcm[i]) * 16777619u; return h; }
static int test_off(void)
{
    int32_t a[CTL], b[CTL];
    play(ENGI_FM6, PS_N, 0, 57, 0.5, 0.5);
    for (uint32_t i = 0; i < CTL; i++) a[i] = b[i] = (int32_t)(i * 7919u % 60001u) - 30000;
    punto_track_fx(0, a, b, CTL);
    return check("all at their defaults: bit-identical, nothing allocated", !memcmp(a, b, sizeof a) && a[1] == 7919 - 30000 && !resource[RES_FX0].size &&
                 !resource[RES_FX0 + 1].size && !resource[RES_FX0 + 2].size && !trk[0].p[P_FXTYPE]);
}
static int test_delay(void)
{
    int bad = 0;
    reset(ENGI_FM6);
    psnd.v[0][PS_DELAY] = 100; psnd.v[0][PS_REL] = 1; psnd.m[PM_TIME] = 2;      /* 1/8 at 120: 0.25 s */
    run(0.3); npcm = 0;
    input_on(&trk[0], 69, 110); run(0.05); input_off(&trk[0], 69); run(3);
    double e1 = level(0.25, 0.32), gap = level(0.17, 0.235), e2 = level(0.5, 0.57), e3 = level(0.75, 0.82);
    printf("punto sound: delay, levels: dry %.0f gap %.0f, repeats %.0f %.0f %.0f\n", level(0, 0.06), gap, e1, e2, e3);
    bad += check("DELAY 1/8 at 120: a repeat every 0.25 s, each softer", e1 > 5 * gap && e2 < e1 * 0.7 && e3 < e2 && e3 > 0);
    reset(ENGI_FM6);
    psnd.v[0][PS_DELAY] = 100; psnd.v[0][PS_REL] = 1; psnd.m[PM_TIME] = 5; psnd.m[PM_REPEAT] = 100; song.g[G_BPM] = 40;
    run(0.3); npcm = 0;
    input_on(&trk[0], 69, 110); run(0.05); input_off(&trk[0], 69); run(6);
    bad += check(".. a time too long for its memory: half of it, still in time (0.375 for 1.5)", level(0.375, 0.44) > 5 * level(0.29, 0.36) && peak() < 8388608);
    psnd.v[0][PS_DELAY] = 0; run(9);
    int tail = resource[RES_FX0 + PB_DELAY].size != 0;
    run(3);
    bad += check(".. its tail outlives the send, then the memory is free", tail && !resource[RES_FX0 + PB_DELAY].size);
    return bad;
}
static double tail_at(int size)
{
    reset(ENGI_FM6);
    psnd.v[0][PS_REL] = 1; psnd.v[0][PS_REVERB] = 100; psnd.m[PM_SIZE] = (uint8_t)size;
    run(0.2); npcm = 0; input_on(&trk[0], 69, 100); run(0.3); input_off(&trk[0], 69); run(1.3);
    return level(0.8, 1.6);
}
static int test_shared(void)
{
    int bad = 0;
    play(ENGI_FM6, PS_REL, 1, 69, 0.3, 2);
    double dry = level(0.8, 1.6);
    double small, large;
    small = tail_at(0); large = tail_at(100);
    printf("punto sound: reverb, 0.5 s after a note: %.0f at SIZE 0, %.0f at 100\n", small, large);
    bad += check("REVERB: a tail, from short to long", dry < 1 && small > 1 && large > 20 * small);
    play(ENGI_FM6, PS_N, 0, 69, 0.5, 0.5); uint32_t a = crc();
    play(ENGI_FM6, PS_CHORUS, 100, 69, 0.5, 0.5);
    bad += check("CHORUS: heard", a != crc() && peak() > 0);
    reset(ENGI_PROPHET);
    sound(KLEK, ENGI_DRUM);
    psnd.v[KLEK][PS_CUT] = 20;
    run(0.2); trk_note_on(&trk[KLEK], 42, 110); run(0.6); npcm = 0; trk_note_on(&trk[KLEK], 42, 110); run(0.3); double hat = level(0, 0.1);
    psnd.v[KLEK][PS_CUT] = 100; run(0.5); npcm = 0; trk_note_on(&trk[KLEK], 42, 110); run(0.3);
    bad += check("Klek too: a closed filter takes the hats", hat < level(0, 0.1) * 0.3);
    return bad;
}
/* the lists on PRESETS: alike in level, in tune, and LAVA's own knobs */
static double pitch(void)                        /* Hz: the first strong peak of the autocorrelation, 0.2 s into it */
{
    double e0 = 0, best = 0;
    uint32_t a = FS / 5, n = FS / 5, at = 1, end = FS / 30;
    for (uint32_t i = 0; i < n; i += 2) e0 += (double)pcm[a + i] * pcm[a + i];
    for (uint32_t l = FS / 1000; l < end; l++) {
        double c = 0, e = 0;
        for (uint32_t i = 0; i < n; i += 2) { c += (double)pcm[a + i] * pcm[a + i + l]; e += (double)pcm[a + i + l] * pcm[a + i + l]; }
        c /= sqrt(e0 * e + 1);
        if (c > best + (end < FS / 30 ? 0 : 0.02)) { best = c; at = l; }
        if (best > 0.9 && end == FS / 30) end = l + l / 8;      /* (there: its top) */
    }
    return (double)FS / at;
}
static void choose_on(uint32_t p, uint32_t t, uint32_t k)
{
    psnd.trim[p] = PUNTO_SOUND[t][k].gain;
    host_preset(&trk[p], PUNTO_SOUND[t][k].engine, PUNTO_SOUND[t][k].preset);
    psnd.v[p][PS_FUZZ] = 0;
    punto_dress(p, &PUNTO_SOUND[t][k], 0);
}
static void choose(uint32_t t, uint32_t k) { choose_on(0, t, k); }
static void h1(uint32_t model)                   /* its preset if it has one, on part 0 */
{
    uint32_t k = 0;
    while (k < NELEM(H1_PRESETS) && H1_PRESETS[k].e[0] != (int8_t)model) k++;
    host_preset(&trk[0], ENGI_H1, k < NELEM(H1_PRESETS) ? k : 0);
    trk[0].p[P_E0] = (int16_t)model;
}
/* a chord held on loop 3, then a bass, a lead, two drums, with the synth's voice budget: the least of its notes left */
static uint32_t chord_left(uint32_t bass, uint32_t lead, uint32_t special)
{
    uint32_t left = 0, b = 0, l = 0;
    int16_t budget = settings_budget;
    settings_budget = 18;
    reset(ENGI_FM6);
    choose_on(0, 0, bass); choose_on(1, 1, lead); choose_on(2, 2, special); sound(KLEK, ENGI_DRUM);
    run(0.1);
    for (uint32_t k = 0; k < 3; k++) input_on(&trk[2], 60 + 4 * k, 100);
    run(0.05);
    input_on(&trk[0], 41, 100); input_on(&trk[1], 74, 100); trk_note_on(&trk[KLEK], 36, 100); trk_note_on(&trk[KLEK], 46, 100);
    run(0.05);
    settings_budget = budget;
    for (uint32_t i = 0; i < NVOICE; i++) {
        left += trk[2].v[i].active && trk[2].v[i].gate;
        b += trk[0].v[i].active; l += trk[1].v[i].active;
    }
    return b == 1 && l == 1 ? left : 0;
}
static int test_lists(void)
{
    static const char *const KNOB[] = {"FOLD", "HEAT", "LEAN", "SUB"};
    int bad = 0, names = 1;
    char b[100];
    double lo = 1e9, hi = 0;
    for (uint32_t t = 0; t < NLOOP; t++) for (uint32_t k = 0; k < punto_sounds(t); k++) {
        reset(ENGI_FM6); choose(t, k); run(0.1); npcm = 0;
        input_on(&trk[0], t ? 60 : 41, 100); run(2);
        double l = fmax(level(0.01, 0.4), level(0.4, 1.9));      /* (some swell in) */
        if (!strcmp(PUNTO_SOUND[t][k].name, "Coin Pluck")) l = level(0.005, 0.1);        /* (it is all there) */
        lo = fmin(lo, l); hi = fmax(hi, l);
        names &= strlen(PUNTO_SOUND[t][k].name) < 24;
    }
    snprintf(b, sizeof b, "PRESETS: %u, %u, %u sounds, %u kits, one level (%.0f..%.0f)", punto_sounds(0), punto_sounds(1), punto_sounds(2), punto_sounds(3), lo, hi);
    bad += check(b, names && punto_sounds(0) == 8 && punto_sounds(1) == 10 && punto_sounds(2) == 8 && punto_sounds(KLEK) == 6 && hi < lo * 1.8);
    /* the guitars stop with the key; Casio's own rang on */
    double rest[3];
    for (uint32_t k = 0; k < 3; k++) {
        reset(ENGI_FM6); choose(1, k & 1u); if (k == 2) host_preset(&trk[0], ENGI_CZ, PUNTO_CZ_GUITAR);
        run(0.1); npcm = 0; input_on(&trk[0], 52, 100); run(1); double on = level(0.05, 0.25);
        input_off(&trk[0], 52); run(0.5); rest[k] = 20 * log10((level(1.06, 1.2) + 1e-3) / on);
    }
    snprintf(b, sizeof b, "the guitars stop with the key (%.0f, %.0f dB; Casio's %.0f)", rest[0], rest[1], rest[2]);
    bad += check(b, rest[0] < -50 && rest[1] < -40 && rest[2] > -25);
    /* GLITCH: the same pattern at every note, in time with the BPM; SHAKE at 0 leaves the note alone */
    int same = 1, turns = 1;
    for (uint32_t bpm = 90; bpm <= 180; bpm += 45) {
        static float first[FS * 2]; uint32_t beat = 60 * FS / bpm, up = 0;
        for (uint32_t k = 0; k < 2; k++) {
            reset(ENGI_FM6); h1(H1_GLITCH); song.g[G_BPM] = (int16_t)bpm; trk[0].p[P_E1] = 0; trk[0].p[P_E4] = 0;
            for (uint32_t n = 0; n < NVOICE; n++) h1_more[0][n].rng = 77 + k * 1000;     /* (chance has no part in it) */
            h1_last[0] = 0; run(0.5); npcm = 0; input_on(&trk[0], 57, 100); run(1.5);
            if (!k) memcpy(first, pcm, sizeof(float) * FS); else for (uint32_t i = 0; i < FS; i++) same &= fabsf(pcm[i] - first[i]) < 300;
        }
        for (uint32_t s = 0; s < 8 && (s + 1) * beat / 4 < FS * 3 / 2; s++) {    /* the sixteenths: which are an octave up */
            uint32_t from = s * beat / 4 + beat / 40, c = 0, n = beat / 10;
            for (uint32_t i = from; i < from + n; i++) c += pcm[i] < 0 && pcm[i + 1] >= 0;
            up = c * (double)FS / n > 330;
            turns &= up == (s == 2 || s == 6);
        }
    }
    bad += check("GLITCH: the same pattern at every note, on the sixteenths of any tempo", same && turns);
    /* the guitars: one sound, the second through the fuzz, which stays the player's once they move it */
    static float clean[FS];
    double dd = 0, ee = 0;
    for (uint32_t k = 0; k < 2; k++) {
        reset(ENGI_FM6); choose(1, k); run(0.1); npcm = 0; input_on(&trk[0], 52, 100); run(1);
        if (!k) memcpy(clean, pcm, sizeof clean);
    }
    for (uint32_t i = 0; i < FS; i++) { dd += (pcm[i] - clean[i]) * (pcm[i] - clean[i]); ee += clean[i] * clean[i]; }
    int own = psnd.v[0][PS_FUZZ] == 60;
    punto_dress(0, &PUNTO_SOUND[1][2], &PUNTO_SOUND[1][1]); own &= psnd.v[0][PS_FUZZ] == 0;
    psnd.v[0][PS_FUZZ] = 30; punto_dress(0, &PUNTO_SOUND[1][1], &PUNTO_SOUND[1][2]); punto_dress(0, &PUNTO_SOUND[1][0], &PUNTO_SOUND[1][1]);
    snprintf(b, sizeof b, "Dirty Guitar is not the clean one (%.2f), its FUZZ goes with it", sqrt(dd / ee));
    bad += check(b, own && psnd.v[0][PS_FUZZ] == 30 && dd > ee * 0.08);
    /* Klek's kits: a beat as loud on each; Analog is not the 808, and leaves nothing on it */
    static float kit[2][FS];
    static const uint8_t HIT[] = {36, 42, 38, 42, 36, 42, 38, 46};
    double klo = 1e9, khi = 0; dd = ee = 0;
    for (uint32_t k = 0; k < punto_sounds(KLEK) + 1; k++) {
        uint32_t what = k < punto_sounds(KLEK) ? k : 0;
        reset(ENGI_FM6); if (what != k) choose_on(KLEK, KLEK, 2);
        choose_on(KLEK, KLEK, what); run(0.1); npcm = 0;
        for (uint32_t i = 0; i < 8; i++) { trk_note_on(&trk[KLEK], HIT[i], 100); run(0.125); }
        double l = level(0, 1); klo = fmin(klo, l); khi = fmax(khi, l);
        if (k == 0 || k == 2) memcpy(kit[k / 2], pcm, sizeof kit[0]);
    }
    for (uint32_t i = 0; i < FS; i++) { dd += (kit[1][i] - kit[0][i]) * (kit[1][i] - kit[0][i]); ee += kit[0][i] * kit[0][i]; }
    snprintf(b, sizeof b, "the kits: one level (%.0f..%.0f), Analog its own (%.2f)", klo, khi, sqrt(dd / ee));
    int8_t left = 0; for (uint32_t i = 0; i < 16; i++) for (uint32_t j = 0; j < 4; j++) left |= drum_patch[KLEK].c[i][j];
    bad += check(b, khi < klo * 1.5 && dd > ee * 0.1 && !left && trk[KLEK].p[P_E7] == 0);
    /* a loud sound follows a soft one's trim only from its own notes on */
    reset(ENGI_FM6); choose(0, 0); run(0.1); input_on(&trk[0], 41, 100); run(0.5); npcm = 0; run(0.05); double was = peak();
    choose(0, 1); npcm = 0; run(0.05);
    snprintf(b, sizeof b, "a sound going away keeps its level (%.0f, %.0f)", was, peak());
    bad += check(b, peak() < was * 1.5);
    for (uint32_t k = 0; k < H1_MODELS; k++) {
        double f[2], top = 0;                    /* (HOOVER swoops up into the note) */
        int heard = 1, free = k == H1_METAL || k == H1_NOISE || k == H1_STATIC;
        double off = k == H1_HOOVER || k == H1_CHAOS ? 0.5 : 0.15;
        for (uint32_t o = 0; o < 2; o++) {
            reset(ENGI_FM6); h1(k);
            if (k < H1_THEREMIN) trk[0].p[P_E4] = 0;
            else if (k < H1_METAL || k >= H1_SEANCE) for (uint32_t i = 0; i < 4; i++) trk[0].p[P_E1 + i] = 0;    /* no slide, no wind */
            else if (k == H1_CHAOS) trk[0].p[P_E2] = 0;
            else if (k == H1_LEAP) trk[0].p[P_E2] = 0;
            for (uint32_t n = 0; n < NVOICE; n++) h1_more[0][n].rng = 1000;     /* (the same chances) */
            h1_last[0] = 0;
            run(0.5); npcm = 0; input_on(&trk[0], 57 + 7 * o, 100); run(0.6);
            f[o] = remainder(12 * log2(pitch() / 440) + 69 - (57 + 7 * o), 12);     /* (HOLLOW and QUAKE have an octave more below) */
        }
        for (uint32_t q = 0; q < 16; q++) {      /* the corners */
            reset(ENGI_FM6); h1(k);
            for (uint32_t i = 0; i < 4; i++) trk[0].p[P_E1 + i] = (q >> i) & 1u ? 100 : 0;
            run(0.3); npcm = 0; input_on(&trk[0], 24 + 6 * q, 127); run(0.4);
            top = fmax(top, peak()); heard &= peak() > 20 || (k < H1_THEREMIN && !(q & 2u));
        }
        snprintf(b, sizeof b, "%s: %s (%+.2f %+.2f), bounded (%.0f)", N_H1_MODEL[k], free ? "no pitch asked" : "in tune", f[0], f[1], top);
        bad += check(b, heard && top < 60000 && (free || (fabs(f[0]) < off && fabs(f[1]) < off)));
    }
    static const uint8_t SHOWN[] = {H1_SHRED, H1_FUZZ, H1_CHAOS, H1_METAL, H1_LEAP, H1_NOISE, H1_SEANCE, H1_VOID};
    for (uint32_t q = 0; q < NELEM(SHOWN); q++) {
        int all = 1;
        char *p = b + snprintf(b, sizeof b, "%s: each knob heard,", N_H1_MODEL[SHOWN[q]]);
        for (uint32_t i = 0; i < 4; i++) {
            static float one[FS];
            double d = 0, e = 0;
            for (uint32_t v = i ? 1 : 0; v < 3; v++) {      /* 10, 10 again (the first knob: the same sound), 90 */
                reset(ENGI_FM6); h1(SHOWN[q]); trk[0].p[P_E1 + i] = (int16_t)(v == 2 ? 90 : 10);
                for (uint32_t n = 0; n < NVOICE; n++) h1_more[0][n].rng = 12345;
                memset(h1_part, 0, sizeof h1_part); h1_last[0] = 45; vage = 0;       /* (the same chances) */
                run(0.5); npcm = 0; input_on(&trk[0], 57, 100); run(1);
                if (v == 1 && !i) for (uint32_t n = 0; n < FS; n++) all &= fabsf(pcm[n] - one[n]) < 200;
                if (v < 2) memcpy(one, pcm, sizeof one);
            }
            for (uint32_t n = 0; n < FS; n++) { d += (pcm[n] - one[n]) * (pcm[n] - one[n]); e += one[n] * one[n]; }
            all &= d > e * 0.02;
            p += snprintf(p, sizeof b - (size_t)(p - b), " %s %.2f", H1_KNOB[h1_synth(SHOWN[q])][i].label, sqrt(d / e));
        }
        bad += check(b, all);
    }
    reset(ENGI_FM6); h1(H1_THEREMIN); trk[0].p[P_E1] = 80; trk[0].p[P_E2] = trk[0].p[P_E4] = 0;
    run(0.5); input_on(&trk[0], 57, 100); run(2.5); npcm = 0; input_on(&trk[0], 69, 100); run(0.5); double early = 12 * log2(pitch() / 440) + 69;
    run(3); npcm = 0; run(0.5); double late = 12 * log2(pitch() / 440) + 69;
    snprintf(b, sizeof b, "SLIDE: from one note to the next (%.1f, then %.1f)", early, late);
    bad += check(b, early > 57.3 && early < 68.5 && fabs(late - 69) < 0.2);
    uint32_t whole = 0, tried = 0, least = 3;
    for (uint32_t i = 0; i < 8; i++) for (uint32_t l = 0; l < punto_sounds(1); l++) for (uint32_t q = 0; q < punto_sounds(2); q++) {
        if (!strcmp(PUNTO_SOUND[2][q].name, "Laser FX")) continue;     /* (one note at a time) */
        uint32_t c = chord_left(i, l, q);
        whole += c == 3; tried++; least = c < least ? c : least;
    }
    snprintf(b, sizeof b, "a chord of three under bass, lead and Klek: whole in %u of %u, else %u", whole, tried, least);
    bad += check(b, whole + 2 >= tried && least >= 2);
    double cost[2];
    for (uint32_t v = 0; v < 2; v++) {
        reset(ENGI_FM6); choose(0, v ? 6 : 0); run(0.2); input_on(&trk[0], 41, 100); run(0.2);
        double c = spent(); run(1); cost[v] = spent() - c;
    }
    printf("punto sound: host work, one note: Tight Bass 100, Shred %.0f\n", 100 * cost[1] / cost[0]);
    return bad;
}
/* SEL */
static int cents(const float *y, uint32_t note)  /* how far from the note, by its first harmonics */
{
    double best = 0; int at = 0;
    for (int c = -20; c <= 80; c += 5) {
        double sum = 0;
        for (int h = 1; h <= 6; h++) {
            double w = 2 * M_PI * 440 * pow(2, ((double)note - 69 + c / 100.0) / 12) * h / FS, k = 2 * cos(w), a = 0, b = 0;
            for (uint32_t i = FS / 10; i < FS; i++) { double s = y[i] + k * a - b; b = a; a = s; }
            sum += a * a + b * b - k * a * b;
        }
        if (sum > best) best = sum, at = c;
    }
    return at;
}
static int test_quarter(void)
{
    int bad = 0;
    char b[100];
    double lo = 9, hi = 0;
    /* the key: every sound five semitones up, by the keyboard's own notes; not Klek */
    int keyed = 1;
    for (uint32_t t = 0; t < NLOOP; t++) for (uint32_t k = 0; k < punto_sounds(t); k++) {
        static float was[FS];
        double n = 0, e = 0, x = 0;
        for (uint32_t q = 0; q < 2; q++) {
            reset(ENGI_FM6); choose(t, k); song.sel = 0; punto_key = q ? 5 : 0; trk_all_off(&trk[0]); trk[0].nmono = trk[0].mono_note = 0;
            memset(h1_more, 0, sizeof h1_more); for (uint32_t i = 0; i < NVOICE; i++) h1_more[0][i].rng = 1000;
            memset(h1_part, 0, sizeof h1_part); h1_last[0] = 0; vage = 0;
            run(0.1); npcm = 0; input_on(&trk[0], q ? 45 : 50, 100); run(1); input_off(&trk[0], q ? 45 : 50);
            if (!q) memcpy(was, pcm, sizeof was);
        }
        for (uint32_t i = 0; i < FS / 2; i++) n += pcm[i] * pcm[i], e += was[i] * was[i], x += pcm[i] * was[i];
        int off = cents(pcm, 50) - cents(was, 50);
        if (x / sqrt(n * e) < 0.9 && (off > 5 || off < -5)) { keyed = 0; printf("  %s: %.2f, %d cents\n", PUNTO_SOUND[t][k].name, x / sqrt(n * e), off); }
    }
    punto_key = 0;
    bad += check("the key: every sound is as if played so many keys higher", keyed);
    punto.sel_mask = 1u << 3;
    trk_all_off(&trk[0]); trk[0].nmono = trk[0].mono_note = 0;      /* (a low note still held would win) */
    for (uint32_t t = 0; t < NLOOP; t++) for (uint32_t k = 0; k < punto_sounds(t); k++) {
        static float one[2][FS];                 /* with SEL; as it is */
        double e[2] = {0}, d[2] = {0}, x[2] = {0}, n = 0;
        for (uint32_t q = 0; q < 3; q++) {       /* .. and with all the synth tuned 50 cents up: the same as SEL */
            reset(ENGI_FM6); choose(t, k); song.sel = 0; song.g[G_TUNE] = q == 2 ? 50 : 0;
            memset(h1_more, 0, sizeof h1_more); for (uint32_t i = 0; i < NVOICE; i++) h1_more[0][i].rng = 1000;
            memset(h1_part, 0, sizeof h1_part); h1_last[0] = 0; vage = 0;
            run(0.1); npcm = 0;
            fm1_in.buttons = (q == 0) << 3; input_on(&trk[0], t ? 57 : 45, 100); fm1_in.buttons = 0;     /* (let go: the note stays) */
            run(1); input_off(&trk[0], t ? 57 : 45);
            if (q < 2) memcpy(one[q], pcm, sizeof one[0]);
        }
        song.g[G_TUNE] = 0;
        for (uint32_t i = 0; i < FS / 2; i++) { n += pcm[i] * pcm[i]; for (uint32_t q = 0; q < 2; q++) e[q] += one[q][i] * one[q][i], x[q] += one[q][i] * pcm[i]; }
        for (uint32_t q = 0; q < 2; q++) d[q] = x[q] / sqrt(e[q] * n);
        if (d[0] < 0.9) {                        /* (the same pitch, in another phase) */
            int up = cents(one[0], t ? 57 : 45) - cents(one[1], t ? 57 : 45);
            if (up >= 45 && up <= 55) continue;
        }
        if (d[0] < 0.9 || d[1] > 0.6) printf("  %s: as tuned up %.2f, as it was %.2f\n", PUNTO_SOUND[t][k].name, d[0], d[1]);
        lo = fmin(lo, d[0]);
        hi = fmax(hi, d[1]);
    }
    snprintf(b, sizeof b, "SEL: a quarter tone up on every sound (as tuned so %.2f.., as before ..%.2f)", lo, hi);
    bad += check(b, lo > 0.9 && hi < 0.6);
    /* in the loop: recorded so, heard so; SEL on a loop that plays; never on the others, nor on Klek */
    reset(ENGI_FM6); choose(0, 1); song.sel = 0; punto.loop[0].len = 4;
    for (uint32_t i = 0; i < NLOOP; i++) punto.loop[i].state = PT_EMPTY;
    punto.req = PTQ_REC; for (uint32_t i = 0; i < 4 * FS && punto.loop[0].state != PT_REC; i += CTL) run((double)CTL / FS);
    run(0.02); input_on(&trk[0], 48, 100); run(0.1); input_off(&trk[0], 48); run(0.3);
    fm1_in.buttons = 1u << 3; input_on(&trk[0], 50, 100); fm1_in.buttons = 0; run(0.1); input_off(&trk[0], 50);
    for (uint32_t i = 0; i < 4 * FS && punto.loop[0].state != PT_PLAY; i += CTL) run((double)CTL / FS);
    int kept = 0;
    for (uint32_t i = 0; i < RECORD_MAX; i++) if (recording[i].vel) kept += recording[i].pitch == (recorded_note(&recording[i]) == 50) ? 1 : 100;
    bad += check("SEL: the recorded note keeps it, the other does not", kept == 2);
    int32_t seen[3][2] = {{0}};
    for (uint32_t how = 0; how < 3; how++) {     /* as recorded; SEL held; held while adding notes */
        if (how == 2) { punto.req = PTQ_REC; run(0.01); }
        fm1_in.buttons = (how > 0) << 3;
        for (uint32_t i = 0; i < 2 * FS; i += CTL) { run((double)CTL / FS); for (uint32_t v = 0; v < NVOICE; v++) if (trk[0].v[v].gate) seen[how][trk[0].v[v].note == 50] = trk[0].v[v].pitch16 - trk[0].v[v].note * 16; }
    }
    bad += check("SEL: a loop that plays goes up with it, not while notes are added", seen[0][0] == 0 && seen[0][1] == 8 && seen[1][0] == 8 && seen[1][1] == 16 && seen[2][0] == 0 && seen[2][1] == 8);
    song.sel = 1; int others = !punto_sel(0) && punto_sel(1); song.sel = KLEK; others &= !punto_sel(KLEK) && !punto_sel(0);
    bad += check("SEL: only the selected loop, never Klek", others);
    fm1_in.buttons = 0; punto.sel_mask = 0; song.sel = 0; seq_stop();
    for (uint32_t i = 0; i < NLOOP; i++) punto_wipe(i);
    return bad;
}
/* and all the way: SEL and a key, recorded, heard again from the loop. A tone's place to the cent */
static int fine_at(const float *y, double note)          /* how far from it, cents */
{
    double best = 0; int at = 0;
    for (int c = -40; c <= 110; c += 2) {
        double sum = 0;
        for (int h = 1; h <= 5; h++) {
            double w = 2 * M_PI * 440 * pow(2, (note - 69 + c / 100.0) / 12) * h / FS, k = 2 * cos(w), a = 0, b = 0;
            for (uint32_t i = FS / 10; i < FS; i++) { double s = y[i] * (0.5 - 0.5 * cos(2 * M_PI * (i - FS / 10) / (FS * 0.9))) + k * a - b; b = a; a = s; }
            sum += a * a + b * b - k * a * b;
        }
        if (sum > best) best = sum, at = c;
    }
    return at;
}
static int fine(const float *y, uint32_t note) { return fine_at(y, note); }
static int test_quarter_loop(void)
{
    int good = 1, all = 0, least = 999, most = -999;
    char b[120];
    punto.sel_mask = 1u << 3;
    for (uint32_t t = 0; t < NLOOP; t++) for (uint32_t k = 0; k < punto_sounds(t); k++, all++) {
        int c[2]; uint32_t note = t ? 57 : 45;
        for (uint32_t q = 0; q < 2; q++) {
            reset(ENGI_FM6); choose(t, k); song.sel = 0; song.g[G_BPM] = 120;
            for (uint32_t i = 0; i < NLOOP; i++) punto.loop[i].state = PT_EMPTY;
            memset(h1_more, 0, sizeof h1_more); for (uint32_t i = 0; i < NVOICE; i++) h1_more[0][i].rng = 1000;
            memset(h1_part, 0, sizeof h1_part); h1_last[0] = 0; vage = 0;
            trk[KLEK].p[P_LEVEL] = 0;            /* (Klek would be measured too) */
            punto.loop[0].len = 8; punto.loop[0].div = 1; punto.loop[0].bars = 1; punto.req = PTQ_REC;
            for (uint32_t i = 0; i < 4 * FS && punto.loop[0].state != PT_REC; i += CTL) run((double)CTL / FS);
            fm1_in.buttons = q << 3; input_on(&trk[0], note, 100); fm1_in.buttons = 0; run(1.1); input_off(&trk[0], note);
            for (uint32_t i = 0; i < 4 * FS && punto.loop[0].state != PT_PLAY; i += CTL) run((double)CTL / FS);
            npcm = 0; run(1); c[q] = fine(pcm, note);
            seq_stop(); run(0.05); punto_wipe(0);
        }
        int up = c[1] - c[0];
        if (!strcmp(PUNTO_SOUND[t][k].name, "Coin Pluck")) continue;     /* (over before it can be measured) */
        if (up < 46 || up > 54) {                /* (these two waver by themselves, elsewhere at every note) */
            good &= up > 34 && up < 66 && (!strcmp(PUNTO_SOUND[t][k].name, "Busted Dusted") || !strcmp(PUNTO_SOUND[t][k].name, "Static"));
            printf("  %s: %+d cents\n", PUNTO_SOUND[t][k].name, up);
            continue;
        }
        if (up < least) least = up;
        if (up > most) most = up;
    }
    punto.sel_mask = 0;
    snprintf(b, sizeof b, "SEL: recorded, the %d sounds come back %d to %d cents higher, the two that waver about so", all, least, most);
    return check(b, good);
}
/* the scales: by the keys, then from the loop, with KEY and SEL */
static int test_scales(void)
{
    static const struct { uint8_t scale; int8_t deg; int16_t up; } S[] = {{1, 1, 50}, {1, 5, 250}, {2, 2, 350}, {6, 1, 150}, {7, 1, 231}, {8, 2, 474}, {9, 1, 146}, {9, 13, 1902}, {0, 3, 300},
        {10, 6, 1100}, {11, 5, 800}, {12, 6, 1100}, {13, 5, 900}, {14, 1, 100}, {15, 6, 1000}, {16, 4, 900}, {17, 4, 1000}, {18, 3, 600}};
    int good = 1, home = 1, worst = 0;
    for (uint32_t t = 0; t < NLOOP; t++) for (uint32_t k = 0; k < punto_sounds(t); k++) for (uint32_t i = 0; i < NELEM(S); i++) {
        const char *n = PUNTO_SOUND[t][k].name;
        int was, off;
        if (i > 1 && k % 3u) continue;           /* (a few of the sounds are enough for the others) */
        if (!strcmp(n, "Busted Dusted") || !strcmp(n, "Static") || !strcmp(n, "Data Storm") || !strcmp(n, "Noise") || !strcmp(n, "Coin Pluck")) continue;
        for (uint32_t q = 0; q < 2; q++) {
            reset(ENGI_FM6); choose(t, k); song.sel = 0; punto_scale_set(0, S[i].scale); punto_key = -12;
            memset(h1_more, 0, sizeof h1_more); for (uint32_t v = 0; v < NVOICE; v++) h1_more[0][v].rng = 1000;
            memset(h1_part, 0, sizeof h1_part); h1_last[0] = 0; vage = 0; run(0.1);
            uint32_t note = midi_map(&trk[0], 60u + (q ? (uint32_t)S[i].deg : 0u));      /* (as a key: the classic scales are laid out there) */
            npcm = 0; input_on(&trk[0], note, 100); run(1); input_off(&trk[0], note);
            if (!q) was = fine_at(pcm, 48); else off = fine_at(pcm, 48 + S[i].up / 100.0) - was;
        }
        if (off < 0) off = -off;
        if (off > worst) worst = off;
        if (off > 8) { good = 0; printf("  %s, %s, degree %d: %d cents off\n", n, PUNTO_SCALE[S[i].scale].full, S[i].deg, off); }
    }
    punto_key = 0;
    /* recorded in Sikah with SEL: the pitch of a voice from the loop is the one played */
    for (uint32_t i = 0; i < PUNTO_SCALES; i++) {
        int32_t live = -1, back = -2;
        reset(ENGI_FM6); choose(0, 0); song.sel = 0; punto_scale_set(0, i); punto_key = 3;
        punto.loop[0].len = 4; punto.loop[0].div = 1; punto.loop[0].bars = 1; punto.sel_mask = 1u << 3; punto.req = PTQ_REC;
        for (uint32_t n = 0; n < 4 * FS && punto.loop[0].state != PT_REC; n += CTL) run((double)CTL / FS);
        uint32_t key = midi_map(&trk[0], 61); fm1_in.buttons = 1u << 3; input_on(&trk[0], key, 100); fm1_in.buttons = 0; run(0.1);
        for (uint32_t v = 0; v < NVOICE; v++) if (trk[0].v[v].gate) live = trk[0].v[v].pitch16 * 65536 + trk[0].v[v].scale_fine;
        run(0.2); input_off(&trk[0], key);
        for (uint32_t n = 0; n < 4 * FS && punto.loop[0].state != PT_PLAY; n += CTL) run((double)CTL / FS);
        run(0.1); for (uint32_t v = 0; v < NVOICE; v++) if (trk[0].v[v].gate) back = trk[0].v[v].pitch16 * 65536 + trk[0].v[v].scale_fine;
        int32_t want = (int32_t)((6300 + (PUNTO_SCALE[i].id >= SCALE_LEGACY ? MICRO_SCALE[PUNTO_SCALE[i].id - SCALE_LEGACY].pitch[1] / 100.0 : __builtin_ctz(SCALE_MASK[PUNTO_SCALE[i].id] >> 1) * 100.0 + 100) + 50) * 16 / 100);
        if (live != back || live / 65536 - want > 1 || live / 65536 - want < -1) { home = 0; printf("  %s: %d played, %d from the loop, want %d\n", PUNTO_SCALE[i].full, live / 65536, back / 65536, want); }
        seq_stop(); run(0.05); punto_wipe(0);
    }
    punto_key = 0; punto.sel_mask = 0;
    char b[100];
    snprintf(b, sizeof b, "the scales: every sound on their steps, at most %d cents off", worst);
    good = check(b, good);
    return good + check(".. with SEL and KEY too, and from the loop as played", home);
}
/* SOUND's knobs, on every sound that is not h1's: untouched, the sound is the preset's; each that works is heard, none
 * leaves it silent or too loud */
static void one_note(uint32_t t, uint32_t k, int knob, uint32_t v, float *to)
{
    reset(ENGI_FM6); choose(t, k);
    if (knob >= 0) punto_own_set(0, (uint32_t)knob, v);
    vage = 0; run(0.1); npcm = 0; input_on(&trk[0], t ? 57 : 41, 100); run(0.5);
    memcpy(to, pcm, FS / 2 * sizeof *to);
}
static int test_own(void)
{
    static float a[FS], b[FS];
    int heard = 1, sound = 1, kept = 1, n = 0; double least = 9;
    for (uint32_t t = 0; t < NLOOP; t++) for (uint32_t k = 0; k < punto_sounds(t); k++) {
        if (PUNTO_SOUND[t][k].engine == ENGI_H1) continue;
        const char *s = PUNTO_SOUND[t][k].name;
        int16_t e[8], was[8]; uint32_t mx[4], at[4]; int works[4];
        reset(ENGI_FM6); host_preset(&trk[0], PUNTO_SOUND[t][k].engine, PUNTO_SOUND[t][k].preset); memcpy(was, &trk[0].p[P_E0], sizeof was);
        reset(ENGI_FM6); choose(t, k); memcpy(e, &trk[0].p[P_E0], sizeof e); kept &= !memcmp(e, was, sizeof e);
        for (uint32_t q = 0; q < 4; q++) {
            mx[q] = punto_own_max(0, q); at[q] = punto_own(0, q); works[q] = punto_own_works(0, q);
            if (at[q] > mx[q]) { kept = 0; printf("  %s, knob %u: %u of %u\n", s, q + 1, at[q], mx[q]); }
        }
        one_note(t, k, -1, 0, a); one_note(t, k, -1, 0, a);      /* (twice: the noise as after any other) */
        double l = level(0.005, 0.45);
        for (uint32_t q = 0; q < 4; q++) {
            double most = 0;
            if (!works[q]) continue;
            for (uint32_t v = 0; v < 3; v++) {
                double d = 0, x = 0, m;
                one_note(t, k, (int)q, mx[q] * v / 2, b); m = level(0.005, 0.45);
                for (uint32_t i = 0; i < FS / 2; i++) { d += (b[i] - a[i]) * (b[i] - a[i]); x += a[i] * a[i]; }
                most = fmax(most, sqrt(d / x));
                if (m < l * 0.08 || m > l * 3.2) { sound = 0; printf("  %s, knob %u at %u: %.0f, it was %.0f\n", s, q + 1, mx[q] * v / 2, m, l); }
            }
            n++; least = fmin(least, most);
            if (most < 0.08) { heard = 0; printf("  %s, knob %u: %.2f\n", s, q + 1, most); }
        }
    }
    char c[100];
    int bad = check("SOUND: until a knob turns, the sounds are the presets'", kept);
    snprintf(c, sizeof c, ".. %d knobs that work, each heard (the least %.2f)", n, least);
    return bad + check(c, heard) + check(".. and all along they still sound, not too loud", sound);
}
static int test_free(void)                       /* every sound, its filter shut: once let go the voices are free again */
{
    int good = 1;
    for (uint32_t t = 0; t < NLOOP; t++) for (uint32_t k = 0; k < punto_sounds(t); k++) for (uint32_t cut = 0; cut < (PUNTO_SOUND[t][k].engine == 3u ? 5u : 1u); cut++) {
        uint32_t busy = 0;
        reset(ENGI_FM6); choose(t, k); psnd.v[0][PS_REL] = 1;
        if (cut) trk[0].p[P_E0 + 4] = (int16_t)(cut - 1u);   /* (a MIDI controller can) */
        for (uint32_t n = 0; n < 6; n++) { input_on(&trk[0], 70 + n * 5, 100); run(0.05); input_off(&trk[0], 70 + n * 5); run(0.02); }
        run(4);
        for (uint32_t v = 0; v < NVOICE; v++) busy += trk[0].v[v].active;
        if (busy) { good = 0; printf("  %s%s: %u voices\n", PUNTO_SOUND[t][k].name, cut ? ", filter shut" : "", busy); }
    }
    return check("let go, every sound's voices are free again, the filter shut too", good);
}
/* the heaviest case: everything on, on all the tracks, all sounding, a performance effect held */
static double load(int fx, int punchfx)
{
    reset(ENGI_PROPHET);
    sound(1, ENGI_FM6); sound(2, ENGI_CZ); sound(KLEK, ENGI_DRUM);
    if (fx) for (uint32_t t = 0; t < NPART; t++) for (uint32_t k = 0; k < PS_N; k++) psnd.v[t][k] = k == PS_ATK || k == PS_REL ? 10 : 60;
    run(0.2);
    for (uint32_t t = 0; t < 3; t++) for (uint32_t k = 0; k < 4; k++) input_on(&trk[t], 48 + 7 * t + 4 * k, 100);
    if (punchfx >= 0) { punch_panel_lock = 1; run(0.2); punch.req = (int8_t)punchfx; punch.keybit = 1; }
    run(0.3);
    double best = 1e9;
    for (uint32_t r = 0; r < 8; r++) {
        npcm = 0;
        double c = spent(); run(0.5);
        best = fmin(best, spent() - c);
    }
    punch.req = -1; punch.keybit = 0; punch_panel_lock = 0;
    return best;
}
static int test_load(void)
{
    int bad = 0;
    load(0, -1);                                 /* (warm) */
    double base = load(0, -1), all = load(1, -1);
    uint32_t failed = resource_failures;
    int held = resource[RES_FX0].size && resource[RES_FX0 + 1].size && resource[RES_FX0 + 2].size;
    double top = load(1, PX_LOOP8);
    printf("punto sound: host work, no effects 100, all of them %.0f, and a performance effect %.0f; memory %u of %u\n",
           100 * all / base, 100 * top / base, resource_peak, RESOURCE_CAPACITY);
    bad += check("three engines, Klek, all effects and a performance effect: memory for all", held && !failed && !resource_failures && !punch_memory_failed);
    return bad;
}
static int32_t click_at(uint32_t master, uint32_t down)          /* its loudest sample */
{
    int32_t o[2 * CTL], most = 0;
    song.master_q12 = master; click_req = (uint8_t)(down ? 2 : 1);
    for (uint32_t b = 0; b < 200u; b++) {
        memset(o, 0, sizeof o); click_render(o, CTL);
        for (uint32_t i = 0; i < 2u * CTL; i++) { int32_t v = o[i] < 0 ? -o[i] : o[i]; if (v > most) most = v; }
    }
    return most;
}
static int test_click(void)
{
    uint32_t was = song.master_q12;
    int32_t half = click_at(2048, 1), full = click_at(4096, 1), low = click_at(512, 1), none = click_at(0, 1), beat = click_at(2048, 0);
    song.master_q12 = was;
    printf("punto sound: the click's peak: MASTER full %d, half %d, low %d, zero %d\n", full, half, low, none);
    return check("the click follows MASTER, down to nothing; the first beat louder", full > half * 19 / 10 && full < half * 21 / 10 && low * 4 > half * 8 / 10 && low * 4 < half * 11 / 10 && !none && half > 1000 && beat < half);
}
int main(void)
{
    int bad = test_click() + test_off() + test_engines() + test_delay() + test_shared() + test_lists() + test_quarter() + test_quarter_loop() + test_scales() + test_free() + test_own() + test_load();
    if (bad) printf("punto sound: %d FAILED\n", bad);
    return bad != 0;
}
