/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: NOTES, SEQ's second page (included by punto_ui.c): the selected loop note by note, to be seen and corrected.
 *
 * One bar at a time (of a very long one, sixteen sixteenths); over it all the bars, a strip each, with what is in them, the
 * one shown lit and a mark where the music is. Until a knob is turned the page goes with the music, and while recording it
 * always does, the notes appearing as they are played. A turn puts the cursor where the music is, and nothing else; from
 * then on the page stays with the cursor, until SEQ again, another track or a take.
 *   KNOB 1 STEP   along the grid, QUANT's or sixteenths: every note, one after the other, and the empty places too
 *   KNOB 2 MOVE   the note to the next place on the grid, or the one before; one off the grid stays so until then
 *   KNOB 3 PITCH  up or down the loop's scale
 *   KNOB 4 LEN    OFF: no note. Up from there: the one that was here, or a new one like the one before
 * Klek is only looked at: what he struck the last time round. */
#define PN_X 8                                   /* the roll: from here, */
#define PN_W 224                                 /* .. so wide */
#define PN_Y 13
#define PN_H 72
typedef struct { uint32_t k, unit, beat, bar, bars, grid, cells, view, parts; } pn_shape_t;     /* clock units; cells, parts: a bar */
static struct {
    uint32_t sig;                                /* what is on the screen */
    uint16_t cell, pick;                         /* the cursor, from the loop's start; 1 + the note's index, 0: none here */
    uint16_t gone_cell;                          /* 1 + where the last note taken away was */
    uint8_t on, part, pattern;                   /* the cursor is in use; of this loop, in this block */
    recorded_note_t gone;
} pn;
static void pn_shape(pn_shape_t *g)
{
    static const uint8_t THIRDS[PQ_N] = {3, 3, 6, 2, 4};     /* of a sixteenth */
    uint32_t k = song.sel == KLEK ? punto_first() : song.sel, beats, div, len;
    if (k >= NLOOP) k = 0;
    const ploop_t *l = &punto.loop[k];
    int empty = l->state == PT_EMPTY;
    g->k = k;
    div = (uint32_t)clamp(empty ? l->div : trk[k].p[P_SDIV], 0, 2);
    beats = (uint32_t)clamp(empty ? l->len : l->beats, 1, NSTEP);
    len = empty ? beats * punto_fit(k) : (uint32_t)clamp(trk[k].p[P_SLEN], 1, NSTEP);
    g->unit = g->beat = PT_TICK * (4u >> div);
    g->bar = beats * g->beat;
    g->bars = len / beats ? len / beats : 1u;
    g->grid = PT_TICK / 3u * THIRDS[punto.quant % PQ_N];
    g->cells = (g->bar + g->grid - 1u) / g->grid;
    g->parts = g->bar <= 32u * PT_TICK ? 1u : (g->bar + 16u * PT_TICK - 1u) / (16u * PT_TICK);
    g->view = g->parts == 1u ? g->bar : 16u * PT_TICK;
}
_Static_assert(PT_TICK % 6u == 0, "a triplet is a whole number of clock units");
static uint32_t pn_at(const pn_shape_t *g, uint32_t cell) { return cell / g->cells * g->bar + cell % g->cells * g->grid; }
static uint32_t pn_cell(const pn_shape_t *g, uint32_t at) { return at / g->bar * g->cells + at % g->bar / g->grid; }
static uint32_t pn_near(const pn_shape_t *g, uint32_t at)     /* a note's: the one it begins nearest to (past the last: that) */
{
    uint32_t c = pn_cell(g, at);
    return c + 1u < g->cells * g->bars && pn_at(g, c + 1u) - at <= at - pn_at(g, c) ? c + 1u : c;
}
static uint32_t pn_view(const pn_shape_t *g, uint32_t at) { return at / g->bar * g->parts + at % g->bar / g->view; }   /* which part of the loop is shown */
/* is i a note of this loop that is heard? and where. (By index, not along the engine's list: the ISR may be sorting it) */
static int pn_note(const track_t *t, uint32_t i) { return recording[i].vel && recording_active(t, i); }
static uint32_t pn_on(const track_t *t, uint32_t i) { return recording_on(t, &recording[i], punto_unit(t)); }
static uint32_t pn_len(const track_t *t, uint32_t i) { recorded_note_t r = recording_snapshot(i); return recording_gate(&r, punto_unit(t)); }
/* the note next to i (RECORD_MAX: the first, or the last, there is) in the cell, in the order of time, then pitch */
static uint32_t pn_next(const track_t *t, const pn_shape_t *g, uint32_t cell, uint32_t i, int up)
{
    uint32_t j, best = RECORD_MAX;
    uint64_t v, at = 0, found = 0;
    #define PN_ORDER(n) ((uint64_t)pn_on(t, n) << 24 | recorded_note(&recording[n]) << 12 | (n))
    if (i < RECORD_MAX) at = PN_ORDER(i);
    for (j = 0; j < RECORD_MAX; j++) {
        if (!pn_note(t, j) || pn_near(g, pn_on(t, j)) != cell) continue;
        v = PN_ORDER(j);
        if (i < RECORD_MAX && (up ? v <= at : v >= at)) continue;
        if (best == RECORD_MAX || (up ? v < found : v > found)) { best = j; found = v; }
    }
    return best;
}
static int pn_ready(void) { return song.sel < NLOOP && punto.loop[song.sel].state == PT_PLAY; }
static uint32_t pn_head(const pn_shape_t *g)     /* where the music is; stopped: where it will begin */
{
    uint32_t at = song.playing ? punto_pos(&trk[g->k]) : 0u;
    return at < g->bar * g->bars ? at : 0u;
}
static void pn_look(const pn_shape_t *g)         /* is the cursor still on something? (a take, another block, QUANT..) */
{
    const track_t *t = &trk[g->k];
    if (pn.on && (pn.part != song.sel || pn.pattern != t->pattern || (song.sel < NLOOP && !pn_ready()))) pn.on = 0;
    if (!pn.on) return;
    if (pn.cell >= g->cells * g->bars) { pn.cell = (uint16_t)(g->cells * g->bars - 1u); pn.pick = 0; }
    if (song.sel == KLEK) return;
    if (pn.pick && pn_note(t, pn.pick - 1u)) pn.cell = (uint16_t)pn_near(g, pn_on(t, pn.pick - 1u));
    else pn.pick = (uint16_t)((pn_next(t, g, pn.cell, RECORD_MAX, 1) + 1u) % (RECORD_MAX + 1u));
}
/* note i of the loop becomes r (0: there is none any more), at once, sounding or not. 0: the loop is no longer that one */
static int pn_put(track_t *t, uint32_t i, const recorded_note_t *r, uint32_t pattern)
{
    uint32_t was, now = NSTEP;
    int ok;
    fm1_irq_off();
    ok = punto.loop[trk_index(t)].state == PT_PLAY && t->pattern == pattern;
    if (ok) {
        was = recording[i].vel ? recording_view(t, &recording[i]) : NSTEP;
        if (was < NSTEP) recording_remove(t, i);
        if (r) {
            recording_restore_note(t, i, *r);
            now = recording_view(t, r);
            t->step[now].time = ST_NOTE;
            t->step[now].flags |= SF_RECORDED;
            notes_rebuild(t, now);
        }
        if (was < NSTEP && was != now) notes_rebuild(t, was);
    }
    fm1_irq_on();
    return ok;
}
static void pn_place(recorded_note_t *r, uint32_t at, uint32_t unit)
{
    uint32_t on = (uint32_t)(((uint64_t)(at % unit) * RECORD_UNIT + unit / 2u) / unit);
    r->on = (uint16_t)(on > 65535u ? 65535u : on);
    recorded_set_step(r, at / unit, 0, 0);
}
static void pn_last(recorded_note_t *r, uint32_t units, uint32_t unit)
{
    uint32_t d = (uint32_t)(((uint64_t)units * RECORD_UNIT + unit / 2u) / unit), e = 0;
    while (d > 65535u && e < 7u) { d >>= 1; e++; }
    r->duration = (uint16_t)clamp((int32_t)d, 1, 65535);
    recorded_set_exponent(r, e);
}
/* LEN's own scale: 0 OFF, 1 a thirty-second, then the grid's steps */
static uint32_t pn_len_of(const pn_shape_t *g, uint32_t n) { return n < 2u ? PT_TICK / 2u : (n - 1u) * g->grid; }
static uint32_t pn_len_at(const pn_shape_t *g, uint32_t units)
{
    return units * 2u < PT_TICK / 2u + g->grid ? 1u : 1u + (units + g->grid / 2u) / g->grid;
}
static void pn_new(track_t *t, const pn_shape_t *g, int32_t n)   /* a note in the empty place */
{
    uint32_t i, j, at = pn_at(g, pn.cell), free = RECORD_MAX, last = RECORD_MAX, far = 0;
    recorded_note_t r;
    if (pn.gone_cell == pn.cell + 1u) note_assign(&r, &pn.gone);
    else {
        memset(&r, 0, sizeof r);
        for (i = 0; i < RECORD_MAX; i++) if (pn_note(t, i)) {        /* the one before it, round the loop */
            j = (pn_on(t, i) + g->bar * g->bars - at) % (g->bar * g->bars) + 1u;
            if (j > far) { far = j; last = i; }
        }
        r.vel = 100;
        recorded_set_note(&r, 60);
        if (last < RECORD_MAX) { r.vel = recording[last].vel; r.pitch = recording[last].pitch; recorded_set_note(&r, recorded_note(&recording[last])); }
        pn_place(&r, at, g->unit);
    }
    recorded_set_owner(&r, recording_owner(t));
    pn_last(&r, pn_len_of(g, (uint32_t)n), g->unit);
    for (i = 0; i < RECORD_MAX && free == RECORD_MAX; i++) if (!recording[i].vel && !recording_sounding(i) && !recording_flags[i]) free = i;
    if (free == RECORD_MAX) { punto_ui_tell("MEMORY FULL"); return; }
    if (!pn_put(t, free, &r, pn.pattern)) return;
    pn.pick = (uint16_t)(free + 1u);
    pn.gone_cell = 0;
}
/* note n so many steps of t's scale away. The scales in microtones: a note is a step already; the classic ones: it is a
 * semitone, and those of the scale are walked (a note outside it goes to the nearest that way) */
static uint32_t pn_step(const track_t *t, int32_t n, int32_t by)
{
    uint32_t mask = micro_active(t) || t->p[P_QUANT] != Q_ALL ? 0xFFFu : scale_mask(t);
    int32_t to = n, d = by > 0 ? 1 : -1;
    for (; by; by -= d) {
        do to += d; while (to >= 0 && to <= 127 && !((mask >> ((to + 120 - t->p[P_ROOT]) % 12)) & 1u));
        if (to < 0 || to > 127) break;
        n = to;
    }
    return (uint32_t)n;
}
static void pn_edit(const pn_shape_t *g, int32_t move, int32_t pitch, int32_t len)
{
    track_t *t = &trk[g->k];
    uint32_t i = pn.pick - 1u, at, from, all = g->cells * g->bars;
    int32_t to, most = 1 + (int32_t)(g->bar * g->bars / g->grid);
    recorded_note_t r;
    if (!pn.pick) {
        if (len > 0) pn_new(t, g, clamp(1 + len, 2, most < 2 ? 2 : most));
        return;
    }
    if (!pn_note(t, i)) return;
    note_assign(&r, &recording[i]);
    if (len) {
        to = (int32_t)pn_len_at(g, recording_gate(&r, g->unit)) + len;
        if (to <= 0) {
            if (!pn_put(t, i, 0, pn.pattern)) return;
            note_assign(&pn.gone, &r);
            pn.gone_cell = (uint16_t)(pn.cell + 1u);
            pn.pick = 0;
            return;
        }
        pn_last(&r, pn_len_of(g, (uint32_t)clamp(to, 1, most < 1 ? 1 : most)), g->unit);
    }
    if (pitch) recorded_set_note(&r, pn_step(t, (int32_t)recorded_note(&r), pitch));
    if (move) {
        at = pn_on(t, i);
        to = (int32_t)pn_near(g, at); from = pn_at(g, (uint32_t)to);
        to += move + (move < 0 && at > from) - (move > 0 && at < from);     /* (off the grid: first onto it) */
        pn_place(&r, pn_at(g, (uint32_t)clamp(to, 0, (int32_t)all - 1)), g->unit);
    }
    if (memcmp(&r, &recording[i], sizeof r)) (void)pn_put(t, i, &r, pn.pattern);
}
static PU_APART void punto_notes_knobs(const int32_t *s)
{
    pn_shape_t g;
    int32_t d;
    pn_shape(&g);
    pn_look(&g);
    if (!s[EN_K1] && !s[EN_K2] && !s[EN_K3] && !s[EN_K4]) return;
    if (song.sel == KLEK ? !punto.lcm : punto.loop[song.sel].state == PT_EMPTY) { punto_ui_tell("NEEDS A LOOP"); return; }
    if (song.sel < NLOOP && !pn_ready()) { punto_ui_tell("RECORDING"); return; }
    d = list_accel(EN_K1, s[EN_K1], g.cells * g.bars, 0);
    if (!pn.on) {                                /* the first turn only takes hold of it, where the music is */
        pn.on = 1; pn.part = song.sel; pn.pattern = trk[g.k].pattern;
        pn.cell = (uint16_t)pn_cell(&g, pn_head(&g)); pn.pick = 0; pn.gone_cell = 0;
        pn_look(&g);
        return;
    }
    if (song.sel == KLEK) {
        pn.cell = (uint16_t)clamp((int32_t)pn.cell + d, 0, (int32_t)(g.cells * g.bars) - 1);
        if (s[EN_K2] || s[EN_K3] || s[EN_K4]) punto_ui_tell("NO EDIT");
        return;
    }
    for (; d; d += d > 0 ? -1 : 1) {
        uint32_t next = pn.pick ? pn_next(&trk[g.k], &g, pn.cell, pn.pick - 1u, d > 0) : RECORD_MAX;
        if (next == RECORD_MAX) {
            if (d > 0 ? pn.cell + 1u >= g.cells * g.bars : !pn.cell) break;
            pn.cell = (uint16_t)(pn.cell + (d > 0 ? 1 : -1));
            next = pn_next(&trk[g.k], &g, pn.cell, RECORD_MAX, d > 0);
        }
        pn.pick = (uint16_t)(next < RECORD_MAX ? next + 1u : 0u);
    }
    if (s[EN_K2] || s[EN_K3] || s[EN_K4]) {
        pn_edit(&g, s[EN_K2], s[EN_K3], s[EN_K4]);
        pn_look(&g);
    }
}
/* ------------------------------------------------------------ the screen --- */
static void pn_name(char *b, const track_t *t, const recorded_note_t *r)     /* "F#3", as it is heard; "F#3+": a quarter tone over it */
{
    int32_t n = (int32_t)recorded_note(r), p = (micro_active(t) ? micro_pitch(t, n) : n * 10000) + (r->pitch > 0 ? 5000 : 0) + punto_key * 10000;
    p = clamp((p + 2500) / 5000, 0, 255);
    str_cpy(b, N_NOTE[p / 2 % 12], 4);
    fmt_int(b + str_len(b), p / 24 - 1);
    if (p & 1) str_cpy(b + str_len(b), "+", 2);
}
static void punto_notes_values(char v[4][8])
{
    static const char *const OF[PQ_N] = {"/16", "/16", "/8", "/16T", "/8T"};
    pn_shape_t g;
    uint32_t k, n, cell;
    pn_shape(&g);
    pn_look(&g);
    for (k = 0; k < 4u; k++) str_cpy(v[k], "-", 8);
    if (!pn.on && !(song.playing && punto.loop[g.k].state >= PT_REC)) return;
    cell = pn.on ? pn.cell : pn_cell(&g, pn_head(&g));
    fmt_int(v[0], (int32_t)(cell / g.cells) + 1);
    str_cpy(v[0] + str_len(v[0]), ":", 2);
    fmt_int(v[0] + str_len(v[0]), (int32_t)(cell % g.cells) + 1);
    if (!pn.on || song.sel == KLEK) return;
    if (!pn.pick) { str_cpy(v[3], "OFF", 8); return; }
    str_cpy(v[1], v[0], 8);
    pn_name(v[2], &trk[g.k], &recording[pn.pick - 1u]);
    n = pn_len_at(&g, pn_len(&trk[g.k], pn.pick - 1u));
    if (n < 2u) str_cpy(v[3], "1/32", 8);
    else { fmt_int(v[3], (int32_t)n - 1); str_cpy(v[3] + str_len(v[3]), OF[punto.quant % PQ_N], 5); }
}
static int32_t pn_strip_x(const pn_shape_t *g, uint32_t at)
{
    return PN_X + (int32_t)(at / g->bar * (PN_W + 4u) / g->bars + at % g->bar * ((PN_W + 4u) / g->bars - 4u) / g->bar);
}
static void pn_strip(const pn_shape_t *g, uint32_t shown, uint32_t head)
{
    const track_t *t = &trk[g->k];
    uint32_t i, w = (PN_W + 4u) / g->bars - 4u;
    for (i = 0; i < g->bars * g->parts; i++) {
        uint32_t from = i % g->parts * g->view, to = from + g->view < g->bar ? from + g->view : g->bar;
        int32_t x = pn_strip_x(g, i / g->parts * g->bar + from), x1 = pn_strip_x(g, i / g->parts * g->bar) + (int32_t)(to * w / g->bar);
        cv_rect(x, 1, x1 - x - (to < g->bar), 6, i == shown ? PU_ACC : PU_LOW);
    }
    if (song.sel < NLOOP)
        for (i = 0; i < RECORD_MAX; i++) if (pn_note(t, i)) {
            uint32_t at = pn_on(t, i);
            cv_rect(pn_strip_x(g, at), 3, 2, 2, pn_view(g, at) == shown ? PU_BG : PU_MID);
        }
    if (song.playing) cv_rect(pn_strip_x(g, head), 0, 2, 9, PU_INK);
}
static void pn_roll(const pn_shape_t *g, uint32_t shown, uint32_t head)
{
    const track_t *t = &trk[g->k];
    uint32_t from = shown / g->parts * g->bar + shown % g->parts * g->view, i, at, len = g->bar * g->bars, end, pass;
    int32_t lo = 255, hi = 0, h, x, x1, y;
    #define PN_PX(p) (PN_X + (int32_t)((p) * PN_W / g->view))
    #define PN_V(i) ((int32_t)recorded_note(&recording[i]) * 2 + (recording[i].pitch > 0))
    end = g->bar - shown % g->parts * g->view;
    if (end > g->view) end = g->view;
    if (pn.on) {
        uint32_t c = pn_at(g, pn.cell) - from, c1 = c + g->grid;
        if (c1 > end) c1 = end;
        cv_rect(PN_PX(c), PN_Y, PN_PX(c1) - PN_PX(c), PN_H, PU_LOW);
    }
    for (at = 0; at <= end; at += g->beat) cv_rect(PN_PX(at), PN_Y, 1, PN_H, PU_LOW);
    if (song.sel == KLEK) {                      /* from the bottom: kick, snare, tom, hat, open hat, crash */
        if (punto.lcm) for (i = 0; i < end / PT_TICK; i++) for (pass = 0; pass < 6u; pass++)
            if ((klek_seen[(from / PT_TICK + i) & 255u] >> pass) & 1u)
                cv_disc((PN_PX(i * PT_TICK) + PN_PX((i + 1u) * PT_TICK)) / 2, PN_Y + PN_H - 6 - (int32_t)pass * 12, 7, PU_INK, 0);
    } else {
        for (i = 0; i < RECORD_MAX; i++) if (pn_note(t, i)) {        /* all the loop's: the bars are drawn alike */
            y = PN_V(i);
            if (y < lo) lo = y;
            if (y > hi) hi = y;
        }
        if (hi < lo) lo = hi = 120;
        if (hi - lo < 16) { lo -= (16 - hi + lo) / 2; hi = lo + 16; }
        h = clamp(2 * PN_H / (hi - lo + 1), 4, 8) - 1;
        for (pass = 0; pass < 2u; pass++) for (i = 0; i < RECORD_MAX; i++) {
            int mine = pn.on && pn.pick == i + 1u;
            if (mine != (int)pass || !pn_note(t, i)) continue;
            uint32_t on = pn_on(t, i), last = pn_len(t, i), red = recording_flags[i] & 1u;
            y = PN_Y + PN_H - h - (PN_V(i) - lo) * (PN_H - h) / (hi - lo);
            for (at = 0; at < 2u; at++, on += len) {     /* the end of one that goes over the loop's end is at its start */
                uint32_t a = on < len + from ? 0u : on - len - from, b = on + last;
                if (b <= len + from || a >= end) continue;
                b -= len + from;
                if (b > end) b = end;
                x = PN_PX(a) + 1; x1 = PN_PX(b) - 1;
                if (x1 < x + 3) x1 = x + 3;
                if (mine) { cv_rect(x - 2, y - 2, x1 - x + 4, h + 4, PU_INK); cv_rect(x - 1, y - 1, x1 - x + 2, h + 2, PU_BG); }
                if (h < 5 || x1 - x < 5) cv_rect(x, y, x1 - x, h, red ? PU_RED : mine ? PU_ACC : PU_INK);
                else cv_rrect(x, y, x1 - x, h, 2, red ? PU_RED : mine ? PU_ACC : PU_INK, PU_BG);
            }
        }
    }
    if (song.playing && head >= from && head < from + end) cv_rect(PN_PX(head - from), PN_Y, 2, PN_H, PU_ACC);
}
static PU_APART void punto_notes_view(void)
{
    pn_shape_t g;
    uint32_t head, shown, sig, top;
    if (pview.shown == PU_NOTES + 1u && fm1_ms - pview.ms < PU_VIEW_MS) return;
    pn_shape(&g);
    pn_look(&g);
    head = pn_head(&g);
    shown = pn_view(&g, pn.on ? pn_at(&g, pn.cell) : head);
    /* drawn again when it would look different */
    sig = 0x811C9DC5u;
    #define PN_SIG(v) (sig = (sig ^ (uint32_t)(v)) * 16777619u)
    PN_SIG(shown); PN_SIG(pn.on ? 1u + pn.cell : 0u); PN_SIG(pn.on ? pn.pick : 0u); PN_SIG(recording_generation); PN_SIG(song.sel);
    PN_SIG(song.playing ? 1u + head * PN_W / g.view : 0u); PN_SIG(g.bar); PN_SIG(g.bars); PN_SIG(g.beat); PN_SIG(g.grid);
    PN_SIG(trk[g.k].pattern); PN_SIG(punto.loop[g.k].state); PN_SIG(song.sel == KLEK ? klek_struck : 0u);
    if (pview.shown == PU_NOTES + 1u && sig == pn.sig) return;
    pview.ms = fm1_ms; pview.shown = PU_NOTES + 1u; pn.sig = sig;
    for (top = 0; top < PU_VIEW_H; top += cv_rows) {
        cv_begin_band(240, PU_VIEW_H, PU_BG, top);
        pn_strip(&g, shown, head);
        pn_roll(&g, shown, head);
        cv_blit_band(0, PU_VIEW_Y);
    }
}
