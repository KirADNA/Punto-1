/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: loops of chosen lengths, on Melodee's sequencer (included by seq.c; audio ISR only).
 *
 * A loop's length is set beforehand: so many beats (1..NSTEP) of 1/4, 1/8 or 1/16. REC on an empty loop records one
 * pass from the loop's zero, whether or not anything is played: silence at either end is part of the loop. At its end
 * the take closes by itself. REC on a closed loop adds notes at once, until REC. Notes are Melodee's recorded notes,
 * each at the time it was played.
 *
 * The Punto is where all the loops start together. They always come back to it: punto.at counts from the last one, and
 * every loop is at punto.at modulo its own length. So that this stays true, a new loop begins at a Punto of those
 * already playing (WAIT); with the transport stopped, after a count-in, where all begin together.
 *
 * A pattern step is one of the loop's beats. The number of beats can change later: what falls past a shorter end is
 * silent, not lost. What a beat lasts cannot (the notes' places are fractions of it). */
#define PT_FL_HELD 32u                   /* recording_flags: a held note set aside while the take is sealed */

static uint32_t punto_unit(const track_t *t) { return seq_div_samples((uint32_t)t->p[P_SDIV]); }
static uint32_t punto_pos(const track_t *t)      /* the playhead from the loop's zero, clock units */
{
    return t->seq_pos >= 0x7FFFFFFFu ? 0u : t->seq_idx * punto_unit(t) + t->seq_pos;
}
static uint32_t punto_note_pos(const track_t *t, uint32_t i)
{
    return recorded_step(&recording[i]) * punto_unit(t) +
           (uint32_t)((uint64_t)recording[i].on * punto_unit(t) / RECORD_UNIT);
}

/* ------------------------------------------------------------- the Punto --- */
static uint32_t punto_ticks(const track_t *t)    /* a loop's length in sixteenths */
{
    return (uint32_t)t->p[P_SLEN] * (punto_unit(t) / PT_TICK);
}
static void punto_lcm(void)                      /* the loops recorded, or being recorded, have changed */
{
    uint32_t k, m = 0;
    for (k = 0; k < NLOOP; k++) if (punto.loop[k].state >= PT_REC) {
        uint32_t a = punto_ticks(&trk[k]), b = m, r;
        if (!m) { m = a; continue; }
        while ((r = b % a) != 0) { b = a; a = r; }
        m = m / a * punto_ticks(&trk[k]);        /* (at most 256 x 252 x 244 / 16) */
    }
    punto.lcm = m;
    if (m) punto.at %= m;
}
#include "punto_klek.c"
#if MELODEE_PUNTO
#include "punto_mantra.c"
#endif
/* seq_advance_part, after its beats: n more clock units have passed */
static void punto_tick(uint32_t n)
{
    if (!song.playing) return;
    if (punto.starting) {                        /* (the sequencer's first advance only fires step 0) */
        punto.starting = 0;
        if (!punto.at) punto.turn = 0;
        klek_tick();
        return;
    }
    punto.frac += n;
    while (punto.frac >= PT_TICK) {
        punto.frac -= PT_TICK;
        punto.at = punto.at + 1u;
        if (punto.grace) punto.grace--;
        if (punto.lcm && punto.at >= punto.lcm) {
            punto.at = 0;
            punto.met = 1;
            beat_pos = punto.frac; beat_n = 0;   /* the click counts from here */
            if (click_wanted()) click_req = 2;
        }
        klek_tick();
    }
}
static void punto_align(track_t *t)              /* the playhead where the loops' common clock says */
{
    uint32_t unit = punto_unit(t), pos = punto.at % punto_ticks(t) * PT_TICK + punto.frac;
    if (!song.playing || t->seq_pos >= 0x7FFFFFFFu || pos == punto_pos(t)) return;
    t->seq_idx = (uint16_t)(pos / unit);
    t->seq_pos = pos % unit;
    recording_schedule[trk_index(t)].period = 0;
    for (uint32_t i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i]) {
        recording_flags[i] &= (uint8_t)~4u;      /* (4: heard this time round) */
        if (punto_note_pos(t, i) <= pos) recording_flags[i] |= 4u;
    }
}

/* --------------------------------------------------------------- a take --- */
/* A player who goes round while the take closes strikes the loop's "one" again, a hair early: that note, within 1/32 of
 * the end and with its twin as near the beginning, is not the loop's. */
static void punto_seam(track_t *t)
{
    uint32_t end = (uint32_t)t->p[P_SLEN] * punto_unit(t), near = MIDI_BEAT_UNITS / 8u, i, j, cut = 0;
    for (i = recording_head[recording_owner(t)]; i < RECORD_MAX;) {
        uint32_t next = recording_next[i], left = end - punto_note_pos(t, i);
        if (left < near)
            for (j = recording_head[recording_owner(t)]; j < RECORD_MAX; j = recording_next[j])
                if (j != i && recorded_note(&recording[j]) == recorded_note(&recording[i]) && recording[j].pitch == recording[i].pitch && punto_note_pos(t, j) + left < near) {
                    recording_remove(t, i);
                    cut = 1;
                    break;
                }
        i = next;
    }
    if (cut) seq_erase_rebuild(t, ~(uint64_t)0);
}

/* Recording ends, but a note still under a finger keeps its real length: it is finished by the key-up. */
static void punto_disarm(uint32_t k)
{
    track_t *t = &trk[k];
    uint32_t i, owner = recording_owner(t);
    for (i = recording_head[owner]; i < RECORD_MAX; i = recording_next[i])
        if (recording_flags[i] & 1u) recording_flags[i] ^= 1u | PT_FL_HELD;
    rec_disarm(t);
    for (i = recording_head[owner]; i < RECORD_MAX; i = recording_next[i])
        if (recording_flags[i] & PT_FL_HELD) recording_flags[i] ^= 1u | PT_FL_HELD;
    punto.loop[k].state = PT_PLAY;
}

static void punto_record(track_t *t)             /* record from now, not from the loop's zero, until punto_disarm */
{
    uint8_t bit = (uint8_t)(1u << trk_index(t));
    rec_set(t, 1);
    song.rec_wait &= (uint8_t)~bit;
    song.rec_pass |= bit;
    song.rec_latch |= bit;
}

static void punto_wipe(uint32_t k)
{
    track_t *t = &trk[k];
    ploop_t *l = &punto.loop[k];
    if (l->state == PT_COUNT) cin_left = 0;
    rec_disarm(t);
    recording_clear(t);
    memset(t->step, 0, sizeof t->step);
    for (uint32_t i = 0; i < NSTEP; i++) t->step[i].time = ST_REST;
    t->p[P_SDIV] = (int16_t)clamp(l->div, 0, 2);
    t->p[P_SLEN] = (int16_t)clamp(l->len, 1, NSTEP);
    t->p[P_SSWING] = song.g[G_SWING] = 0;
    t->p[P_RECQ] = 0;
    l->state = PT_EMPTY;
    punto_lcm();
    if (song.playing && !punto.lcm) seq_stop();  /* (that was the last one) */
    punto_align(t);
}

/* --------------------------------------------------------------- the ISR --- */
static void punto_request(uint32_t k, uint32_t req)
{
    if (req == PTQ_CLEAR_ALL) {
        for (k = 0; k < NLOOP; k++) punto_wipe(k);
        return;
    }
    if (k >= NLOOP) {                            /* Klek: nothing to record or to clear */
        if (req == PTQ_PLAY && punto.lcm) transport_req = song.playing ? 2 : 1;
        return;
    }
    ploop_t *l = &punto.loop[k];
    track_t *t = &trk[k];
    uint32_t st = l->state;
    if (req == PTQ_CLEAR || st == PT_COUNT || st == PT_WAIT) {   /* (any button before the start: never mind) */
        punto_wipe(k);
    } else if (req == PTQ_PLAY) {                /* start / stop, all of them; the loops stay */
        if (st == PT_REC || st == PT_DUB) punto_disarm(k);
        if (punto.lcm) transport_req = song.playing ? 2 : 1;
    } else if (st == PT_EMPTY) {
        punto_wipe(k);
        if (song.playing) {                      /* the others go round: begin where they do, all together */
            punto.met = 0;
            l->state = PT_WAIT;
            return;
        }
        punto_record(t);
        l->state = PT_COUNT;
        midi_clock_local_start(fm1_ms);          /* (a silent master: the internal clock) */
        if (!midi_clock.mode) {                  /* else the master's Start is the loops' zero */
            memset(cin_n, 0, sizeof cin_n);
            cin_total = cin_left = PT_COUNT_BEATS;
            cin_pos = 0;
            click_req = 2;
        }
    } else if (st == PT_PLAY) {
        if (!song.playing) seq_start();
        punto_record(t);
        l->state = PT_DUB;
    } else                                       /* REC while recording: enough; the length stays the one chosen */
        punto_disarm(k);
}

/* once a block, before the block's keys */
static void punto_block(void)
{
    uint32_t req = punto.req, k, pos;
#if MELODEE_PUNTO
    punto_sound_block();
#endif
    if (req) {
        punto.req = PTQ_NONE;
        punto_request(song.sel, req);
    }
    for (k = 0; k < NLOOP; k++) {
        ploop_t *l = &punto.loop[k];
        track_t *t = &trk[k];
        uint32_t n = (uint32_t)clamp(l->len, 1, NSTEP);
        if (l->state == PT_COUNT && song.playing) {
            l->state = PT_REC;
            punto.last = 0;
            punto_lcm();
        } else if (l->state == PT_WAIT && !song.playing) {
            punto_wipe(k);
        } else if (l->state == PT_WAIT && punto.met) {
            l->state = PT_REC;
            punto.last = 0;
            punto_lcm();
            punto_align(t);
            punto_record(t);
            rec_begin_held(t);                   /* (a first note struck a hair early) */
        } else if (l->state == PT_REC) {
            pos = punto_pos(t);
            if (pos < punto.last) {              /* round once: closed */
                punto_seam(t);
                punto_disarm(k);
                punto.grace = 2;                 /* (the player going round into it: let it be heard) */
            } else if (!song.playing)            /* stopped from outside: what there is */
                punto_disarm(k);
            punto.last = pos;
        } else if (l->state == PT_DUB && (!song.playing || song.sel != k))   /* (stopped, or on to another track) */ {
            punto_disarm(k);
        } else if (l->state == PT_PLAY && n != (uint32_t)t->p[P_SLEN]) {
            t->p[P_SLEN] = (int16_t)n;
            punto_lcm();
            punto_align(t);
        }
    }
    punto.met = 0;
    punto_cut();
    punto_hand();
}
