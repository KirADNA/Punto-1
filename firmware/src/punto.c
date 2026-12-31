/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: loops of chosen lengths, on Melodee's sequencer (included by seq.c; audio ISR only).
 *
 * A loop's length is set beforehand: so many beats (1..NSTEP) of 1/4, 1/8 or 1/16. REC on an empty loop records one
 * pass from the loop's zero, whether or not anything is played: silence at either end is part of the loop. At its end
 * the loop goes round and what is played is added (DUB), until REC. REC on a loop that plays adds notes at once, until
 * REC. Notes are Melodee's recorded notes, each at the time it was played.
 *
 * The Punto is where all the loops start together. They always come back to it: punto.at counts from the last one, and
 * every loop is at punto.at modulo its own length. So that this stays true, a new loop begins where a start of its own
 * would have come anyway, counted from the others' last Punto, or at their next one: the first such place at least a
 * count-in ahead (WAIT); with the transport stopped, after the count-in, where all begin together.
 *
 * A loop is 1, 2, 4 or 8 bars of its beats. The first one recorded has as many as the player likes. The others' follow
 * from their beats (punto_fit), so that the Punto stays as near as those beats allow: as many bars as fit in the first
 * loop without putting the Punto further off than a single one would. A loop has at most NSTEP beats in all.
 *
 * A pattern step is one of the loop's beats. The number of beats can change later: what falls past a shorter end is
 * silent, not lost. What a beat lasts cannot (the notes' places are fractions of it). */
#define PT_FL_HELD 32u                   /* recording_flags: a held note set aside while the take is sealed */

/* A loop's scale, one of Melodee's: every key is its next degree (QNT ALL). The recorded notes are degrees too, so the
 * scale can only change while the loop is empty. A loop from before there were scales has QNT OFF: the twelve semitones. */
static const struct { uint8_t id; const char *name, *full; } PUNTO_SCALE[] = {
    {0, "12", "SEMITONES"}, {31, "24", "1/4 TONES"}, {64, "RAST", "RAST"}, {65, "BAYATI", "BAYATI"}, {66, "HIJAZ", "HIJAZ"},
    {67, "SABA", "SABA"}, {69, "SIKAH", "SIKAH"}, {61, "PELOG", "PELOG"}, {60, "SLEND", "SLENDRO"}, {62, "BOHL", "BOHLEN-P."},
    {1, "MAJ", "MAJOR"}, {2, "MIN", "MINOR"}, {7, "HARM", "HARM. MINOR"}, {3, "DOR", "DORIAN"}, {8, "PHRY", "PHRYGIAN"}, {4, "MIX", "MIXOLYDIAN"},
    {5, "PEN", "MAJOR PENTA."}, {6, "MPEN", "MINOR PENTA."}, {12, "BLUES", "BLUES"}};       /* (last: a save keeps places on this list) */
#define PUNTO_SCALES (sizeof PUNTO_SCALE / sizeof PUNTO_SCALE[0])
#define PUNTO_SCALE_NEW 1u                       /* an empty loop's: quarter tones */
#define PUNTO_SCALE_CLASSIC 10u                  /* from here on: the twelve tones' own scales */
/* the knob's way through the list: the classic ones before 12, from the last back to the first, then the rest as it is.
 * Its own inverse is punto_scale_at */
static uint32_t punto_scale_place(uint32_t n) { return n < PUNTO_SCALE_CLASSIC ? n + PUNTO_SCALES - PUNTO_SCALE_CLASSIC : PUNTO_SCALES - 1u - n; }
static uint32_t punto_scale_at(uint32_t place) { return place >= PUNTO_SCALES - PUNTO_SCALE_CLASSIC ? place + PUNTO_SCALE_CLASSIC - PUNTO_SCALES : PUNTO_SCALES - 1u - place; }
static uint32_t punto_scale(uint32_t k)          /* loop k's place on the list */
{
    uint32_t i;
    for (i = PUNTO_SCALES - 1u; i && (trk[k].p[P_QUANT] == Q_OFF || trk[k].p[P_SCALE] != PUNTO_SCALE[i].id); i--) ;
    return i;
}
static void punto_scale_set(uint32_t k, uint32_t n)
{
    trk[k].p[P_ROOT] = trk[k].p[P_TRANS] = 0;
    trk[k].p[P_SCALE] = PUNTO_SCALE[n].id;
    trk[k].p[P_QUANT] = Q_ALL;
}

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
static uint32_t punto_first(void)                /* the loop that gives the metre (NLOOP: none) */
{
    uint32_t k;
    for (k = 0; k < NLOOP && punto.loop[k].state < PT_REC; k++) ;
    return k;
}
static uint32_t punto_ticks(const track_t *t)    /* a loop's length in sixteenths */
{
    return (uint32_t)t->p[P_SLEN] * (punto_unit(t) / PT_TICK);
}
static uint32_t punto_meet(uint32_t m, uint32_t n)      /* the least common multiple; m 0: n */
{
    uint32_t a = n, b = m, r;
    if (!m) return n;
    while ((r = b % a) != 0) { b = a; a = r; }
    return m / a * n;                            /* (at most 256 x 252 x 244 / 16) */
}
static uint32_t punto_others(uint32_t but)       /* from Punto to Punto without loop but; 0: there are no others */
{
    uint32_t k, m = 0;
    for (k = 0; k < NLOOP; k++) if (k != but && punto.loop[k].state >= PT_REC) m = punto_meet(m, punto_ticks(&trk[k]));
    return m;
}
static uint32_t punto_lead(void)                 /* NLOOP: nothing recorded */
{
    return punto.lead < NLOOP && punto.loop[punto.lead].state >= PT_REC ? punto.lead : punto_first();
}
/* the bars loop k has, or would have if it were recorded now */
static uint32_t punto_fit(uint32_t k)
{
    const ploop_t *l = &punto.loop[k];
    uint32_t lead = punto_lead(), len = (uint32_t)clamp(l->len, 1, NSTEP), one = len * (4u >> clamp(l->div, 0, 2)), n, all;
    if (lead == NLOOP || lead == k) {
        for (n = l->bars ? l->bars : 1u; n > 1u && len * n > NSTEP; n /= 2u) ;
        return n;
    }
    all = punto_meet(punto_others(k), one);
    for (n = 8; n > 1u; n /= 2u) if (len * n <= NSTEP && one * n <= punto_ticks(&trk[lead]) && all % (one * n) == 0) break;
    return n;
}
static int punto_alone(uint32_t k)               /* no other loop, not even waiting: k's bars can be chosen */
{
    for (uint32_t i = 0; i < NLOOP; i++) if (i != k && punto.loop[i].state != PT_EMPTY) return 0;
    return 1;
}
static void punto_lcm(void)                      /* the loops recorded, or being recorded, have changed */
{
    uint32_t m = punto_others(NLOOP);
    punto.lead = (uint8_t)punto_lead();
    punto.lcm = m;
    if (!m) punto.storto = punto.turn = 0;       /* (no metre to bend) */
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
        klek_tick();
        return;
    }
    punto.frac += n;
    while (punto.frac >= PT_TICK) {
        punto.frac -= PT_TICK;
        punto.at = punto.at + 1u;
        if (punto.lcm && punto.at >= punto.lcm) {
            punto.at = 0;
            beat_pos = punto.frac; beat_n = 0;   /* the click counts from here */
            if (click_wanted()) click_req = 2;
        }
        if (punto.wait && !--punto.wait) punto.met = 1;
        klek_tick();
    }
}
/* SWING bends the clock itself: n units really passed -> how many the loops, Klek and a take go on by. The first of each
 * two sixteenths since the Punto lasts longer, the second as much less. So every beat of an eighth or more is where it
 * was, in any metre, and a note played with the swing is recorded where it belongs. */
static uint32_t punto_swing(uint32_t n)
{
    uint32_t at = punto.at, frac = punto.frac, out = 0;
    uint64_t left = (uint64_t)n * 250u + punto.swung;    /* in 250ths */
    if (!song.playing || punto.starting || !punto.lcm || (!punto.swing && !punto.swung)) { punto.swung = 0; return n; }
    for (;;) {
        uint32_t alone = (punto.lcm & 1u) && at + 1u == punto.lcm, room = PT_TICK - frac;    /* (an odd one out: straight) */
        uint32_t one = alone ? 250u : at & 1u ? 250u - punto.swing : 250u + punto.swing;
        if (left < (uint64_t)room * one) {
            out += (uint32_t)(left / one);
            punto.swung = (uint32_t)(left % one);
            return out;
        }
        left -= (uint64_t)room * one;
        out += room;
        frac = 0;
        if (++at >= punto.lcm) at = 0;
    }
}
static uint32_t punto_soon(uint32_t k)           /* sixteenths from now to where loop k can begin */
{
    uint32_t n = punto_ticks(&trk[k]), from = PT_COUNT_BEATS * 4u, at = punto.at + from, to;
    if (punto.lcm) at %= punto.lcm;
    to = (at + n - 1u) / n * n;
    if (punto.lcm && to > punto.lcm) to = punto.lcm;
    return from + to - at;
}
static void punto_align(track_t *t)              /* the playhead where the loops' common clock says; stopped too: a master's Continue goes on from there */
{
    uint32_t unit = punto_unit(t), pos = punto.at % punto_ticks(t) * PT_TICK + punto.frac;
    if (t->seq_pos >= 0x7FFFFFFFu) {             /* about to begin: from its last step, which may be another one now */
        t->seq_idx = (uint16_t)(t->p[P_SLEN] - 1);
        return;
    }
    if (pos == punto_pos(t)) return;
    t->seq_idx = (uint16_t)(pos / unit);
    t->seq_pos = pos % unit;
    recording_schedule[trk_index(t)].period = 0;
    for (uint32_t i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i]) {
        recording_flags[i] &= (uint8_t)~4u;      /* (4: heard this time round) */
        if ((recording_active(t, i) ? recording_on(t, &recording[i], unit) : punto_note_pos(t, i)) <= pos) recording_flags[i] |= 4u;
    }
}

#if MELODEE_PUNTO
#include "punto_song.c"
#endif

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
    l->beats = (uint8_t)clamp(l->len, 1, NSTEP);
    t->p[P_SLEN] = (int16_t)clamp(l->beats * clamp(l->bars, 1, 8), 1, NSTEP);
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
        uint32_t lead = punto_lead();
        for (k = 0; k < NLOOP; k++) {
            if (lead < NLOOP && k != lead) punto.loop[k].bars = 1;
            punto_wipe(k);
        }
        return;
    }
    if (k >= NLOOP) {                            /* Klek: nothing to record or to clear */
        if (req == PTQ_PLAY && punto.lcm) transport_req = song.playing ? 2 : 1;
        return;
    }
    ploop_t *l = &punto.loop[k];
    track_t *t = &trk[k];
    uint32_t st = l->state;
    if (req == PTQ_STOP) {
        if (st == PT_REC || st == PT_DUB) punto_disarm(k);
        return;
    }
    if (req == PTQ_CLEAR || st == PT_COUNT || st == PT_WAIT) {   /* (any button before the start: never mind) */
        if (punto_lead() < NLOOP && punto_lead() != k) l->bars = 1;     /* (they were not chosen) */
        punto_wipe(k);
    } else if (req == PTQ_PLAY) {                /* start / stop, all of them; the loops stay */
        if (st == PT_REC || st == PT_DUB) punto_disarm(k);
        if (punto.lcm) transport_req = song.playing ? 2 : 1;
    } else if (st == PT_EMPTY) {
        l->bars = (uint8_t)punto_fit(k);
        punto_wipe(k);
        if (song.playing) {                      /* the others go round: begin where they do, all together */
            punto.met = 0;
            punto.wait = punto_soon(k);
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
        if (l->state != PT_EMPTY) {              /* (Melodee's web editor can write these) */
            if ((uint32_t)t->p[P_SDIV] > 2u) t->p[P_SDIV] = l->div;
            if (l->state != PT_PLAY) t->p[P_SLEN] = (int16_t)((uint32_t)l->beats * l->bars);
        }
        if (l->state == PT_COUNT && song.playing) {
            if (punto.at || punto_pos(t) >= PT_TICK) seq_start();        /* (a master's Continue, from halfway: here is the zero) */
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
                l->state = PT_DUB;               /* (the recorder stays as it is: nothing held or struck here is lost) */
            } else if (!song.playing)            /* stopped from outside: what there is */
                punto_disarm(k);
            punto.last = pos;
        } else if (l->state == PT_DUB && (!song.playing || song.sel != k))   /* (stopped, or on to another track) */ {
            punto_disarm(k);
        } else if (l->state == PT_PLAY && (l->len != l->beats || (uint32_t)l->beats * l->bars != (uint32_t)t->p[P_SLEN])) {
            l->len = (uint8_t)clamp(l->len, 1, NSTEP);
            l->bars = (uint8_t)punto_fit(k);
            l->beats = l->len;
            t->p[P_SLEN] = (int16_t)((uint32_t)l->beats * l->bars);
            punto_lcm();
            punto_align(t);
        }
    }
    if (!song.playing) psong.next = PB_NONE;
    punto.met = 0;
    punto_cut();
    punto_hand();
}
