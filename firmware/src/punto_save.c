/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the one memory (included by punto_ui.c). SAVE held writes everything, power-on brings it back.
 *
 * It is a Melodee project named PUNTO-1, in the first slot that was free: the other projects are not touched, and a save
 * that is cut short leaves the one before. What Melodee's record has no place for goes where it keeps something PUNTO-1
 * never uses (PV_BANK too), the drum voicing of the three loops' tracks: a byte of 0..127 a drum for the level, .. for the decay. */
#define PV_NAME "PUNTO-1"
#define PV_VERSION 7u
#define PV_SCALES 85u                            /* after the rest, since v0.3: the loops' scales follow (Melodee's record has one for all) */
#define PV_SONG 86u                              /* .. and since v0.4: how many blocks, which one is here, SONG; the blocks are in */
#define PV_QUANT 87u                             /* .. and since v0.4.2: QUANT */
#define PV_KLEK 88u                              /* .. and since v0.5.1: the blocks' Klekiness, in their pattern after all the rest of them */
#define PV_OWN 89u                               /* .. and since v0.6: the loops' sounds' own knobs (punto_own.h) */
#define PV_BANK 15u                              /* .. this pattern of Klek's track, that nobody plays: four values a step */
static pattern_t pv_song __attribute__((section(".pool")));
#define PV_OWN_AT (1u + NPART * PS_N + PM_N + NPART + 8u + NLOOP * 4u + 1u + 1u + NLOOP + 1u + 3u + 2u + 1u)
#define PV_N (PV_OWN_AT + 1u + NLOOP * 4u)
_Static_assert(PV_N <= NLOOP * 32u, "what is ours fits in the loops' drum voicings");
/* the blocks to pv_song, or from it: a value after the other, 0..127 */
static void punto_save_one(uint32_t *i, int put, volatile uint8_t *v, uint32_t least, uint32_t max)
{
    step_t *s = &pv_song.step[*i / 4u];
    if (put) { s->time = ST_NOTE; s->n = 4; s->vel = 100; s->note[*i % 4u] = *v; }
    else *v = (uint8_t)clamp(s->note[*i % 4u], (int32_t)least, (int32_t)max);
    ++*i;
}
static void punto_save_blocks(int put, uint32_t n, int klek)       /* klek: they have a Klekiness each (else the one there is) */
{
    uint32_t b, i;
    for (b = i = 0; b < n; b++) {
        pblock_t *q = &psong.b[b];
        for (uint32_t k = 0; k < NLOOP; k++) {
            ploop_t *l = &q->loop[k];
            punto_save_one(&i, put, &l->state, 0, PT_PLAY);
            punto_save_one(&i, put, &l->len, 1, NSTEP);
            punto_save_one(&i, put, &l->div, 0, 2);
            punto_save_one(&i, put, &l->bars, 1, 8);
            punto_save_one(&i, put, &q->scale[k], 0, PUNTO_SCALES - 1u);
            if (put) continue;
            if (l->state != PT_PLAY) l->state = PT_EMPTY;
            if ((uint32_t)l->len * l->bars > NSTEP) l->bars = 1;
            l->beats = l->len;
        }
        punto_save_one(&i, put, &q->lead, 0, NLOOP);
        punto_save_one(&i, put, &q->storto, 0, 127);
        punto_save_one(&i, put, &q->punti, 1, 99);
        punto_save_one(&i, put, &q->off, 0, 1);
    }
    for (b = 0; b < n; b++)
        if (klek) punto_save_one(&i, put, &psong.b[b].klek, 0, 100);
        else psong.b[b].klek = punto.klekiness;
}
_Static_assert(NBLOCK * (NLOOP * 5u + 5u) <= NSTEP * 4u, "the blocks fit in a pattern");
static uint32_t punto_save_slot(void)            /* PROJ_SLOTS: none yet */
{
    uint32_t i, k;
    for (i = 0; i < PROJ_SLOTS; i++) {
        if (!project_used(i)) continue;
        const char *n = proj_meta[i].name;
        for (k = 0; k < sizeof PV_NAME && n[k] == PV_NAME[k]; k++) ;
        if (k == sizeof PV_NAME) break;
    }
    return i;
}
static int8_t *punto_save_at(uint32_t i) { return &drum_patch[i / 32u].c[i % 16u][i % 32u < 16u ? 3 : 1]; }
static void punto_save_put(uint32_t *i, uint32_t v)
{
    int8_t *b = punto_save_at(*i);
    *b = (int8_t)((int32_t)(v & 127u) - (*i % 32u < 16u ? 0 : 64));
    ++*i;
}
static uint32_t punto_save_get(uint32_t *i, uint32_t max)
{
    uint32_t v = (uint32_t)(*punto_save_at(*i) + (*i % 32u < 16u ? 0 : 64));
    ++*i;
    return v < max ? v : max;
}
/* 0 saved, 1 it plays (writing the flash stops the sound), 2 not saved, 3 no slot free */
static uint32_t punto_save(void)
{
    uint32_t slot = punto_save_slot(), i = 0, k, j;
    if (transport_busy()) return 1;
    if (slot == PROJ_SLOTS) {
        slot = project_free_slot();
        if (project_used(slot) || project_old(slot)) return 3;
    }
    memset(drum_patch, 0, NLOOP * sizeof drum_patch[0]);
    punto_save_put(&i, PV_VERSION);
    for (k = 0; k < NPART; k++) for (j = 0; j < PS_N; j++) punto_save_put(&i, psnd.v[k][j]);
    for (j = 0; j < PM_N; j++) punto_save_put(&i, psnd.m[j]);
    for (k = 0; k < NPART; k++) punto_save_put(&i, pu.sound[k]);
    punto_save_put(&i, punto.klekiness);
    punto_save_put(&i, punto.storto);
    punto_save_put(&i, punto.mantra);
    punto_save_put(&i, punto.swing);
    punto_save_put(&i, (uint32_t)(punto_key + 12));
    punto_save_put(&i, punto.lights);
    punto_save_put(&i, punto.theme);
    punto_save_put(&i, punto.toy);
    for (k = 0; k < NLOOP; k++) {
        const ploop_t *l = &punto.loop[k];
        punto_save_put(&i, l->state >= PT_PLAY);
        punto_save_put(&i, l->len);
        punto_save_put(&i, l->div);
        punto_save_put(&i, l->bars);
    }
    punto_save_put(&i, punto.lead);
    punto_save_put(&i, PV_SCALES);
    for (k = 0; k < NLOOP; k++) punto_save_put(&i, punto_scale(k));
    punto_save_put(&i, PV_SONG);
    punto_save_put(&i, psong.n);
    punto_save_put(&i, psong.cur);
    punto_save_put(&i, psong.on);
    punto_save_put(&i, PV_QUANT);
    punto_save_put(&i, punto.quant);
    punto_save_put(&i, PV_KLEK);
    punto_save_put(&i, PV_OWN);                  /* (at PV_OWN_AT) */
    for (k = 0; k < NLOOP; k++) for (j = 0; j < 4u; j++) punto_save_put(&i, punto_own(k, j));
    punto_song_keep();
    pattern_read(KLEK, PB_BLANK, &pv_song);      /* (blank) */
    punto_save_blocks(1, psong.n, 1);
    if (!pattern_write(KLEK, PV_BANK, &pv_song)) return 3;
    return project_save_as(slot, PV_NAME) ? 2u : 0u;
}
/* power-on, or a test: the saved music, stopped */
static int punto_load(void)
{
    uint32_t slot = punto_save_slot(), i = 0, k, j;
    if (slot == PROJ_SLOTS) return 0;
    project_load(slot);
    if (proj_cur != slot) return 0;              /* (it could not be read) */
    song.ntrk = NPART;
    if (punto_save_get(&i, 127) != PV_VERSION) {     /* (nor its notes, that no loop would own) */
        fm1_irq_off();
        for (k = 0; k < NLOOP; k++) punto_wipe(k);
        fm1_irq_on();
        punto_song_reset();
        return 0;
    }
    fm1_irq_off();
    for (k = 0; k < NPART; k++) for (j = 0; j < PS_N; j++) psnd.v[k][j] = (uint8_t)punto_save_get(&i, 100);
    for (j = 0; j < PM_N; j++) psnd.m[j] = (uint8_t)punto_save_get(&i, j == PM_TIME ? PD_DIVS - 1u : 100u);
    for (k = 0; k < NPART; k++) {                /* its place on the list, which another version may have changed */
        uint32_t n = punto_sounds_all(k), s = punto_save_get(&i, n);
        if (!s || PUNTO_SOUND[k][s - 1u].engine != trk[k].eng_req || PUNTO_SOUND[k][s - 1u].preset != trk[k].preset)
            for (s = 1; s < n && (PUNTO_SOUND[k][s - 1u].engine != trk[k].eng_req || PUNTO_SOUND[k][s - 1u].preset != trk[k].preset); s++) ;
        pu.sound[k] = (uint8_t)s;
        psnd.trim[k] = PUNTO_SOUND[k][s - 1u].gain;
        punto_tone(k);                           /* (saved before the guitars were changed) */
    }
    punto.klekiness = (uint8_t)punto_save_get(&i, 100);
    punto.storto = (uint8_t)punto_save_get(&i, 127);
    punto.turn = 0;
    punto.mantra = (uint8_t)punto_save_get(&i, 1);
    punto.swing = (uint8_t)punto_save_get(&i, 100);
    int32_t key = (int32_t)punto_save_get(&i, 24) - 12;     /* (up to v0.5.2 an octave each way: the same note, nearer) */
    punto_key = (int8_t)(key < PK_LOW ? key + 12 : key > PK_HIGH ? key - 12 : key);
    punto.lights = (uint8_t)punto_save_get(&i, 2);
    punto.theme = (uint8_t)punto_save_get(&i, PUNTO_THEMES - 1u);
    punto.toy = (uint8_t)punto_save_get(&i, PUNTO_TOYS - 1u);
    punto.drift = punto.rounds = 0;
    memset(punto_drift, 0, sizeof punto_drift);
    for (k = 0; k < NLOOP; k++) {
        ploop_t *l = &punto.loop[k];
        uint32_t closed = punto_save_get(&i, 1);
        l->len = (uint8_t)punto_save_get(&i, NSTEP);
        l->div = (uint8_t)punto_save_get(&i, 2);
        l->bars = (uint8_t)punto_save_get(&i, 8);
        if (!l->len) l->len = 1;
        if (!l->bars) l->bars = 1;
        if (closed) {
            l->div = (uint8_t)clamp(trk[k].p[P_SDIV], 0, 2);
            if ((int32_t)l->len * l->bars != trk[k].p[P_SLEN]) { l->len = (uint8_t)clamp(trk[k].p[P_SLEN], 1, NSTEP); l->bars = 1; }
        }
        l->beats = l->len;
        l->state = closed ? PT_PLAY : PT_EMPTY;
    }
    punto.lead = (uint8_t)punto_save_get(&i, NLOOP);
    trk[KLEK].p[P_QUANT] = Q_OFF;                /* (nor a scale for him) */
    if (punto_save_get(&i, 127) == PV_SCALES)    /* (else as it was: semitones, and what is empty begins anew) */
        for (k = 0; k < NLOOP; k++) punto_scale_set(k, punto_save_get(&i, PUNTO_SCALES - 1u));
    else for (k = 0; k < NLOOP; k++) trk[k].p[P_QUANT] = Q_OFF;
    j = 0;
    punto.quant = PQ_OFF;
    if (punto_save_get(&i, 127) == PV_SONG) {
        uint32_t n = punto_save_get(&i, 127), cur = punto_save_get(&i, 127), on = punto_save_get(&i, 1);
        if (punto_save_get(&i, 127) == PV_QUANT) punto.quant = (uint8_t)punto_save_get(&i, PQ_N - 1u);
        if (n && n <= NBLOCK && cur < n && trk[0].pattern == cur && trk[1].pattern == cur && trk[2].pattern == cur) {
            pattern_read(KLEK, PV_BANK, &pv_song);
            punto_save_blocks(0, n, punto_save_get(&i, 127) == PV_KLEK);
            psong.n = (uint8_t)n; psong.cur = (uint8_t)cur; psong.next = PB_NONE; psong.round = 0;
            psong.on = (uint8_t)on;
            j = 1;
        }
    }
    i = PV_OWN_AT;                               /* (an older save: as its sounds are) */
    if (punto_save_get(&i, 127) == PV_OWN)
        for (k = 0; k < NLOOP; k++) for (uint32_t q = 0; q < 4u; q++) punto_own_keep(k, q, punto_save_get(&i, 127));
    else for (k = 0; k < NLOOP; k++) punto_own_reset(k);
    punto.at = punto.frac = 0;
    punto.cut = punto.hand = 0;
    punto_lcm();
    fm1_irq_on();
    if (!j) punto_song_reset();                  /* (a save from before the song, or by an older version: one block) */
    return 1;
}
