/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the song (included by punto.c).
 *
 * A song is up to eight blocks, A to H, each with three loops of its own (notes, lengths, scales), Storto and the
 * Klekiness it begins with (ALGORITHM moves it live, until another block comes; the block keeps its own). The sounds,
 * the volumes, the effects and the tempo are everybody's. Block b's notes are in Melodee's pattern b of the loops'
 * tracks; the rest of it is here, but for the block that plays: that is in punto itself, and comes here when it leaves.
 *
 * Another block begins at a Punto and nowhere else: the one the player launched, or, in SONG, the next active one when
 * this one has had its Punti. While a loop is being recorded, or is about to be, neither happens. A block with nothing
 * recorded has no Punto: it cannot be launched, and SONG passes over it. */
static void punto_song_copy(ploop_t *to, const ploop_t *l)      /* (by hand: a struct of volatiles copied whole is a call the audio code cannot make) */
{
    to->state = l->state; to->len = l->len; to->div = l->div; to->bars = l->bars; to->beats = l->beats;
}
static void punto_song_keep(void)                /* the block that plays, into its place */
{
    pblock_t *b = &psong.b[psong.cur];
    for (uint32_t k = 0; k < NLOOP; k++) { punto_song_copy(&b->loop[k], &punto.loop[k]); b->scale[k] = (uint8_t)punto_scale(k); }
    b->lead = punto.lead;
    b->storto = punto.storto;
}
static uint32_t punto_song_lcm(uint32_t n)       /* block n from Punto to Punto, sixteenths; 0: nothing recorded */
{
    uint32_t k, m = 0;
    if (n == psong.cur) return punto.lcm;
    for (k = 0; k < NLOOP; k++) {
        const ploop_t *l = &psong.b[n].loop[k];
        if (l->state == PT_PLAY) m = punto_meet(m, (uint32_t)l->beats * l->bars * (4u >> l->div));
    }
    return m;
}
static uint32_t punto_song_after(void)           /* the active block after this one, round and round */
{
    for (uint32_t i = 1; i < psong.n; i++) {
        uint32_t b = (psong.cur + i) % psong.n;
        if (!psong.b[b].off && punto_song_lcm(b)) return b;
    }
    return psong.cur;
}
static uint32_t punto_song_ahead(void)           /* the block that will come, as things are now */
{
    return psong.next < psong.n ? psong.next : psong.on ? punto_song_after() : psong.cur;
}
/* block n in place of the one there: audio ISR, or stopped and with its interrupts off. No loop is being recorded */
static void punto_song_to(uint32_t n)
{
    const pblock_t *b = &psong.b[n];
    uint32_t k;
    punto_song_keep();
    for (k = 0; k < NLOOP; k++) {
        mantra_home(k);
        pattern_apply(&trk[k], n);
        punto_song_copy(&punto.loop[k], &b->loop[k]);
        punto_scale_set(k, b->scale[k]);
    }
    psong.cur = (uint8_t)n;
    psong.round = 0;
    punto.lead = b->lead;
    punto.storto = b->storto;
    punto.klekiness = b->klek;
    punto_lcm();
}
/* before the loops advance by n: the Punto, if it is on the way, may be another block's. The new loops are put where the
 * old ones were, just short of it, so that what begins at the Punto begins as always */
static void punto_song_tick(uint32_t n)
{
    uint32_t k, to = psong.cur, end = punto.lcm ? punto.lcm : (punto.at | 3u) + 1u;     /* (a master started an empty block, it has no Punto: a quarter's end will do) */
    if (punto.starting) { psong.round = 0; return; }
    if (!song.playing || punto_busy() < NLOOP || (uint64_t)(end - punto.at) * PT_TICK > (uint64_t)punto.frac + n) return;
    if (psong.round < 255u) psong.round++;
    if (psong.next < psong.n) to = psong.next;
    else if (psong.on && punto.lcm && psong.round >= psong.b[psong.cur].punti) {
        to = punto_song_after();
        if (to == psong.cur) psong.round = 0;
    }
    psong.next = PB_NONE;
    if (to == psong.cur || !punto_song_lcm(to)) return;
    punto_song_to(to);
    punto.at = punto.lcm - 1u;
    punto.rounds = 254;                          /* (Mantra: it begins as it was recorded) */
    punto.cut = (uint8_t)(punto_held() ? punto_others_mask() : punto.cut & punto_others_mask());
    for (k = 0; k < NLOOP; k++) {
        track_t *t = &trk[k];
        if (punto.loop[k].state != PT_PLAY) continue;
        punto_align(t);
        recording_schedule[k].period = 0;
        recording_sync(t, punto_unit(t));
        recording_schedule[k].cursor = RECORD_MAX;        /* (its last instant was never played: nothing of it is heard) */
    }
}
/* ------------------------------------------------- from the main loop --- */
static int punto_song_open(uint32_t n)           /* stopped: block n at once */
{
    if (song.playing || cin_left || punto_busy() < NLOOP || n >= psong.n) return 0;
    if (n == psong.cur) return 1;
    uint32_t f = pattern_guard();
    punto_song_to(n);
    punto.at = punto.frac = 0;
    punto.starting = 1;                          /* (from its zero, even by a master's Continue) */
    for (uint32_t k = 0; k < NLOOP; k++) { trk[k].seq_idx = (uint16_t)(trk[k].p[P_SLEN] - 1); trk[k].seq_pos = 0x7FFFFFFFu; }
    pattern_unguard(f);
    return 1;
}
static int punto_song_fill(uint32_t from, uint32_t to)   /* the notes of block from into to (from PB_BLANK: none); 0: there is no room */
{
    for (uint32_t k = 0; k < NLOOP; k++) {
        if (pattern_copy(&trk[k], from, to)) return 0;
        for (uint32_t i = recording_head[k * NPAT + to]; i < RECORD_MAX; i = recording_next[i]) punto_drift[i] = 0;
    }
    return 1;
}
/* one more block at the end, empty or as the one that plays. 0 done, 1 no room, 2 something is being recorded */
static uint32_t punto_song_add(int copy, uint32_t punti)
{
    uint32_t to = psong.n, from = psong.cur, k;
    pblock_t *b = &psong.b[to % NBLOCK];
    if (to >= NBLOCK) return 1;
    if (punto_busy() < NLOOP) return 2;
    if (copy) {
        uint32_t f = pattern_guard();
        from = psong.cur;                        /* (a Punto may change it any time) */
        punto_song_keep();
        for (k = 0; k < NLOOP; k++) { punto_song_copy(&b->loop[k], &psong.b[from].loop[k]); b->scale[k] = psong.b[from].scale[k]; }
        b->lead = psong.b[from].lead;
        b->storto = psong.b[from].storto;
        b->klek = psong.b[from].klek;
        pattern_unguard(f);
        if (!punto_song_fill(from, to)) { punto_song_fill(PB_BLANK, to); return 1; }
    } else {
        static const ploop_t NEW = {PT_EMPTY, 8, 1, 1, 8};
        for (k = 0; k < NLOOP; k++) { punto_song_copy(&b->loop[k], &NEW); b->scale[k] = PUNTO_SCALE_NEW; }
        b->lead = b->storto = 0;
        b->klek = 50;
    }
    b->punti = (uint8_t)punti;
    b->off = 0;
    psong.n = (uint8_t)(to + 1u);
    return 0;
}
static void punto_song_reset(void)               /* one block, the one there is; stopped */
{
    uint32_t b, k, was = trk[0].pattern;
    psong.n = 1; psong.cur = psong.on = psong.round = 0; psong.next = PB_NONE;
    psong.b[0].punti = 1; psong.b[0].off = 0; psong.b[0].klek = punto.klekiness;
    if (was) {
        punto_song_fill(was, 0);
        for (k = 0; k < NLOOP; k++) pattern_apply(&trk[k], 0);
    }
    for (b = 1; b < NBLOCK; b++) punto_song_fill(PB_BLANK, b);
}
