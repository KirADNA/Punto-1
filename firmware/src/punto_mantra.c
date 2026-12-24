/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: Mantra (included by punto.c; audio ISR only).
 *
 * Mantra off, as at power-on, every loop goes round as it was recorded. On, a loop changes one small thing (a bar) each time it
 * starts again, and keeps it: a note is silent, or an octave away, or trades places with the next. So the loops drift from
 * their riffs, each at its own pace, never by more than half of their notes (then those that changed change again),
 * and at the Punto they are all themselves again. Where the Punto comes too soon for that, with one loop or with two
 * that are nearly alike, it is the first Punto after about eight rounds of the shortest.
 *
 * Only what is played changes (punto_drift, recording_fire), the recorded notes do not. Mantra off again, or notes
 * being added: the loop is as recorded from its next start. */
#define PM_ROUNDS 8u                             /* rounds of the shortest loop between two returns, */
#define PM_ENOUGH 4u                             /* .. unless the Punto alone gives it so many */
static uint32_t mantra_rng = 0x6C8E9CF5u;        /* (its own, as Klek's) */
static uint32_t mantra_rand(uint32_t n)
{
    mantra_rng ^= mantra_rng << 13; mantra_rng ^= mantra_rng >> 17; mantra_rng ^= mantra_rng << 5;
    return (mantra_rng >> 8) % n;
}
static uint32_t mantra_every(void)               /* a return at every so many Punti */
{
    uint32_t k, n, least = 0;
    for (k = 0; k < NLOOP; k++) if (punto.loop[k].state >= PT_REC) {
        n = punto_ticks(&trk[k]);
        if (!least || n < least) least = n;
    }
    n = least ? punto.lcm / least : 1u;
    return n >= PM_ENOUGH || !n ? 1u : (PM_ROUNDS + n - 1u) / n;
}
static void mantra_home(uint32_t k)              /* loop k as it was recorded */
{
    if (!((punto.drift >> k) & 1u)) return;
    for (uint32_t i = recording_head[recording_owner(&trk[k])]; i < RECORD_MAX; i = recording_next[i]) punto_drift[i] = 0;
    punto.drift &= (uint8_t)~(1u << k);
}
static uint16_t mantra_as(uint32_t i, int32_t up) /* what recorded note i is, up degrees (semitones, without a scale) */
{
    return (uint16_t)(PD_ON | (recording[i].pitch > 0 ? PD_QUARTER : 0u) | (uint32_t)((int32_t)recorded_note(&recording[i]) + up));
}
static void mantra_change(uint32_t k)            /* one more thing in loop k */
{
    track_t *t = &trk[k];
    uint32_t i, n = 0, changed = 0, most, again, pick, a = RECORD_MAX, b = RECORD_MAX, seen = 0, kind;
    for (i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i])
        if (recording_active(t, i)) { n++; changed += punto_drift[i] != 0; }
    if (!n) return;
    most = n < 2u ? 1u : n / 2u;
    again = changed >= most;
    pick = mantra_rand(again ? changed : n - changed);
    for (i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i])
        if (recording_active(t, i) && (punto_drift[i] != 0) == (int)again && seen++ == pick) a = i;
    if (a == RECORD_MAX) return;
    if (again || changed + 2u <= most) {         /* the next one, or the last before it: elsewhere, and another note */
        int after = 0;
        for (i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i]) {
            if (i == a) { after = 1; continue; }
            if (!recording_active(t, i) || (punto_drift[i] != 0) != (int)again || recorded_note(&recording[i]) == recorded_note(&recording[a]) ||
                punto_note_pos(t, i) == punto_note_pos(t, a)) continue;
            b = i;
            if (after) break;
        }
    }
    kind = n < 2u ? 1u : mantra_rand(3);
    if (kind == 2u && (b == RECORD_MAX || punto_drift[a] == mantra_as(b, 0))) kind = 1;
    if (kind == 0 && punto_drift[a] == PD_SILENT) kind = 1;
    if (kind == 0) punto_drift[a] = PD_SILENT;
    else if (kind == 2u) {
        punto_drift[a] = mantra_as(b, 0);
        punto_drift[b] = mantra_as(a, 0);
    } else {
        int32_t note = (int32_t)recorded_note(&recording[a]), up = (int32_t)scale_note_period(t) * (mantra_rand(2) ? 1 : -1);
        if (punto_drift[a] == mantra_as(a, up)) up = -up;
        if (note + up < 0 || note + up > 127) up = -up;
        punto_drift[a] = mantra_as(a, up);
    }
    punto.drift |= (uint8_t)(1u << k);
}
/* before the loops advance by n: what starts again on the way (so that its first note is already the new one) */
static void punto_mantra(uint32_t n)
{
    uint32_t k, at, passed;
    if (!song.playing || !punto.lcm) return;
    if (punto.starting) {
        for (k = 0; k < NLOOP; k++) mantra_home(k);
        punto.rounds = 0;
        return;
    }
    for (at = punto.at, passed = punto.frac + n; passed >= PT_TICK; passed -= PT_TICK) {
        int home = 0;
        ++at;
        if (at % punto.lcm == 0) {
            punto.rounds = punto.mantra ? (uint8_t)(punto.rounds + 1u) : 0;
            if (punto.rounds >= mantra_every()) { punto.rounds = 0; home = 1; }
        }
        for (k = 0; k < NLOOP; k++) {
            if (punto.loop[k].state < PT_PLAY || at % punto_ticks(&trk[k])) continue;
            if (home || !punto.mantra || punto.loop[k].state != PT_PLAY) mantra_home(k);
            else for (uint32_t i = 0; i < punto.loop[k].bars; i++) mantra_change(k);    /* (one a bar) */
        }
    }
}
