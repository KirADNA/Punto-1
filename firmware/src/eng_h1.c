/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: small synths with four knobs of their own (EDIT's page CARATTERE), after h1 (handy-1) by Jake Handy,
 * github.com/jakehandy/h1: core/inst_lava.c, core/dsp.h, core/mathx.h. h1's code is under the MIT license:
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
 * P_E0 the model, P_E1..P_E4 the knobs, 0..100. A voice: ph[] the oscillators, s[] as floats: the filter's two, the DC,
 * the seconds since the note, a random number of the note. */
enum { H1_MOLTEN, H1_ACID, H1_SQUARE, H1_GROWL, H1_REED, H1_HOLLOW, H1_SHRED, H1_QUAKE, H1_HOOVER, H1_MODELS };
static const char *const N_H1_MODEL[H1_MODELS] = {"MOLTEN", "ACID", "SQUARE", "GROWL", "REED", "HOLLOW", "SHRED", "QUAKE", "HOOVER"};
static struct { float k[4], wob, pwm; } h1_part[NPART];     /* the knobs, gliding; the slow clocks, in turns */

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

static void h1_block(track_t *t)
{
    uint32_t p = (uint32_t)(t - trk) % NPART, i;
    const float step = (float)CTL / (float)FS;
    for (i = 0; i < 4u; i++) h1_part[p].k[i] += ((float)t->p[P_E1 + i] * 0.01f - h1_part[p].k[i]) * 0.08f;
    h1_part[p].wob += (float)song.g[G_BPM] * (1.0f / 60.0f) * step;      /* QUAKE wobbles in time */
    h1_part[p].wob -= h1_floor(h1_part[p].wob);
    h1_part[p].pwm += 0.43f * step;              /* HOOVER's sweep: slow, and not in time */
    h1_part[p].pwm -= h1_floor(h1_part[p].pwm);
}
static void h1_note_on(track_t *t, voice_t *v)
{
    float *s = (float *)(void *)v->s;
    (void)t;
    s[3] = 0;                                    /* a moment ago */
    if (voice_was) return;                       /* (it sounded: its phases and filter go on) */
    s[0] = s[1] = s[2] = 0;
    v->ph[0] = 0;
    v->ph[1] = 1u << 30;
    v->ph[2] = v->age * 0x9E3779B9u;
    s[4] = (float)(v->ph[2] >> 8) * (1.0f / 16777216.0f);
}
static void h1_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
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
    s[3] = age + (float)n / (float)FS;
}

static const preset_t H1_PRESETS[] = {
    {"MOLTEN", {H1_MOLTEN, 35, 50, 0, 30, 0, 0, 0}, {0, 90, 100, 40}, 0, 1},
    {"GROWL", {H1_GROWL, 35, 50, 20, 30, 0, 0, 0}, {0, 90, 100, 40}, 0, 1},
    {"SHRED", {H1_SHRED, 35, 50, 10, 30, 0, 0, 0}, {0, 90, 100, 40}, 0, 1},
    {"QUAKE", {H1_QUAKE, 45, 45, 15, 20, 0, 0, 0}, {0, 90, 110, 45}, 0, 1},
};
static const engine_t ENG_H1 = {
    .name = "H1",
    .page_title = {"CARATTERE", "-"},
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
    .knob = {P_E1, P_E2, P_E3, P_E4},
    .keep = 0x1F,
};
