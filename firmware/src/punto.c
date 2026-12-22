/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: a loop of free length, on Melodee's sequencer (included by seq.c; audio ISR only).
 *
 * REC on an empty loop arms it: the first note starts the clock and is the loop's zero. REC again closes the loop at
 * the nearest eighth, 1..NSTEP of them. Pressed early, the take runs on to that eighth; pressed late, the playhead goes
 * to where it would be had the loop closed in time, so the tempo never slips. Notes are Melodee's recorded notes, each
 * at the time it was played: only the loop's length is rounded. REC on a closed loop adds notes at once.
 *
 * A pattern step is an eighth, so NSTEP steps are the longest loop; a take that gets there closes by itself. */
#define PT_FL_HELD 32u                   /* recording_flags: a held note set aside while the take is sealed */

static track_t *punto_trk(void) { return &trk[0]; }
static uint32_t punto_unit(void) { return seq_div_samples(PT_DIV); }
static uint32_t punto_pos(const track_t *t)      /* the playhead from the loop's zero, clock units */
{
    return t->seq_pos >= 0x7FFFFFFFu ? 0u : t->seq_idx * punto_unit() + t->seq_pos;
}
static uint32_t punto_round(uint32_t pos)        /* the eighths a take of this length closes at */
{
    return (uint32_t)clamp((int32_t)((pos + punto_unit() / 2u) / punto_unit()), 1, NSTEP);
}
static uint32_t punto_note_pos(uint32_t i)
{
    return recorded_step(&recording[i]) * punto_unit() +
           (uint32_t)((uint64_t)recording[i].on * punto_unit() / RECORD_UNIT);
}

/* Another note of i's pitch within 1/32 of place at (RECORD_MAX: none): the loop's "one", played again by a player who
 * went round before pressing REC */
static uint32_t punto_twin(const track_t *t, uint32_t i, int32_t at, uint32_t n)
{
    int32_t near = (int32_t)(punto_unit() / 4u);
    for (uint32_t j = recording_head[recording_owner(t)]; j < RECORD_MAX; j = recording_next[j]) {
        int32_t d = (int32_t)punto_note_pos(j) - at;
        if (j != i && recorded_step(&recording[j]) < n && recorded_note(&recording[j]) == recorded_note(&recording[i]) &&
            d < near && d > -near)
            return j;
    }
    return RECORD_MAX;
}

/* The pattern is n steps long from now (P_SLEN is n already): what was played past its end belongs to its beginning.
 * Then the overview (which owns the notes: recording_active) is rebuilt over the new length. */
static void punto_fold(track_t *t, uint32_t n)
{
    uint32_t end = n * punto_unit();
    if (t->rh_n) t->rh_start = (uint8_t)(t->rh_start % n);
    t->rskip_idx = (uint8_t)(t->rskip_idx % n);
    for (uint32_t i = recording_head[recording_owner(t)]; i < RECORD_MAX;) {
        uint32_t next = recording_next[i], step = recorded_step(&recording[i]), at = punto_note_pos(i), twin;
        if (step >= n) {
            twin = punto_twin(t, i, (int32_t)(at - end), n);
            if (twin < RECORD_MAX) {
                recording_flags[twin] |= 4u;            /* (just heard, from the key) */
                recording_remove(t, i);
            } else {
                recording_unlink(i);
                recorded_set_step(&recording[i], (step - n) % n, 0, 0);
                recording_insert(t, i);
                recording_live_add(i);
                recording_flags[i] |= 4u;
            }
        } else if (at + punto_unit() / 4u > end && punto_twin(t, i, (int32_t)(at - end), n) < RECORD_MAX) {
            recording_remove(t, i);                     /* the "one" anticipated */
        } else if (step + 1u == n && recorded_rounded(&recording[i]))
            recorded_set_step(&recording[i], step, 1, 1);
        i = next;
    }
    for (uint32_t i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i]) {
        step_t *s = &t->step[recording_view(t, &recording[i])];
        s->time = ST_NOTE;
        s->flags |= SF_RECORDED;
    }
    recording_pitch_invalidate();
    recording_schedule[trk_index(t)].period = recording_schedule[trk_index(t)].ordered_period = 0;
    seq_erase_rebuild(t, ~(uint64_t)0);
}

/* Recording ends, but a note still under a finger keeps its real length: it is finished by the key-up. */
static void punto_disarm(track_t *t)
{
    uint32_t i, owner = recording_owner(t);
    for (i = recording_head[owner]; i < RECORD_MAX; i = recording_next[i])
        if (recording_flags[i] & 1u) recording_flags[i] ^= 1u | PT_FL_HELD;
    rec_disarm(t);
    for (i = recording_head[owner]; i < RECORD_MAX; i = recording_next[i])
        if (recording_flags[i] & PT_FL_HELD) recording_flags[i] ^= 1u | PT_FL_HELD;
}

static void punto_record(track_t *t)             /* record from now, not from the loop's zero, until punto_disarm */
{
    uint8_t bit = (uint8_t)(1u << trk_index(t));
    rec_set(t, 1);
    song.rec_wait &= (uint8_t)~bit;
    song.rec_pass |= bit;
    song.rec_latch |= bit;
}

static void punto_wipe(track_t *t)
{
    if (song.playing) seq_stop();
    rec_disarm(t);
    recording_clear(t);
    memset(t->step, 0, sizeof t->step);
    for (uint32_t i = 0; i < NSTEP; i++) t->step[i].time = ST_REST;
    t->p[P_SDIV] = PT_DIV;
    t->p[P_SLEN] = NSTEP;
    t->p[P_SSWING] = song.g[G_SWING] = 0;
    t->p[P_RECQ] = 0;
    punto.last = 0;
    punto.state = PT_EMPTY;
}

static void punto_finish(track_t *t, uint32_t n)
{
    t->p[P_SLEN] = (int16_t)n;
    punto_fold(t, n);
    punto_disarm(t);
    punto_fold(t, n);                            /* (sealing the take writes ties: the overview once more) */
    punto.state = PT_PLAY;
}

static void punto_close(track_t *t)              /* REC during the first take */
{
    uint32_t unit = punto_unit(), pos = punto_pos(t), n = punto_round(pos), i;
    if (pos < n * unit) {                        /* early: play on to the end */
        t->p[P_SLEN] = (int16_t)n;
        punto_fold(t, n);
        punto.state = PT_CLOSING;
        return;
    }
    pos -= n * unit;                             /* late: the loop has been round for pos already */
    for (i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i])
        recording_flags[i] &= (uint8_t)~4u;
    punto_finish(t, n);
    t->seq_idx = (uint16_t)(pos / unit);
    t->seq_pos = pos % unit;
    recording_sync(t, unit);
    for (i = recording_head[recording_owner(t)]; i < RECORD_MAX && recording_due[i] <= pos; i = recording_next[i])
        if (recording_active(t, i)) recording_fire(t, i, unit, pos - recording_due[i]);
}

static void punto_request(track_t *t, uint32_t req)
{
    uint32_t st = punto.state;
    if (req == PTQ_CLEAR) {
        punto_wipe(t);
    } else if (st == PT_EMPTY) {
        if (req != PTQ_REC) return;
        punto_wipe(t);
        punto_record(t);
        punto.click = 0;
        punto.state = PT_ARMED;
    } else if (st == PT_ARMED) {                 /* nothing played: not armed any more */
        punto_wipe(t);
    } else if (st == PT_REC) {
        punto_close(t);
    } else if (req == PTQ_PLAY) {                /* start / stop; the loop stays */
        if (st == PT_CLOSING) return;
        if (song.playing) {
            if (st == PT_DUB) punto_disarm(t);
            punto.state = PT_PLAY;
            transport_req = 2;
        } else
            transport_req = 1;
    } else if (st == PT_PLAY) {
        if (!song.playing) seq_start();
        punto_record(t);
        punto.state = PT_DUB;
    } else if (st == PT_DUB) {
        punto_disarm(t);
        punto.state = PT_PLAY;
    }
}

/* once a block, before the block's keys: n samples */
static void punto_block(uint32_t n)
{
    track_t *t = punto_trk();
    uint32_t req = punto.req;
    if (req) {
        punto.req = PTQ_NONE;
        punto_request(t, req);
    }
    if (punto.state == PT_ARMED) {
        if (song.playing) {
            punto.state = PT_REC;
        } else if (punto.click > n) {
            punto.click -= n;
        } else {
            punto.click += beat_samples() - n;
            click_req = 1;
        }
    }
    if (punto.state == PT_REC || punto.state == PT_CLOSING) {
        uint32_t pos = punto_pos(t);
        if (!song.playing)                       /* stopped from outside: what there is */
            punto_finish(t, punto.state == PT_REC ? punto_round(punto.last) : (uint32_t)t->p[P_SLEN]);
        else if (pos < punto.last)               /* round once: closed */
            punto_finish(t, (uint32_t)t->p[P_SLEN]);
        else
            punto.last = pos;
    } else if (punto.state == PT_DUB && !song.playing) {
        punto_disarm(t);
        punto.state = PT_PLAY;
    }
}
