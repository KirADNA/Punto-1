/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: small synths with four knobs of their own (EDIT's page CHARACTER), after h1 (handy-1) by Jake Handy,
 * github.com/jakehandy/h1: core/inst_lava.c, inst_ink.c, inst_urchin.c,
 * inst_pip.c, inst_haunt.c, dsp.h, mathx.h. h1's code is under the MIT license:
 *
 * Copyright (c) 2026 Jake Handy
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
 * documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
 * WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * Changed for PUNTO-1: Melodee's voice (its phases, envelope, sine table and output), a state per part; QUAKE plays in the
 * octave of the others, not one lower.
 *
 * LAVA, the bass: an oscillator pushed through a wavefolder (drive it harder and the wave doubles back on itself, again
 * and again), then a low-pass.  FOLD how many times it folds, HEAT the filter opens, LEAN the fold goes lopsided,
 * SUB a sine an octave down.
 * INK, the lead: it slides to its pitch and shakes there.  SLIDE how long it takes to arrive, SHAKE the vibrato,
 * PRESS brighter, DRY breath and scratch. GLITCH: in steps of a sixteenth from the note, a pattern of eight that comes
 * back the same: SHAKE how many of them jump an octave or are cut in two.
 * URCHIN, FM: two modulators crossfading under one carrier.  RATIO the overtones, DEPTH how hard, FUZZ the modulators'
 * feedback, TAIL how long it rings.
 * PIP, the chip: SHAPE, WOBBLE the vibrato, ZAP a sweep into the note, down or (below 50) up, CRUSH fewer samples and
 * bits (a voice's own, not the mix's as in h1).
 * HAUNT: sines that drift apart, and wind.  FOG the wind, DREAD out of tune with a shadow a semitone above, SHIVER a
 * tremble, DEPTH an octave below, and darker.
 * Of these four only the models the lists use (punto_sounds.h) are here.
 * P_E0 the model, P_E1..P_E4 the knobs, 0..100. A voice: ph[] the oscillators, s[] as floats: the filter's two, the DC,
 * the seconds since the note, a random number of the note. The other synths keep more, in h1_more. */
enum { H1_MOLTEN, H1_ACID, H1_SQUARE, H1_GROWL, H1_REED, H1_HOLLOW, H1_SHRED, H1_QUAKE, H1_HOOVER, H1_THEREMIN, H1_FUZZ, H1_GLITCH,
       H1_METAL, H1_CHAOS, H1_LEAP, H1_NOISE, H1_SEANCE, H1_STATIC, H1_VOID, H1_MODELS };
static const char *const N_H1_MODEL[H1_MODELS] = {"MOLTEN", "ACID", "SQUARE", "GROWL", "REED", "HOLLOW", "SHRED", "QUAKE", "HOOVER",
    "THEREMIN", "FUZZ", "GLITCH", "METAL", "CHAOS", "LEAP", "NOISE", "SEANCE", "STATIC", "VOID"};
enum { H1_LAVA, H1_INK, H1_URCHIN, H1_PIP, H1_HAUNT, H1_SYNTHS };
static uint32_t h1_synth(uint32_t model)
{
    return model < H1_THEREMIN ? H1_LAVA : model < H1_METAL ? H1_INK : model < H1_LEAP ? H1_URCHIN : model < H1_SEANCE ? H1_PIP : H1_HAUNT;
}
static struct { float k[4], wob, pwm, hum; } h1_part[NPART];     /* the knobs, gliding; the slow clocks, in turns */
static float h1_last[NPART];                     /* INK: the last note, where the next one slides from */
static struct { float s[10], ph[6], r1, r2; uint32_t rng; } h1_more[NPART][NVOICE] __attribute__((section(".pool")));
typedef struct { float a1, a2, a3, k; } h1_svf_t;

static inline float h1_floor(float x) { int32_t i = (int32_t)x; return (float)((float)i > x ? i - 1 : i); }
static inline float h1_abs(float x) { return x < 0 ? -x : x; }
static inline float h1_sin(float t)              /* sin(2 pi t) */
{
    t -= h1_floor(t);
    return (float)sine_i((uint32_t)(t * 1073741824.0f) << 2) * (1.0f / 32768.0f);
}
static float h1_exp2(float x)
{
    union { float f; int32_t i; } v;
    float f, n;
    if (!(x > -126.0f)) return 0;
    if (x > 126.0f) x = 126.0f;
    n = h1_floor(x + 0.5f);
    f = x - n;
    v.f = (((((1.3333558e-3f * f + 9.6181291e-3f) * f + 5.5504109e-2f) * f + 2.4022651e-1f) * f + 6.9314718e-1f) * f) + 1.0f;
    v.i += (int32_t)n * 8388608;
    return v.f;
}
static inline float h1_blep(float t, float d)
{
    if (t < d) { t /= d; return t + t - t * t - 1.0f; }
    if (t > 1.0f - d) { t = (t - 1.0f) / d; return t * t + t + t + 1.0f; }
    return 0;
}
static inline float h1_saw(float p, float d) { return 2.0f * p - 1.0f - h1_blep(p, d); }
static inline float h1_pulse(float p, float d, float duty)
{
    float q = p + 1.0f - duty;
    if (q >= 1.0f) q -= 1.0f;
    return (p < duty ? 1.0f : -1.0f) + h1_blep(p, d) - h1_blep(q, d) - (2.0f * duty - 1.0f);
}
static inline float h1_fold(float x) { return h1_sin(x * 0.25f); }
static inline float h1_fold_tri(float x) { x = x * 0.25f + 0.25f; return 4.0f * h1_abs(x - h1_floor(x) - 0.5f) - 1.0f; }

static inline float h1_sat(float x) { return x < 0 ? 0 : x > 1.0f ? 1.0f : x; }
static inline float h1_min(float a, float b) { return a < b ? a : b; }
static inline float h1_wrap(float p) { return p >= 1.0f ? p - 1.0f : p; }        /* (steps under a turn) */
static inline float h1_soft(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
static inline uint32_t h1_rng(uint32_t *r) { uint32_t x = *r; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *r = x; }
static inline float h1_noise(uint32_t *r) { return (float)(int32_t)h1_rng(r) * (1.0f / 2147483648.0f); }        /* -1..1 */
static float h1_sqrt(float x)
{
    union { float f; uint32_t u; } v;
    if (x < 1e-9f) return 0;
    v.f = x;
    v.u = 0x5f3759dfu - (v.u >> 1);
    v.f *= 1.5f - 0.5f * x * v.f * v.f;
    v.f *= 1.5f - 0.5f * x * v.f * v.f;
    return x * v.f;
}
/* a trapezoidal state-variable filter at x (cycles a sample); one sample of it: the low-pass, bp the band-pass */
static void h1_svf(h1_svf_t *f, float x, float q)
{
    float g;
    x = 3.14159265f * (x > 0.42f ? 0.42f : x < 0.0002f ? 0.0002f : x);
    g = x * (15.0f - x * x) / (15.0f - 6.0f * x * x);
    f->k = 1.0f / q;
    f->a1 = 1.0f / (1.0f + g * (g + f->k)); f->a2 = g * f->a1; f->a3 = g * f->a2;
}
static inline __attribute__((always_inline)) float h1_tick(const h1_svf_t *f, float *z1, float *z2, float x, float *bp)
{
    float y = x - *z2, b = f->a1 * *z1 + f->a2 * y, lo = *z2 + f->a2 * *z1 + f->a3 * y;
    *z1 = 2.0f * b - *z1;
    *z2 = 2.0f * lo - *z2;
    *bp = b;
    return lo;
}
static inline __attribute__((always_inline)) void h1_out(int32_t *out, float x, const vmod_t *m, uint32_t i)
{
    *out += voice_amp(soft_knee((int32_t)(x * 24000.0f), 24000), m, i);
}

static void h1_block(track_t *t)
{
    uint32_t p = (uint32_t)(t - trk) % NPART, i;
    const float step = (float)CTL / (float)FS;
    for (i = 0; i < 4u; i++) h1_part[p].k[i] += ((float)t->p[P_E1 + i] * 0.01f - h1_part[p].k[i]) * 0.08f;
    h1_part[p].wob += (float)song.g[G_BPM] * (1.0f / 60.0f) * step;      /* QUAKE wobbles in time */
    h1_part[p].wob -= h1_floor(h1_part[p].wob);
    h1_part[p].pwm += 0.43f * step;              /* HOOVER's sweep: slow, and not in time */
    h1_part[p].pwm -= h1_floor(h1_part[p].pwm);
    h1_part[p].hum += 50.0f * step;
    h1_part[p].hum -= h1_floor(h1_part[p].hum);
}
static void h1_note_on(track_t *t, voice_t *v)
{
    float *s = (float *)(void *)v->s;
    uint32_t p = (uint32_t)(t - trk) % NPART, i, x = v->age * 0x9E3779B9u ^ (uint32_t)(v - t->v) << 7;
    float *e = h1_more[p][(uint32_t)(v - t->v)].s, *q = h1_more[p][(uint32_t)(v - t->v)].ph, note = (float)v->pitch16 * (1.0f / 16.0f);
    uint32_t *rng = &h1_more[p][(uint32_t)(v - t->v)].rng;
    s[3] = 0;                                    /* a moment ago */
    if (!*rng) *rng = x | 1u;
    h1_more[p][(uint32_t)(v - t->v)].r1 = (float)(h1_rng(rng) >> 8) * (1.0f / 16777216.0f);
    h1_more[p][(uint32_t)(v - t->v)].r2 = (float)(h1_rng(rng) >> 8) * (1.0f / 16777216.0f);
    e[5] = 0;                                    /* GLITCH: its pattern from the top */
    if ((uint32_t)t->p[P_E0] == H1_GLITCH) e[3] = 0;
    if (!voice_was) {
        for (i = 0; i < 10u; i++) e[i] = 0;
        for (i = 0; i < 6u; i++) { q[i] = h1_synth((uint32_t)t->p[P_E0]) == H1_HAUNT ? h1_more[p][(uint32_t)(v - t->v)].r1 * (float)(i + 1u) * 0.31f : 0; q[i] -= h1_floor(q[i]); }
        if (h1_synth((uint32_t)t->p[P_E0]) == H1_INK) e[0] = h1_last[p] > 0 ? h1_last[p] : note;
        if (h1_synth((uint32_t)t->p[P_E0]) == H1_URCHIN) e[4] = 1.0f;
    }
    h1_last[p] = note;
    if (voice_was) return;                       /* (it sounded: its phases and filter go on) */
    s[0] = s[1] = s[2] = 0;
    v->ph[0] = 0;
    v->ph[1] = 1u << 30;
    v->ph[2] = v->age * 0x9E3779B9u;
    s[4] = (float)(v->ph[2] >> 8) * (1.0f / 16777216.0f);
}
static __attribute__((noinline, section(".audio_text"))) void h1_ink(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t part = (uint32_t)(t - trk) % NPART, i, vi = (uint32_t)(v - t->v), model = (uint32_t)t->p[P_E0], *rng = &h1_more[part][vi].rng;
    const float *k = h1_part[part].k, dt = (float)n / (float)FS;
    float *e = h1_more[part][vi].s, *ph = h1_more[part][vi].ph, age = ((float *)(void *)v->s)[3];
    float at = (float)m->pitch16 * (1.0f / 16.0f), pitch, d, drive = 1.0f + 3.0f * k[2] * k[2], breath = k[3] * k[3] * 0.75f;
    float thin = k[3] * 0.75f, pa = ph[0], hp = e[8], x1 = e[9], gain = 0.8f, open = 1.0f, cut = model == H1_GLITCH ? e[6] : 1.0f, x, lo, bp;
    h1_svf_t f;
    x = 0.004f + 0.45f * k[0] * k[0] * (model == H1_THEREMIN ? 2.5f : 1.0f);
    e[0] += (at - e[0]) * (1.0f - h1_exp2(-1.442695f * dt / x));
    ph[1] += (5.2f + 1.5f * k[1]) * dt;
    ph[1] -= h1_floor(ph[1]);
    pitch = e[0] + k[1] * k[1] * 0.9f * h1_sat((age - 0.12f) * 4.0f) * h1_sin(ph[1]);
    if (model == H1_GLITCH) {                    /* e[5]: thirty-seconds since the note; e[3]: the one it is in, + 1 */
        static const struct { int8_t up; uint8_t from, cut; } G[8] = {{0, 0, 95}, {0, 0, 80}, {12, 8, 0}, {0, 0, 22}, {0, 0, 65}, {-12, 45, 0}, {12, 28, 55}, {24, 60, 0}};
        uint32_t at32 = (uint32_t)e[5], q = at32 >> 1 & 7u;
        if (e[3] != (float)(at32 + 1u)) {        /* (from the note, by semitones: a scale's own pitch stays) */
            e[3] = (float)(at32 + 1u);
            e[4] = h1_floor(e[0] - at + 0.5f) + (G[q].from && k[1] * 100.0f >= (float)G[q].from ? (float)G[q].up : 0);
        }
        open = G[q].cut && k[1] * 100.0f >= (float)G[q].cut && e[5] - h1_floor(e[5]) > 0.55f ? 0 : 1.0f;
        e[5] += dt * (float)song.g[G_BPM] * (8.0f / 60.0f);
        if (e[5] >= 16.0f) e[5] -= 16.0f;
        pitch = at + e[4];
    }
    d = h1_min((float)m->inc * (1.0f / 4294967296.0f) * h1_exp2((pitch - at) * (1.0f / 12.0f)), 0.45f);
    if (model == H1_FUZZ) { drive *= 6.0f; thin *= 0.3f; gain = 2.4f; }
    h1_svf(&f, 500.0f / (float)FS * h1_exp2(k[2] * 4.6f + (pitch - 60.0f) * (1.0f / 16.0f) + 1.2f * h1_exp2(-age * 7.0f)), 1.2f);
    for (i = 0; i < n; i++) {
        float nz = h1_noise(rng);
        x = model == H1_THEREMIN ? h1_sin(pa + 0.06f * x1) : model == H1_FUZZ ? h1_saw(pa, d) : 0.8f * h1_pulse(pa, d, 0.5f);
        x1 = x;
        x = h1_soft((x + breath * nz) * drive) / (0.6f + 0.4f * drive);
        lo = model == H1_THEREMIN ? x : h1_tick(&f, &e[1], &e[2], x, &bp);
        hp += (lo - hp) * 0.02f;                 /* DRY: the body goes out of it */
        cut += (open - cut) * 0.02f;             /* (a millisecond: no click) */
        h1_out(&out[i], (lo - hp * thin) * gain * cut, m, i);
        pa = h1_wrap(pa + d);
    }
    ph[0] = pa; e[6] = cut; e[8] = hp; e[9] = x1;
}
static __attribute__((noinline, section(".audio_text"))) void h1_urchin(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const float RAT[2][6] = {{1.5f, 2.33f, 3.14f, 4.71f, 6.3f, 8.2f}, {0.5f, 1.01f, 1.99f, 3.03f, 5.1f, 7.77f}};
    uint32_t part = (uint32_t)(t - trk) % NPART, i, vi = (uint32_t)(v - t->v), chaos = t->p[P_E0] == H1_CHAOS;
    const float *k = h1_part[part].k;
    float *e = h1_more[part][vi].s, *ph = h1_more[part][vi].ph, age = ((float *)(void *)v->s)[3];
    float at = (float)m->pitch16 * (1.0f / 16.0f), x = k[0] * 4.999f, w, f, dc, da, db, dd, ks, menv, dI, damp;
    float I = e[0], za = e[1], zb = e[2], zo = e[3], amp = e[4], fb = k[2] * k[2] * 0.3f, floor = k[3] > 0.96f ? 1.0f : 0.06f + 0.5f * k[3] * k[3];
    float pc = ph[0], pa = ph[1], pb = ph[2], pd = ph[3];
    i = (uint32_t)x;
    w = x - (float)i;
    if (i & 1u) w = 1.0f - w;                    /* even ratios in slot a, odd ones in b: one only changes while silent */
    f = (float)m->inc * (1.0f / 4294967296.0f);
    if (chaos) f *= h1_exp2(0.35f / 12.0f * h1_sin(age * (3.0f + 5.0f * h1_more[part][vi].r1)) * h1_more[part][vi].r2);
    dc = h1_min(f, 0.45f);
    da = h1_min(f * RAT[chaos][2u * ((i + 1u) / 2u)], 0.45f);
    db = h1_min(f * RAT[chaos][2u * (i / 2u) + 1u], 0.45f);
    dd = h1_min(dc * 3.53f, 0.45f);
    ks = h1_exp2((60.0f - at) * (1.0f / 24.0f));
    ks = ks < 0.3f ? 0.3f : ks > 1.6f ? 1.6f : ks;
    menv = floor + (1.0f - floor) * h1_exp2(-age * 1.442695f / (0.04f * h1_exp2(k[3] * 7.0f)));
    dI = (k[1] * h1_sqrt(k[1]) * (chaos ? 1.0f : 0.7f) * ks * menv * (0.3f + 0.7f * (float)v->vel * (1.0f / 127.0f)) - I) / (float)n;
    damp = ((chaos ? 1.0f : h1_exp2(-age * 0.8f * h1_exp2(2.0f - k[3] * 4.0f) * (0.5f + 0.5f / ks))) - amp) / (float)n;
    for (i = 0; i < n; i++) {
        float ma = h1_sin(pa + fb * za), mb = h1_sin(pb + fb * zb), mod;
        za = 0.5f * (za + ma);
        zb = 0.5f * (zb + mb);
        mod = ((1.0f - w) * ma + w * mb) * I;
        if (chaos) {                             /* the carrier feeds back too */
            x = h1_sin(pc + mod + 0.22f * zo * (0.3f + I));
            zo = 0.5f * (zo + x);
        } else
            x = 1.4f * h1_sin(pc + mod) * (0.35f + 0.65f * h1_sin(pd));      /* METAL: a ring */
        h1_out(&out[i], x * amp, m, i);
        I += dI;
        amp += damp;
        pc = h1_wrap(pc + dc); pa = h1_wrap(pa + da); pb = h1_wrap(pb + db); pd = h1_wrap(pd + dd);
    }
    ph[0] = pc; ph[1] = pa; ph[2] = pb; ph[3] = pd;
    e[0] = I; e[1] = za; e[2] = zb; e[3] = zo; e[4] = amp;
}
static __attribute__((noinline, section(".audio_text"))) void h1_pip(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t part = (uint32_t)(t - trk) % NPART, i, vi = (uint32_t)(v - t->v), leap = t->p[P_E0] == H1_LEAP, l = h1_more[part][vi].rng & 0x7FFFu;
    const float *k = h1_part[part].k;
    float *e = h1_more[part][vi].s, *ph = h1_more[part][vi].ph, age = ((float *)(void *)v->s)[3], pa = ph[0], acc = e[1], x;
    float zap = (k[2] - 0.5f) * 2.0f, up, d, rate, duty = 0.5f - 0.38f * k[0], hold = 1.0f + k[3] * k[3] * 26.0f, lv = 40.0f - 37.5f * k[3];
    float amp = h1_exp2(-age * 9.0f);
    int fresh = age == 0.0f;
    ph[2] += (5.2f + 2.2f * k[1]) * (float)n / (float)FS;
    ph[2] -= h1_floor(ph[2]);
    up = k[1] * k[1] * 0.9f * h1_sin(ph[2]) * h1_sat((age - 0.12f) * 4.0f);
    if (zap > 0.06f) up += zap * 26.0f * h1_exp2(-age * 30.0f);
    else if (zap < -0.06f) up += zap * 14.0f * h1_exp2(-age * 20.0f);
    if (leap && age < 0.032f) up += 12.0f;       /* an octave's blip in front of the note */
    d = h1_min((float)m->inc * (1.0f / 4294967296.0f) * h1_exp2(up * (1.0f / 12.0f)), 0.45f);
    rate = h1_min(d * 8.0f, 1.0f);
    amp = (amp < 0.3f ? 0.3f : amp) * 1.1f;
    if (!l) l = 1;
    if (fresh) e[2] = hold;
    for (i = 0; i < n; i++) {
        if (leap) {
            x = h1_pulse(pa, d, duty);
            pa = h1_wrap(pa + d);
        } else {                                 /* a shift register clocked by the key; SHAPE from 50: a short one, a tone */
            acc += rate;
            if (acc >= 1.0f) {
                acc -= 1.0f;
                l = (l >> 1) | (((l ^ (l >> (k[0] >= 0.5f ? 6 : 1))) & 1u) << 14);
            }
            x = l & 1u ? amp : -amp;
        }
        if (k[3] >= 0.03f) {
            e[2] += 1.0f;
            if (e[2] >= hold) { e[2] -= hold; e[3] = h1_floor(x * lv + 0.5f) / lv; }
            x = e[3];
        }
        h1_out(&out[i], x * 0.8f, m, i);
    }
    ph[0] = pa; e[1] = acc;
    if (!leap) h1_more[part][vi].rng = l;
}
static __attribute__((noinline, section(".audio_text"))) void h1_haunt(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t part = (uint32_t)(t - trk) % NPART, i, vi = (uint32_t)(v - t->v), model = (uint32_t)t->p[P_E0], *rng = &h1_more[part][vi].rng;
    const float *k = h1_part[part].k, dt = (float)n / (float)FS;
    float *e = h1_more[part][vi].s, *ph = h1_more[part][vi].ph;
    float p0 = ph[0], p1 = ph[1], p2 = ph[2], p3 = ph[3], lp = e[6], dc = e[7], d0, d1, d2, d3, x, bp, lpk, swell, up = 0, tone = 0.5f;
    float shadow = k[1] * k[1] * 0.275f, wind = k[0] * k[0] * 5.0f, q = 9.0f, sub = k[3] * 0.8f;
    float amp = 1.0f - k[2] * (0.5f + 0.5f * (h1_sat(e[4] * 2.0f + 0.5f) * 2.0f - 1.0f)) * 0.85f;
    h1_svf_t f;
    /* every voice wanders by itself, and shivers by itself */
    e[3] += (h1_noise(rng) - e[3]) * 0.004f;
    e[2] += (e[3] - e[2]) * 0.012f;
    e[5] += (h1_noise(rng) - e[5]) * 0.09f;
    e[4] += (e[5] - e[4]) * 0.2f;
    ph[4] += (0.11f + 0.05f * h1_more[part][vi].r2) * dt;
    ph[4] -= h1_floor(ph[4]);
    swell = 0.5f + 0.5f * h1_sin(ph[4]);
    if (model == H1_STATIC) {                    /* a radio between stations, on a hum of 50 Hz */
        tone = 0.06f; wind = wind * 1.5f + 1.6f; q = 24.0f;
        amp *= h1_part[part].hum < 0.5f ? 1.0f : 0.35f;
    } else if (model == H1_VOID) {               /* every swell runs backwards */
        ph[5] += 0.62f * dt;
        ph[5] -= h1_floor(ph[5]);
        amp *= 0.12f + ph[5] * ph[5] * 1.5f;
        up = 0.35f * ph[5];
    }
    d0 = h1_min((float)m->inc * (1.0f / 4294967296.0f) * h1_exp2((e[2] * (0.6f + 3.5f * k[1]) + k[2] * e[4] * 1.2f) * (1.0f / 12.0f)), 0.4f);
    d1 = d0 * h1_exp2((0.08f + 0.5f * k[1]) * (1.0f / 12.0f));
    d2 = h1_min(d0 * (up > 0 ? 2.0f : 1.0595f), 0.45f);                  /* the shadow: a semitone up */
    d3 = d0 * 0.5f;
    h1_svf(&f, h1_min(d0 * (model == H1_STATIC ? 4.0f : 2.5f + 1.5f * swell), 9000.0f / (float)FS), q);
    lpk = 1.0f - h1_exp2(-1.442695f * 6.2831853f * 7000.0f / (float)FS * h1_exp2(-k[3] * 3.8f));
    wind *= (0.6f + 0.4f * swell) * 2.2f / q;
    for (i = 0; i < n; i++) {
        x = (h1_sin(p0) + 0.8f * h1_sin(p1)) * tone + (shadow + up) * h1_sin(p2) + sub * h1_sin(p3);
        (void)h1_tick(&f, &e[0], &e[1], h1_noise(rng), &bp);
        x += bp * wind;
        lp += (x - lp) * lpk;
        dc += (lp - dc) * 0.0008f;
        h1_out(&out[i], (lp - dc) * amp, m, i);
        p0 = h1_wrap(p0 + d0); p1 = h1_wrap(p1 + d1); p2 = h1_wrap(p2 + d2); p3 = h1_wrap(p3 + d3);
    }
    ph[0] = p0; ph[1] = p1; ph[2] = p2; ph[3] = p3;
    e[6] = lp; e[7] = dc;
}
static __attribute__((noinline, section(".audio_text"))) void h1_lava(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t part = (uint32_t)(t - trk) % NPART, i, model = (uint32_t)t->p[P_E0];
    const float *k = h1_part[part].k, turn = 1.0f / 4294967296.0f;
    float *s = (float *)(void *)v->s, age = s[3];
    float pitch = (float)m->pitch16 * (1.0f / 16.0f) - 12.0f, d = (float)m->inc * turn * 0.5f, d2, dsub;
    float pa = (float)v->ph[0] * turn, pb = (float)v->ph[1] * turn, pc = (float)v->ph[2] * turn;
    float g = 0.8f + k[0] * k[0] * 9.0f, fold = g, bias = k[2] * 0.9f, sub = k[3] * 0.9f, duty = 0.5f - 0.38f * k[2];
    float q = 0.8f, oct, hp = 0, norm, fg, fk, a1, a2, a3, wob = 0.5f - 0.5f * h1_sin(h1_part[part].wob + 0.25f);
    float pwm = 0.5f + (0.08f + 0.34f * k[0]) * h1_sin(h1_part[part].pwm), z1 = s[0], z2 = s[1], dc = s[2], x;
    oct = 2.6f * h1_exp2(-age * 6.0f) + (pitch - 36.0f) * (1.0f / 24.0f);
    g *= 0.55f + 0.45f * h1_exp2(-age * 2.5f);
    /* the higher the note, the fewer the folds: up there every fold is a fizz and not a bass */
    x = h1_exp2((36.0f - pitch) * (1.0f / 36.0f));
    g *= x < 0.45f ? 0.45f : x > 1.0f ? 1.0f : x;
    if (d > 0.3f) d = 0.3f;
    d2 = d * 1.0065f;
    dsub = d * 0.5f;
    switch (model) {
    case H1_ACID: q = 5.5f; oct = 3.6f * h1_exp2(-age * 9.0f); g *= 0.6f; break;
    case H1_GROWL: q = 2.2f; oct += 0.9f * h1_sin(age * 2.7f + s[4]); break;
    case H1_REED: q = 1.4f; break;
    case H1_SHRED: hp = 0.5f; g *= 1.5f; oct += 1.0f; break;
    case H1_QUAKE: q = 2.6f; oct = -1.0f + 3.4f * wob; break;
    case H1_HOOVER:
        q = 1.1f; oct = 0.8f + 1.6f * h1_exp2(-age * 3.0f) + (pitch - 36.0f) * (1.0f / 30.0f);
        d *= h1_exp2(-7.0f / 12.0f * h1_exp2(-age * 14.0f));             /* the swoop up into the note */
        d2 = d * (1.004f + 0.022f * k[2]);
        bias = 0;
        break;
    default: break;
    }
    x = 90.0f * h1_exp2(k[1] * 6.6f + oct) * (1.0f / (float)FS);         /* the filter: trapezoidal */
    x = 3.14159265f * (x > 0.42f ? 0.42f : x < 0.0002f ? 0.0002f : x);
    fg = x * (15.0f - x * x) / (15.0f - 6.0f * x * x);
    fk = 1.0f / q;
    a1 = 1.0f / (1.0f + fg * (fg + fk)); a2 = fg * a1; a3 = fg * a2;
    norm = 0.75f / (1.0f + 0.25f * bias);
    for (i = 0; i < n; i++) {
        float lo, bp, y, w = h1_sin(pc);
        switch (model) {
        default: x = h1_fold(h1_sin(pa) * g + bias); break;                                              /* a sine */
        case H1_ACID: x = h1_fold(h1_saw(pa, d) * g + bias); break;                                      /* a saw, squelched */
        case H1_SQUARE: x = h1_fold_tri(h1_pulse(pa, d, duty) * 0.6f * g + h1_sin(pa) * g * 0.5f); break;
        case H1_GROWL: x = h1_fold((h1_saw(pa, d) + h1_saw(pb, d2)) * 0.5f * g + bias); break;
        case H1_REED: x = h1_fold_tri((4.0f * h1_abs(pa - 0.5f) - 1.0f) * g + bias); break;              /* a triangle, folded square */
        case H1_HOLLOW: x = h1_fold(h1_sin(pa + 0.07f * fold * w) * g * 0.8f + bias); break;
        case H1_SHRED: x = h1_fold_tri(h1_fold(h1_saw(pa, d) * g + bias) * 2.2f); break;                 /* folded twice */
        case H1_QUAKE: x = h1_fold(h1_sin(pa) * g + bias) + 0.5f * w; break;
        case H1_HOOVER: {                                                                                /* two PWM saws */
            float qa = pa + pwm, qb = pb + 1.0f - pwm;
            if (qa >= 1.0f) qa -= 1.0f;
            if (qb >= 1.0f) qb -= 1.0f;
            x = h1_fold((h1_saw(pa, d) + h1_saw(qa, d) + h1_saw(pb, d2) + h1_saw(qb, d2)) * 0.25f * (1.0f + 0.08f * fold));
            break;
        }
        }
        y = x - z2;
        bp = a1 * z1 + a2 * y;
        lo = z2 + a2 * z1 + a3 * y;
        z1 = 2.0f * bp - z1;
        z2 = 2.0f * lo - z2;
        x = lo - hp * (lo - (x - lo - bp * fk)) * 0.5f;
        dc += (x - dc) * 0.0006f;                /* the lean leaves an offset */
        out[i] += voice_amp(soft_knee((int32_t)(((x - dc) * norm + sub * w) * 24000.0f), 24000), m, i);
        pa += d; if (pa >= 1.0f) pa -= 1.0f;
        pb += d2; if (pb >= 1.0f) pb -= 1.0f;
        pc += dsub; if (pc >= 1.0f) pc -= 1.0f;
    }
    v->ph[0] = (uint32_t)(pa * 1073741824.0f) << 2;
    v->ph[1] = (uint32_t)(pb * 1073741824.0f) << 2;
    v->ph[2] = (uint32_t)(pc * 1073741824.0f) << 2;
    s[0] = z1; s[1] = z2; s[2] = dc;
}
static void h1_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    switch (h1_synth((uint32_t)t->p[P_E0])) {
    default: h1_lava(t, v, out, n, m); break;
    case H1_INK: h1_ink(t, v, out, n, m); break;
    case H1_URCHIN: h1_urchin(t, v, out, n, m); break;
    case H1_PIP: h1_pip(t, v, out, n, m); break;
    case H1_HAUNT: h1_haunt(t, v, out, n, m); break;
    }
    ((float *)(void *)v->s)[3] += (float)n / (float)FS;
}

static const preset_t H1_PRESETS[] = {
    {"MOLTEN", {H1_MOLTEN, 35, 50, 0, 30, 0, 0, 0}, {0, 90, 100, 40}, 0, 1},
    {"GROWL", {H1_GROWL, 35, 50, 20, 30, 0, 0, 0}, {0, 90, 100, 40}, 0, 1},
    {"SHRED", {H1_SHRED, 35, 50, 10, 30, 0, 0, 0}, {0, 90, 100, 40}, 0, 1},
    {"QUAKE", {H1_QUAKE, 45, 45, 15, 20, 0, 0, 0}, {0, 90, 110, 45}, 0, 1},
    {"THEREMIN", {H1_THEREMIN, 35, 40, 50, 10, 0, 0, 0}, {40, 90, 110, 60}, 0, 1},
    {"FUZZ", {H1_FUZZ, 25, 30, 50, 10, 0, 0, 0}, {16, 90, 110, 50}, 0, 1},
    {"GLITCH", {H1_GLITCH, 35, 30, 50, 10, 0, 0, 0}, {8, 90, 110, 40}, 0, 1},
    {"CHAOS", {H1_CHAOS, 20, 45, 8, 45, 0, 0, 0}, {8, 90, 90, 60}, 0, 0},
    {"LEAP", {H1_LEAP, 35, 20, 50, 0, 0, 0, 0}, {0, 80, 90, 40}, 0, 0},
    {"SEANCE", {H1_SEANCE, 35, 30, 20, 30, 0, 0, 0}, {80, 100, 110, 102}, 0, 0},
    {"STATIC", {H1_STATIC, 35, 30, 20, 30, 0, 0, 0}, {48, 100, 110, 96}, 0, 0},
    {"VOID", {H1_VOID, 35, 30, 20, 30, 0, 0, 0}, {64, 100, 110, 104}, 0, 0},
    {"METAL", {H1_METAL, 30, 50, 8, 55, 0, 0, 0}, {0, 110, 110, 96}, 0, 0},
    {"NOISE", {H1_NOISE, 35, 20, 50, 0, 0, 0, 0}, {0, 80, 90, 50}, 0, 0},
};
/* the knobs' names, a synth each */
#define H1_K(a, b, c, d) {{a, F_INT, 0, 100, 50, 0, 0}, {b, F_INT, 0, 100, 50, 0, 0}, {c, F_INT, 0, 100, 50, 0, 0}, {d, F_INT, 0, 100, 50, 0, 0}}
static const param_desc_t H1_KNOB[H1_SYNTHS][4] = {
    H1_K("FOLD", "HEAT", "LEAN", "SUB"), H1_K("SLIDE", "SHAKE", "PRESS", "DRY"), H1_K("RATIO", "DEPTH", "FUZZ", "TAIL"),
    H1_K("SHAPE", "WOBBLE", "ZAP", "CRUSH"), H1_K("FOG", "DREAD", "SHIVER", "DEPTH"),
};
static const param_desc_t *h1_desc(const track_t *t, uint32_t k)
{
    return k >= 1u && k <= 4u ? &H1_KNOB[h1_synth((uint32_t)t->p[P_E0])][k - 1u] : 0;
}
static const engine_t ENG_H1 = {
    .name = "H1",
    .page_title = {"CHARACTER", "-"},
    .edit = {
        {"MODEL", F_ENUM, 0, H1_MODELS - 1, 0, N_H1_MODEL, 0},
        {"FOLD", F_INT, 0, 100, 35, 0, 0},
        {"HEAT", F_INT, 0, 100, 50, 0, 0},
        {"LEAN", F_INT, 0, 100, 0, 0, 0},
        {"SUB", F_INT, 0, 100, 30, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0}, {"-", F_INT, 0, 0, 0, 0, 0},
    },
    .presets = H1_PRESETS,
    .npresets = NELEM(H1_PRESETS),
    .note_on = h1_note_on,
    .render = h1_render,
    .block = h1_block,
    .desc = h1_desc,
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .keep = 0x1F,
};
