/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: Klek, the drummer, and the Taglio (included by punto.c; audio ISR only).
 *
 * Nobody programs Klek: he counts the first loop, in groups of two and three (7/8 is 2+2+3), kick on the first beat of
 * the group and snare on every other one, a hat on every beat. With two loops or more he plays into the Punto over its
 * last quarter and marks it. He comes in once a loop has closed; at volume 0 he is not there.
 *
 * The Taglio, while ARP is held, leaves the first loop alone. The others go on silently. After it they come back one at
 * a time, each at a start of the first loop: Klek at the next one, then a loop where it starts together with the first. */
static uint32_t punto_first(void)                /* the loop that gives the metre (NLOOP: none) */
{
    uint32_t k;
    for (k = 0; k < NLOOP && punto.loop[k].state < PT_REC; k++) ;
    return k;
}

/* ---------------------------------------------------------------- Klek --- */
enum { KK_KICK = 36, KK_SNARE = 38, KK_HAT = 42, KK_OPEN = 46, KK_CRASH = 49 };
static uint8_t klek_on[4], klek_n;               /* struck at the last sixteenth */

/* the size of the next group: n beats in all, left still to group, div as ploop_t */
static uint32_t klek_group(uint32_t n, uint32_t left, uint32_t div)
{
    if (!div || left < 2u) return 1;             /* quarters: each its own */
    if (div == 1u) return left == 3u || n == 6u || n == 12u ? 3u : 2u;
    return left <= 4u ? left : left <= 6u ? 3u : 4u;
}
static void klek_hit(uint32_t note, uint32_t vel)
{
    if (klek_n >= NELEM(klek_on)) return;
    trk_note_on(&trk[KLEK], note, vel);
    klek_on[klek_n++] = (uint8_t)note;
}
static void klek_let_go(void)
{
    while (klek_n) trk_note_off(&trk[KLEK], klek_on[--klek_n]);
}
static void klek_tick(void)                      /* punto.at has just begun */
{
    uint32_t f = punto_first(), n, div, beat, at, b, j, m, g, in = 0, left, more;
    klek_let_go();
    if (f == NLOOP || !punto.klek || (punto.cut >> KLEK) & 1u) return;
    n = (uint32_t)trk[f].p[P_SLEN]; div = (uint32_t)trk[f].p[P_SDIV];
    beat = 4u >> div;                            /* a beat in sixteenths */
    at = punto.at % (n * beat);
    more = punto.lcm > n * beat;                 /* the Punto is not just this loop's start */
    left = punto.lcm - punto.at;
    for (b = m = 0; b < n; m++) b += klek_group(n, n - b, div);
    for (b = j = 0; b < n; b += g, j++) {        /* the group this beat is in */
        g = klek_group(n, n - b, div);
        in = at - b * beat;
        if (in < g * beat) break;
    }
    if (more && !punto.at) {                     /* the Punto */
        klek_hit(KK_KICK, 127);
        klek_hit(KK_CRASH, 127);
        return;
    }
    if (more && left <= 4u) {                    /* .. and the way into it */
        klek_hit(KK_SNARE, 120u - left * 12u);
        if (left == 1u) klek_hit(KK_OPEN, 100);
        return;
    }
    if (!in) {
        int snare = (m & 1u) && j + 3u >= m ? j && j + 1u == m : (int)(j & 1u);   /* (an odd number: .. kick kick snare) */
        klek_hit(snare ? KK_SNARE : KK_KICK, snare ? 108u : j ? 100u : 120u);
    }
    if (!(in & 1u)) klek_hit(KK_HAT, in ? 56 : 80);
}

/* -------------------------------------------------------------- Taglio --- */
static int punto_held(void) { return (fm1_in.buttons & punto.arp_mask) != 0; }
static void punto_silence(uint32_t k)            /* track k's own notes end now; the ones under a finger go on */
{
    track_t *t = &trk[k];
    if (k < NLOOP)
        for (uint32_t i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i]) recording_end(t, i);
    for (uint32_t i = 0; i < NVOICE; i++) {
        uint32_t note = t->v[i].note & 127u;
        if (t->v[i].active && !((live_held[k][note >> 5] >> (note & 31u)) & 1u)) voice_kill(&t->v[i]);
    }
}
static void punto_cut(void)                      /* once a block */
{
    uint32_t f = punto_first(), all = 0, k, any = 0;
    for (k = 0; k < NLOOP; k++) {
        if (punto.loop[k].state >= PT_REC && k != f) all |= 1u << k;
        any |= punto.loop[k].state >= PT_PLAY;
    }
    punto.klek = any && trk[KLEK].p[P_LEVEL] > 0;
    if (punto.klek) all |= 1u << KLEK;
    punto.cut &= (uint8_t)all;
    if (!song.playing) {
        punto.cut = 0;
        klek_let_go();
    } else if (punto_held()) {
        for (k = 0; k <= KLEK; k++) if ((all & ~punto.cut) >> k & 1u) punto_silence(k);
        punto.cut = (uint8_t)all;
    }
}
/* before the loops advance by n: who comes back at a start of the first loop on the way (so that its first note sounds) */
static void punto_return(uint32_t n)
{
    uint32_t f, k, at, passed;
    if (!punto.cut || !song.playing || punto.starting || punto_held()) return;
    f = punto_first();
    if (f == NLOOP) return;
    for (at = punto.at, passed = punto.frac + n; passed >= PT_TICK; passed -= PT_TICK) {
        if (++at % punto_ticks(&trk[f])) continue;
        if ((punto.cut >> KLEK) & 1u) { punto.cut &= (uint8_t)~(1u << KLEK); continue; }
        for (k = 0; k < NLOOP; k++)
            if ((punto.cut >> k) & 1u && at % punto_ticks(&trk[k]) == 0) { punto.cut &= (uint8_t)~(1u << k); break; }
    }
}
