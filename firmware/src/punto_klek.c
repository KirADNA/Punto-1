/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: Klek, the drummer, and the Taglio (included by punto.c; audio ISR only).
 *
 * Nobody programs Klek: he counts the first loop, bar by bar, in groups of two and three (7/8 is 2+2+3), kick on the first beat of
 * the group and snare on every other one, a hat on every beat. With two loops or more he plays into the Punto over its
 * last quarter and marks it. He comes in once a loop has closed; at volume 0 he is not there.
 * KLEKINESS: 0 the groups' kicks alone; 50 plain time; 100 all he has. Nothing enters at once: each part comes in over
 * a stretch of the knob, first now and then and softly, at last always and in full (klek_part). In this order: snares,
 * roll, hats; doubled hats and a longer roll, ghost notes, more kicks, fills at the end of the first loop's rounds.
 *
 * The Taglio, while ARP is held, leaves the first loop alone. The others go on silently. After it they come back one at
 * a time, each at a start of the first loop: Klek at its next bar, then a loop where it starts together with the first.
 *
 * Playing by hand: a key on a track that is going round silences its loop (or Klek), which goes on unheard and is back
 * at its own next start (Klek: the next bar) at which no key is down. Not while recording. */
/* ---------------------------------------------------------------- Klek --- */
enum { KK_KICK = 36, KK_SNARE = 38, KK_TOM = 45, KK_HAT = 42, KK_OPEN = 46, KK_CRASH = 49 };
static uint8_t klek_seen[256] __attribute__((section(".pool")));    /* what he struck, a bit each, at every sixteenth of the first loop: NOTES shows it */
static uint32_t klek_struck, klek_round;         /* .. how often it has changed; for a loop this long */
static uint8_t klek_at;
static uint8_t klek_on[4], klek_n, klek_fill;    /* struck at the last sixteenth; filling up to the round's end */
static uint32_t klek_rng = 0x2545F491u;          /* (his own: the engines' sequence is not disturbed) */

/* His groups of the first loop, n beats of div as ploop_t, from its start: their sizes in sixteenths -> g, how many.
 * STORTO (turn > 0) moves the accents, the length stays: at each turn the last group comes to the front, 2+2+3, 3+2+2,
 * 2+3+2. Groups all alike would not notice: they are first made uneven, 2+2+2+2 is 3+3+2 (a loop of quarters in eighths) */
#define KG_MAX 128u
static uint32_t klek_groups(uint32_t n, uint32_t div, uint32_t turn, uint8_t g[KG_MAX])
{
    uint32_t m = 0, left, i, even = 1, unit = div == 2u ? 1u : 2u, beat = 4u >> div;
    for (left = n; left; left -= i) {
        if (!div || left < 2u) i = 1;            /* quarters: each its own */
        else if (div == 1u) i = left == 3u || n == 6u || n == 12u ? 3u : 2u;
        else i = left <= 4u ? left : left <= 6u ? 3u : 4u;
        g[m++] = (uint8_t)(i * beat);
        even &= g[m - 1u] == g[0];
    }
    if (!turn) return m;
    if (even) {
        uint32_t threes, u = n * beat / unit, big = g[0] / unit;      /* in eighths, or a sixteenths' loop's own */
        if (u < 3u) return m;
        m = 0;
        if (u == 3u) { g[m++] = 2; g[m++] = 1; }
        else if (u == 4u) { g[m++] = 3; g[m++] = 1; }
        else if (u == 6u) { g[m++] = 4; g[m++] = 2; }
        else {
            threes = big == 4u && u >= 16u ? 4u : 2u;                 /* 4+4+4+4: 3+3+3+3+4 */
            for (i = 0; i < threes; i++) g[m++] = 3;
            for (left = u - 3u * threes; left; left -= i) { i = threes == 4u ? 4u : left == 3u ? 3u : 2u; g[m++] = (uint8_t)i; }
        }
        for (i = 0; i < m; i++) g[i] = (uint8_t)(g[i] * unit);
        turn--;                                  /* (uneven as it is) */
    }
    for (turn %= m; turn; turn--) {
        uint8_t last = g[m - 1u];
        for (i = m - 1u; i; i--) g[i] = g[i - 1u];
        g[0] = last;
    }
    return m;
}
static uint32_t punto_bar(uint32_t k) { return punto.loop[k].beats * (punto_unit(&trk[k]) / PT_TICK); }  /* sixteenths */
static uint32_t klek_turns(uint32_t n, uint32_t div)    /* how many ways there are to bend them */
{
    uint8_t g[KG_MAX];
    uint32_t m = klek_groups(n, div, 0, g), i, even = 1;
    for (i = 1; i < m; i++) even &= g[i] == g[0];
    if (!even) return m - 1u;
    m = klek_groups(n, div, 1, g);
    for (i = 1; i < m; i++) if (g[i] != g[0]) return m;
    return 0;                                    /* (too short) */
}
static int klek_may(int32_t percent)
{
    klek_rng ^= klek_rng << 13; klek_rng ^= klek_rng >> 17; klek_rng ^= klek_rng << 5;
    return (int32_t)(klek_rng % 100u) < percent;
}
static void klek_hit(uint32_t note, uint32_t vel)
{
    vel = (uint32_t)clamp((int32_t)(vel * (70u + punto.klekiness * 3u / 5u) / 100u), 1, 127);
    if (klek_n >= NELEM(klek_on)) return;
    klek_seen[klek_at] |= (uint8_t)(1u << (note == KK_KICK ? 0 : note == KK_SNARE ? 1 : note == KK_TOM ? 2 : note == KK_HAT ? 3 : note == KK_OPEN ? 4 : 5));
    trk_note_on(&trk[KLEK], note, vel);
    klek_on[klek_n++] = (uint8_t)note;
}
/* a part that comes in from Klekiness a to b: struck this time? */
static int klek_part(uint32_t note, uint32_t vel, int32_t a, int32_t b)
{
    int32_t in = clamp((punto.klekiness - a) * 100 / (b - a), 0, 100);
    if (!klek_may(in)) return 0;
    klek_hit(note, vel * (uint32_t)(40 + in * 3 / 5) / 100u);
    return 1;
}
static void klek_let_go(void)
{
    while (klek_n) trk_note_off(&trk[KLEK], klek_on[--klek_n]);
}
static void klek_tick(void)                      /* punto.at has just begun */
{
    uint32_t f = punto_first(), n, div, beat, at, b, j, m, round, in = 0, left, more, roll;
    uint8_t g[KG_MAX];
    int32_t kk = punto.klekiness;
    klek_let_go();
    if (f < NLOOP) {
        round = punto_ticks(&trk[f]);
        if (round != klek_round) { klek_round = round; memset(klek_seen, 0, sizeof klek_seen); }
        klek_at = (uint8_t)(punto.at % round);
        klek_seen[klek_at] = 0;
        klek_struck++;
    }
    if (f < NLOOP && punto.at % punto_bar(f) == 0) {
        m = klek_turns(punto.loop[f].beats, (uint32_t)trk[f].p[P_SDIV]);
        if (punto.storto > m) punto.storto = (uint8_t)m;     /* (other beats since: there are fewer ways) */
        punto.turn = punto.storto;
    }
    if (f == NLOOP || !punto.klek || ((punto.cut | punto.hand) >> KLEK) & 1u) return;
    n = punto.loop[f].beats; div = (uint32_t)trk[f].p[P_SDIV];
    beat = 4u >> div;                            /* a beat in sixteenths */
    at = punto.at % (n * beat);
    round = punto_ticks(&trk[f]);                /* (all its bars) */
    more = punto.lcm > round;                 /* the Punto is not just this loop's start */
    left = punto.lcm - punto.at;
    m = klek_groups(n, div, punto.turn, g);
    for (b = j = 0; j < m; b += g[j++]) {        /* the group this sixteenth is in */
        in = at - b;
        if (in < g[j]) break;
    }
    if (more && !punto.at) {                     /* the Punto */
        klek_hit(KK_KICK, 127);
        klek_hit(KK_CRASH, 127);
        return;
    }
    roll = kk <= 50 || punto.lcm < 16u ? 4u : 4u + (uint32_t)(kk - 50) * 4u / 50u;
    if (more && left <= roll && klek_part(KK_SNARE, 120u - left * 48u / roll, 10, 45)) {                  /* .. and the way into it */
        if (left == 1u) klek_hit(KK_OPEN, 100);
        return;
    }
    if (!in) {
        int snare = (m & 1u) && j + 3u >= m ? j && j + 1u == m : (int)(j & 1u);   /* (an odd number: .. kick kick snare) */
        if (snare) klek_part(KK_SNARE, 108, 0, 35);
        else klek_hit(KK_KICK, j ? 100 : 120);
    }
    left = round - punto.at % round;                      /* the end of the round */
    if (left == 4u) klek_fill = round >= 8u && klek_may(kk - 65);
    if (left > 4u) klek_fill = 0;
    if (klek_fill) {
        if (in) klek_hit(left & 1u ? KK_TOM : KK_SNARE, 100);
        return;
    }
    if (!(in & 1u)) klek_part(KK_HAT, in ? 56 : 80, 15, 50);
    else klek_part(KK_HAT, 40, 50, 95);
    if (in && klek_may(kk - 50)) klek_hit(KK_SNARE, 44);
    else if (in && klek_may(kk - 75)) klek_hit(KK_KICK, 84);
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
static int punto_keys(uint32_t k) { return (live_held[k][0] | live_held[k][1] | live_held[k][2] | live_held[k][3]) != 0; }
static void punto_hand(void)                     /* once a block: who has begun to play over their own loop */
{
    for (uint32_t k = 0; k <= KLEK; k++) {
        uint32_t i, down = 0, on = song.playing && (k == KLEK ? punto.klek : punto.loop[k].state == PT_PLAY);
        for (i = 0; i < 4u; i++) {
            down |= live_held[k][i] & ~punto.keys[k][i];
            punto.keys[k][i] = live_held[k][i];
        }
        if (k == KLEK && punto.struck) punto.struck = 0, down = 1;
        if (!on) punto.hand &= (uint8_t)~(1u << k);
        else if (down && !((punto.hand >> k) & 1u)) {
            if (k < NLOOP) punto_silence(k);     /* (a drum just rings out) */
            punto.hand |= (uint8_t)(1u << k);
        }
    }
}
static uint32_t punto_others_mask(void)          /* bit a track: what the Taglio silences, all that plays but the first loop */
{
    uint32_t f = punto_first(), all = punto.klek ? 1u << KLEK : 0u, k;
    for (k = 0; k < NLOOP; k++) if (punto.loop[k].state >= PT_REC && k != f) all |= 1u << k;
    return all;
}
static void punto_cut(void)                      /* once a block */
{
    uint32_t all, k, any = 0;
    for (k = 0; k < NLOOP; k++) any |= punto.loop[k].state >= PT_PLAY;
    punto.klek = any && trk[KLEK].p[P_LEVEL] > 0;
    all = punto_others_mask();
    punto.cut &= (uint8_t)all;
    if (!song.playing) {
        punto.cut = 0;
        klek_let_go();
    } else if (punto_held()) {
        for (k = 0; k <= KLEK; k++) if ((all & ~punto.cut) >> k & 1u) punto_silence(k);
        punto.cut = (uint8_t)all;
    }
}
/* before the loops advance by n: who comes back at a start on the way (so that its first note sounds) */
static void punto_return(uint32_t n)
{
    uint32_t f, k, at, passed;
    if (!(punto.cut | punto.hand) || !song.playing || punto.starting) return;
    f = punto_first();
    if (f == NLOOP) return;
    for (at = punto.at, passed = punto.frac + n; passed >= PT_TICK; passed -= PT_TICK) {
        ++at;
        for (k = 0; k <= KLEK; k++)
            if ((punto.hand >> k) & 1u && !punto_keys(k) && at % (k == KLEK ? punto_bar(f) : punto_ticks(&trk[k])) == 0)
                punto.hand &= (uint8_t)~(1u << k);
        if (punto_held() || at % punto_bar(f)) continue;
        if ((punto.cut >> KLEK) & 1u) { punto.cut &= (uint8_t)~(1u << KLEK); continue; }
        if (at % punto_ticks(&trk[f])) continue;
        for (k = 0; k < NLOOP; k++)
            if ((punto.cut >> k) & 1u && at % punto_ticks(&trk[k]) == 0) { punto.cut &= (uint8_t)~(1u << k); break; }
    }
}
