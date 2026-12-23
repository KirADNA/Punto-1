/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: a loop of a chosen length, on Melodee's sequencer (included by seq.c; audio ISR only).
 *
 * The length is set beforehand: so many beats (1..NSTEP) of 1/4, 1/8 or 1/16. REC on an empty loop counts in, then
 * records one pass from the loop's zero, whether or not anything is played: silence at either end is part of the loop.
 * At its end the take closes by itself. REC on a closed loop adds notes at once, until REC. Notes are Melodee's recorded
 * notes, each at the time it was played.
 *
 * A pattern step is one of the loop's beats. The number of beats can change later: what falls past a shorter end is
 * silent, not lost. What a beat lasts cannot (the notes' places are fractions of it). */
#define PT_FL_HELD 32u                   /* recording_flags: a held note set aside while the take is sealed */

static track_t *punto_trk(void) { return &trk[0]; }
static uint32_t punto_unit(void) { return seq_div_samples((uint32_t)punto_trk()->p[P_SDIV]); }
static uint32_t punto_pos(const track_t *t)      /* the playhead from the loop's zero, clock units */
{
    return t->seq_pos >= 0x7FFFFFFFu ? 0u : t->seq_idx * punto_unit() + t->seq_pos;
}
static uint32_t punto_note_pos(uint32_t i)
{
    return recorded_step(&recording[i]) * punto_unit() +
           (uint32_t)((uint64_t)recording[i].on * punto_unit() / RECORD_UNIT);
}

/* A player who goes round while the take closes strikes the loop's "one" again, a hair early: that note, within 1/32 of
 * the end and with its twin as near the beginning, is not the loop's. */
static void punto_seam(track_t *t)
{
    uint32_t end = (uint32_t)t->p[P_SLEN] * punto_unit(), near = MIDI_BEAT_UNITS / 8u, i, j, cut = 0;
    for (i = recording_head[recording_owner(t)]; i < RECORD_MAX;) {
        uint32_t next = recording_next[i], left = end - punto_note_pos(i);
        if (left < near)
            for (j = recording_head[recording_owner(t)]; j < RECORD_MAX; j = recording_next[j])
                if (j != i && recorded_note(&recording[j]) == recorded_note(&recording[i]) && punto_note_pos(j) + left < near) {
                    recording_remove(t, i);
                    cut = 1;
                    break;
                }
        i = next;
    }
    if (cut) seq_erase_rebuild(t, ~(uint64_t)0);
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
    punto.state = PT_PLAY;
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
    cin_left = 0;
    if (song.playing) seq_stop();
    rec_disarm(t);
    recording_clear(t);
    memset(t->step, 0, sizeof t->step);
    for (uint32_t i = 0; i < NSTEP; i++) t->step[i].time = ST_REST;
    t->p[P_SDIV] = (int16_t)clamp(punto.div, 0, 2);
    t->p[P_SLEN] = (int16_t)clamp(punto.len, 1, NSTEP);
    t->p[P_SSWING] = song.g[G_SWING] = 0;
    t->p[P_RECQ] = 0;
    punto.last = 0;
    punto.state = PT_EMPTY;
}

static void punto_length(track_t *t, uint32_t n)     /* a closed loop's number of beats */
{
    if (song.playing && t->seq_pos < 0x7FFFFFFFu && t->seq_idx >= n) t->seq_idx = (uint16_t)(n - 1u);   /* (its last beat now) */
    t->p[P_SLEN] = (int16_t)n;
}

static void punto_request(track_t *t, uint32_t req)
{
    uint32_t st = punto.state;
    if (req == PTQ_CLEAR || st == PT_COUNT) {    /* (any button during the count: never mind) */
        punto_wipe(t);
    } else if (st == PT_EMPTY) {
        if (req != PTQ_REC) return;
        punto_wipe(t);
        punto_record(t);
        punto.state = PT_COUNT;
        midi_clock_local_start(fm1_ms);          /* (a silent master: the internal clock) */
        if (!midi_clock.mode) {                  /* else the master's Start is the loop's zero */
            memset(cin_n, 0, sizeof cin_n);
            cin_total = cin_left = PT_COUNT_BEATS;
            cin_pos = 0;
            click_req = 2;
        }
    } else if (req == PTQ_PLAY) {                /* start / stop; the loop stays */
        if (st != PT_PLAY) punto_disarm(t);
        transport_req = song.playing ? 2 : 1;
    } else if (st == PT_PLAY) {
        if (!song.playing) seq_start();
        punto_record(t);
        punto.state = PT_DUB;
    } else                                       /* REC while recording: enough; the length stays the one chosen */
        punto_disarm(t);
}

/* once a block, before the block's keys */
static void punto_block(void)
{
    track_t *t = punto_trk();
    uint32_t req = punto.req, n = (uint32_t)clamp(punto.len, 1, NSTEP), pos;
    if (req) {
        punto.req = PTQ_NONE;
        punto_request(t, req);
    }
    if (punto.state == PT_COUNT && song.playing) punto.state = PT_REC;
    if (punto.state == PT_PLAY && n != (uint32_t)t->p[P_SLEN]) punto_length(t, n);
    if (punto.state == PT_REC) {
        pos = punto_pos(t);
        if (pos < punto.last) {                  /* round once: closed */
            punto_seam(t);
            punto_disarm(t);
        } else if (!song.playing)                /* stopped from outside: what there is */
            punto_disarm(t);
        punto.last = pos;
    } else if (punto.state == PT_DUB && !song.playing)
        punto_disarm(t);
}
