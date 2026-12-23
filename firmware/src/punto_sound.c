/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the track's fuzz and filter, and the delay (punto_sound.h; audio only). */

/* mix.c, the track's own output before its volume and sends. d: its stereo side (0: none) */
static __attribute__((noinline, section(".audio_text"))) void punto_track_fx(uint32_t ti, int32_t *b, int32_t *d, uint32_t n)
{
    int32_t fuzz = psnd.v[ti][PS_FUZZ], want = (15 * 100 + psnd.v[ti][PS_CUT] * 112) * 256 / 100, res = psnd.v[ti][PS_RES], cut = psnd.cut[ti];
    uint32_t i;
    static int32_t fz[CTL];
    if (fuzz) {
        int32_t a = fuzz * 127 / 100, g = 4096 + a * a * 4, wet = clamp(fuzz * 8, 0, 256), k = ins_lpk(104);
        int32_t hp = psnd.hp[ti], lp = psnd.lp[ti], dc = psnd.dc[ti], pi = 0, po = 0;
        float gain = psnd.gain[ti], to;
        for (i = 0; i < n; i++) {
            int32_t x = clamp(b[i], -230000, 230000), y;
            hp += ((x * 256) - hp) >> 8;
            y = ins_shape(IT_FUZZ, ((clamp(x - (hp >> 8), -230000, 230000) >> 3) * (g >> 2)) >> 7, 0) * 16;
            lp += mulq16(y - lp, (uint32_t)k) * 2;
            y = lp >> 4;
            dc += ((y * 256) - dc) >> 9;
            y -= dc >> 8;
            pi = x > pi ? x : -x > pi ? -x : pi;
            po = y > po ? y : -y > po ? -y : po;
            b[i] = y;                            /* (the dry sound waits in fz) */
            fz[i] = x;
        }
        /* as loud as it came: fuzz squares a sound, at the same peak it is about twice as strong already */
        psnd.in[ti] = fm_maxf((float)pi, psnd.in[ti] * 0.997f);
        psnd.out[ti] = fm_maxf((float)po, psnd.out[ti] * 0.997f);
        to = psnd.out[ti] > 1.0f ? psnd.in[ti] * 0.7f / psnd.out[ti] : 1.0f;
        if (to > 2.0f) to = 2.0f;
        to = (to - gain) * (1.0f / (float)CTL);
        for (i = 0; i < n; i++) {
            gain += to;
            b[i] = fz[i] + ((((int32_t)((float)b[i] * gain) - fz[i]) * wet) >> 8);
        }
        psnd.gain[ti] = gain;
        psnd.hp[ti] = hp; psnd.lp[ti] = lp; psnd.dc[ti] = dc;
        if (d) for (i = 0; i < n; i++) d[i] = b[i] >> 1;         /* (one amplifier: it comes out in the middle) */
    }
    if (cut >= 127 << 8 && want >= 127 << 8 && !res) return;
    {
        float *f = psnd.f[ti], g, k = 1.414f - (float)res * 0.0125f, in = 1.0f - (float)res * 0.003f, a1, a2, a3;
        uint32_t ch;
        cut += clamp((want - cut) / 8 + (want > cut) - (want < cut), -1024, 1024);
        psnd.cut[ti] = (int16_t)cut;
        i = (uint32_t)cut >> 8;                  /* (the table of Melodee's own filters) */
        g = (float)SVF_G[i];
        if (i < 127u) g += (float)((SVF_G[i + 1u] - SVF_G[i]) * (cut & 255)) * (1.0f / 256.0f);
        g *= 1.0f / 4096.0f;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        for (ch = 0; ch < (d ? 2u : 1u); ch++, b = d) {          /* trapezoidal SVF, as dsp.c's */
            float z1 = f[2u * ch], z2 = f[2u * ch + 1u];
            for (i = 0; i < n; i++) {
                float v3 = (float)b[i] * in - z2, v1 = a1 * z1 + a2 * v3, v2 = z2 + a2 * z1 + a3 * v3;
                z1 = 2.0f * v1 - z1;
                z2 = 2.0f * v2 - z2;
                b[i] = (int32_t)v2;
            }
            if (z1 < 0.001f && z1 > -0.001f && z2 < 0.001f && z2 > -0.001f) z1 = z2 = 0;      /* (no denormals) */
            f[2u * ch] = z1; f[2u * ch + 1u] = z2;
        }
    }
}

/* the delay: a mono line at a quarter of the rate, repeats darkening. A new time is reached like a tape's: gliding.
 * f->pos: the write place; echo, rev_l: this and the last output; damp[0]: the repeats' low-pass; damp[1]: the input so
 * far; damp[2]: the delay now, 1/16 */
static __attribute__((noinline, section(".audio_text"))) void punto_delay_run(fx_state_t *f, int16_t *mem, uint32_t n, int32_t target)
{
    int32_t mix = f->mix, fb = f->character * 290, now = f->damp[2];
    uint32_t pos = f->pos, i;
    int32_t span = (int32_t)(beat_samples() / 4u * PD_TWELFTHS[(uint32_t)f->rate % PD_DIVS] / 12u);
    while (span > (int32_t)PD_LEN - 2) span /= 2;                /* (a slow tempo: the half of it, still in time) */
    span *= 16;
    if (!now) now = span;
    for (i = 0; i < n; i++) {
        f->damp[1] += (fx_left[i] + fx_right[i]) >> 1;
        if (++f->decim >= 4u) {
            uint32_t at = pos - (uint32_t)(now >> 4);
            int32_t a = mem[at & (PD_LEN - 1u)], b = mem[(at - 1u) & (PD_LEN - 1u)], y = a + (((b - a) * (now & 15)) >> 4);
            f->rev_l = f->echo;
            f->echo = y * 8;
            f->damp[0] += (y - f->damp[0]) * 5 / 8;
            mem[pos & (PD_LEN - 1u)] = (int16_t)softclip(clamp((f->damp[1] >> 5) + ((f->damp[0] * fb) >> 15), -65535, 65535));
            pos++;
            now += clamp(span - now, -4, 4);
            f->damp[1] = 0;
            f->decim = 0;
        }
        int32_t w = f->rev_l + (((f->echo - f->rev_l) * ((int32_t)f->decim + 1)) >> 2);
        fx_return(target, 0, 0, i, w, w, &mix);
    }
    f->pos = pos; f->mix = mix; f->damp[2] = now;
}

/* once a block: the knobs into Melodee's parameters */
static void punto_sound_block(void)
{
    static const uint8_t SEND[3] = {PS_CHORUS, PS_DELAY, PS_REVERB}, TYPE[3] = {FX_CHORUS, FX_ECHO, FX_REVERB};
    static const uint8_t TO[3] = {P_FXSEND, P_FXSEND2, P_FXSEND3};
    uint32_t i, s;
    song.g[G_FXMODE] = 1;
    for (s = 0; s < 3u; s++) {
        int16_t *g = &song.g[G_MFXTYPE + s * FX_PARAMS];
        for (i = 0; i < NPART; i++) {
            trk[i].p[TO[s]] = (int16_t)(psnd.v[i][SEND[s]] * 127 / 100);
            if (psnd.v[i][SEND[s]]) psnd.tail[s] = (uint16_t)(10u * FS / CTL);
        }
        if (psnd.tail[s]) psnd.tail[s]--;
        g[0] = psnd.tail[s] ? TYPE[s] : FX_OFF;
        g[1] = 127;
    }
    song.g[G_MFXRATE] = 50; song.g[G_MFXCHAR] = 80;
    song.g[G_MFX2RATE] = psnd.m[PM_TIME]; song.g[G_MFX2CHAR] = (int16_t)psnd.m[PM_REPEAT];
    song.g[G_MFX3RATE] = (int16_t)(60 + psnd.m[PM_SIZE] * 67 / 100); song.g[G_MFX3CHAR] = (int16_t)(127 - psnd.m[PM_TONE] * 127 / 100);
    for (i = 0; i < NPART; i++) {
        trk[i].p[P_FXTYPE] = psnd.v[i][PS_REL] ? FX_MIDIVERB : FX_OFF;
        trk[i].p[P_FXMIX] = (int16_t)(psnd.v[i][PS_REL] * 127 / 100);
    }
}
