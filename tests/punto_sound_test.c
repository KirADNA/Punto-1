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
    static const __typeof__(psnd) clean = {.v = {{100}, {100}, {100}, {100}}, .m = {4, 40, 60, 60}, .cut = {127 << 8, 127 << 8, 127 << 8, 127 << 8}};
    host_tracks_init();
    memset(&punto.loop, 0, sizeof punto.loop);
    for (uint32_t k = 0; k < NLOOP; k++) punto.loop[k].len = 8, punto.loop[k].div = 1;
    song.g[G_BPM] = 120;
    sound(0, engine);
    int32_t o[2 * CTL];
    memset(&psnd, 0, sizeof psnd);
    for (uint32_t i = 0; i < NPART; i++) psnd.v[i][PS_CUT] = 100;
    for (uint32_t i = 0; i < 200; i++) mix_block(o, CTL);
    fx_clear_all();
    memcpy(&psnd, &clean, sizeof psnd);
    for (uint32_t i = 0; i < 200; i++) mix_block(o, CTL);
    npcm = 0;
}
static void run(double s)
{
    for (uint32_t k = 0; k < (uint32_t)(s * FS); k += CTL) {
        int32_t o[2 * CTL];
        mix_block(o, CTL);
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
int main(void)
{
    int bad = test_off() + test_engines() + test_delay() + test_shared() + test_load();
    if (bad) printf("punto sound: %d FAILED\n", bad);
    return bad != 0;
}
