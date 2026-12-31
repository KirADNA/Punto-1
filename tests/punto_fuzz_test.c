/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: a careless player. Buttons, knobs, keys and MIDI at random through the real input, sequencer, sound and screen;
 * after every gesture what must always be true is checked. Arguments: episodes, first seed. */
#define MELODEE_PUNTO 1
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include "../firmware/src/punto_ui.c"
#include <math.h>

static uint32_t blocks, rs, seed, bad_n, step_n, redraws, takes, full;
static uint32_t rnd(uint32_t n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 3) % n; }
static char what[48];
static uint32_t master, bpm_ms;                    /* somebody else's clock: 0 not here, 1 silent, 2 running; ms from pulse to pulse, 1/16 */
static void fail(const char *why)
{
    if (bad_n++ < 25u) printf("punto fuzz: FAIL seed %u step %u after %s: %s (sel %u states %u %u %u, at %u of %u, page %u)\n", seed, step_n, what, why, song.sel,
        punto.loop[0].state, punto.loop[1].state, punto.loop[2].state, punto.at, punto.lcm, punto_ui_page());
}
static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t at = mi_w % MQ;
    midi_in_q[at] = (st >= 0xF8u ? 15u : st == 0xF2u ? 3u : st >> 4) | st << 8 | d1 << 16 | d2 << 24;
    midi_in_source[at] = 1; midi_in_ms[at] = fm1_ms; midi_in_time[at] = MIDI_TIME_NOW();
    mi_w++;
}
static uint64_t quanted;
static uint32_t edits;
static void always(void)                         /* true between any two blocks */
{
    uint32_t k, busy = 0, m = 0;
    for (k = 0; k < NLOOP; k++) {
        const ploop_t *l = &punto.loop[k];
        const track_t *t = &trk[k];
        uint32_t st = l->state;
        if (st > PT_DUB) fail("a state that is not one");
        if (st != PT_EMPTY && st != PT_PLAY) { busy++; if (song.sel != k && st != PT_DUB) fail("a take that is not the selected loop's"); }
        if (st < PT_REC) continue;
        if (t->p[P_SLEN] < 1 || t->p[P_SLEN] > (int32_t)NSTEP || t->p[P_SDIV] < 0 || t->p[P_SDIV] > 2) { fail("a length out of range"); continue; }
        if ((uint32_t)l->beats * l->bars != (uint32_t)t->p[P_SLEN]) fail("beats and bars are not the length");
        m = punto_meet(m, punto_ticks(t));
        if (song.playing && !punto.starting && punto.lcm && punto_pos(t) != punto.at % punto_ticks(t) * PT_TICK + punto.frac) fail("a loop is not where the common clock is");
    }
    /* every note where QUANT says, in order, and none that is past was missed (unless the loop or the grid changed on the way) */
    static uint32_t key0[NLOOP], pos0[NLOOP], fair[NLOOP];
    for (k = 0; k < NLOOP; k++) {
        const track_t *t = &trk[k]; uint32_t key = recording_key(t), pos = punto_pos(t), unit = punto_unit(t), last = 0, from;
        if (!song.playing || punto.starting || punto.loop[k].state < PT_REC || key != key0[k]) { fair[k] = 0; key0[k] = key; pos0[k] = pos; continue; }
        from = pos0[k]; pos0[k] = pos;
        if (pos < from) { fair[k] = 1; continue; }
        if (recording_schedule[k].period != unit || recording_schedule[k].key != key) continue;
        for (uint32_t i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i]) {
            if (recording_due[i] < last) fail("the notes are out of order");
            last = recording_due[i];
            if (!recording_active(t, i)) continue;
            quanted += punto.quant != 0;
            if (last != recording_on(t, &recording[i], unit)) fail("a note is not where QUANT says");
            if (fair[k] && last > from && last <= pos && !(recording_flags[i] & 4u)) fail("a note was missed");
        }
    }
    static uint8_t rec[NLOOP];
    for (k = 0; k < NLOOP; k++) { takes += rec[k] == PT_REC && punto.loop[k].state >= PT_PLAY; rec[k] = punto.loop[k].state; }
    full += punto.loop[0].state >= PT_PLAY && punto.loop[1].state >= PT_PLAY && punto.loop[2].state >= PT_PLAY;
    for (k = 0; k < NLOOP; k++) if (trk[k].pattern != psong.cur) fail("a loop from another block");
    if (trk[KLEK].pattern || !psong.n || psong.n > NBLOCK || psong.cur >= psong.n || (psong.next != PB_NONE && psong.next >= psong.n)) fail("no such block");
    for (k = 0; k < psong.n; k++) if (psong.b[k].klek > 100u || punto.klekiness > 100u) fail("no such Klekiness");
    static uint8_t at; blocks += at != psong.cur && song.playing; at = psong.cur;
    if (busy > 1u) fail("two takes at once");
    if (m != punto.lcm) fail("the Punto's distance is wrong");
    if (m && punto.at >= m) fail("past the Punto");
    for (k = 0; k < NPART; k++) for (uint32_t i = 0; i < 4u; i++) if (!isfinite(psnd.f[k][i])) fail("a filter gone mad");
}
static void run(uint32_t ms)
{
    for (; ms; ms--) {
        static uint32_t owed, beat;
        if (master == 2u && (beat += 16u) >= bpm_ms) { beat -= bpm_ms; midi(0xF8, 0, 0); }
        for (owed += FS; owed >= 1000u * CTL; owed -= 1000u * CTL) {
            int32_t o[2 * CTL];
            mix_block(o, CTL);
            always();
        }
        fm1_ms++;
        if (fm1_ms % 5u == 0) punto_ui_input();
        if (fm1_ms % 15u == 0) { punto_ui_leds(); punto_ui_draw(); }
    }
}
/* the screen as it was built up, change by change, and the same moment drawn anew */
static void same_screen(void)
{
    static uint16_t was[240 * 240];
    static const char *const PART[] = {"the icons' line", "the time", "the Punto's line", "the tracks", "the page's name", "the knobs"};
    static const uint8_t FROM[] = {0, 32, 64, 100, 188, 200};
    uint32_t i, n = 0, at = 0;
    if (pu.intro < 2u) return;
    if (pview.shown == punto_ui_page() + 1u) pview.shown = 0;       /* (EDIT's drawing: at this very moment too) */
    punto_ui_draw();
    memcpy(was, host_screen, sizeof was);
    pu.force = 1;
    punto_ui_draw();
    redraws++;
    for (i = 0; i < 240u * 240u; i++) if (was[i] != host_screen[i]) { if (!n++) at = i; }
    if (!n) return;
    for (i = 5; at / 240u < FROM[i]; i--) ;
    fail(PART[i]);
    if (bad_n < 25u) printf("    %u pixels, the first at %u, %u\n", n, at % 240u, at / 240u);
}
static void gesture(void)
{
    static const uint8_t B[] = {B_REC, B_REC, B_REC, B_PLAY, B_HOME, B_SEQ, B_GLO, B_EDIT, B_FX, B_ARP, B_SCL, B_ENV, B_LFO, B_OCTDN, B_OCTUP, B_SAVE};
    static const char *const BN[] = {"REC", "REC", "REC", "PLAY", "HOME", "SEQ", "GLO", "EDIT", "FX", "ARP", "SEL", "ENV", "LFO", "OCT-", "OCT+", "SAVE"};
    uint32_t r = rnd(100), k;
    if (!rnd(6)) {                               /* the notes, one by one */
        pu.page = PU_NOTES; pu.fx_lock = 0; k = rnd(4); edits += pn.on;
        int32_t n = rnd(4) ? (int32_t)rnd(7) - 3 : (int32_t)rnd(41) - 20;
        host_enc[panel.enc[EN_K1 + k]] = n * panel.dir[EN_K1 + k];
        snprintf(what, sizeof what, "NOTES, KNOB %u by %d", k + 1u, n);
        return;
    }
    if (!rnd(25)) { punto.quant = (uint8_t)rnd(PQ_N); snprintf(what, sizeof what, "QUANT %u", punto.quant); return; }
    if (!rnd(12)) { pu.page = PU_SONG; pu.fx_lock = 0; host_pressed |= 1u << panel.btn[B_SAVE]; snprintf(what, sizeof what, "SAVE on the SONG page"); if (rnd(2)) host_enc[panel.enc[EN_K1]] = (int32_t)rnd(5) - 2; return; }
    if (r < 34u) {
        k = rnd(NELEM(B));
        if ((fm1_in.buttons >> panel.btn[B[k]]) & 1u) { fm1_in.buttons &= ~(1u << panel.btn[B[k]]); snprintf(what, sizeof what, "%s up", BN[k]); }
        else { fm1_in.buttons |= 1u << panel.btn[B[k]]; host_pressed |= 1u << panel.btn[B[k]]; snprintf(what, sizeof what, "%s down", BN[k]);
               if (rnd(4)) { run(20 + rnd(60)); fm1_in.buttons &= ~(1u << panel.btn[B[k]]); snprintf(what, sizeof what, "%s", BN[k]); } }
    } else if (r < 60u) {
        k = rnd(NE);
        int32_t n = rnd(6) ? (int32_t)rnd(5) - 2 : (int32_t)rnd(61) - 30;
        host_enc[k] = n;
        snprintf(what, sizeof what, "knob %u by %d", k, n);
    } else if (r < 88u) {
        k = rnd(27);
        if ((fm1_in.notes >> k) & 1u) fm1_in.notes &= ~(1u << k); else { fm1_in.notes |= 1u << k; host_notes |= 1u << k; }
        snprintf(what, sizeof what, "key %u", k);
    } else if (r < 97u) {
        uint32_t ch = rnd(5), on = rnd(2);
        midi((on ? 0x90u : 0x80u) | (ch == 4u ? 9u : ch), 30u + rnd(60), on ? 1u + rnd(127) : 0u);
        snprintf(what, sizeof what, "MIDI note");
    } else {
        static const uint8_t CC[] = {1, 7, 64, 71, 74, 120, 121, 123, 16, 17, 18, 19, 80, 81, 82, 83, 21, 22, 23, 24, 25, 26, 27, 28};
        k = rnd(3);
        if (master && rnd(2)) {
            uint32_t m = rnd(5);
            if (m == 3u) midi(0xF2, rnd(64), 0);
            midi(m == 0u ? 0xFC : m >= 2u ? 0xFB : 0xFA, 0, 0);
            master = m ? 2 : 1;
            snprintf(what, sizeof what, "the master's %s", m == 0u ? "stop" : m >= 2u ? "continue" : "start");
        } else if (k == 0) for (uint32_t many = rnd(3) ? 1u : 1u + rnd(90), ch = rnd(16), cc = CC[rnd(NELEM(CC))]; many; many--) midi(0xB0u | ch, cc, rnd(128)); else if (k == 1) midi(0xE0u | rnd(4), rnd(128), rnd(128)); else fm1_in.buttons = fm1_in.notes = 0;
        if (strncmp(what, "the master", 10)) snprintf(what, sizeof what, k == 0 ? "a MIDI controller" : k == 1 ? "a bend" : "all let go");
    }
}
/* a song already there: blocks of up to three loops, any lengths and scales, their notes anywhere in them */
static void prepared(void)
{
    uint32_t b, k, i, many = 1u + rnd(5);
    for (b = 0; b < many; b++) {
        if (b && (punto_song_add((int)rnd(2), 1u + rnd(3)) || !punto_song_open(psong.n - 1u))) return;
        for (k = 0; k < NLOOP; k++) {
            ploop_t *l = &punto.loop[k];
            track_t *t = &trk[k];
            if (!rnd(4)) continue;
            l->len = (uint8_t)(1u + rnd(rnd(3) ? 9u : 40u)); l->div = (uint8_t)rnd(3); l->bars = 1;
            punto_scale_set(k, rnd(PUNTO_SCALES));
            punto_wipe(k);
            for (i = rnd(9); i--;) {
                uint32_t at = rnd(l->len), note = 40u + rnd(40);
                punto_quarter[k][note] = (uint8_t)rnd(2);
                t->seq_idx = (uint16_t)at; t->seq_pos = rnd(3) ? 0u : rnd(punto_unit(t));
                t->step[at].time = ST_NOTE;
                recording_note(t, note, 60u + rnd(60), at);
                recording_release(t, note);
            }
            l->state = PT_PLAY;
            t->seq_idx = 0; t->seq_pos = 0;
            punto_lcm();
        }
        if (!rnd(3)) punto.storto = (uint8_t)rnd(3);
    }
    punto.at = punto.frac = 0;
    psong.on = (uint8_t)rnd(2);
    punto.mantra = (uint8_t)rnd(2);
}
static void episode(void)
{
    uint32_t i, k, n = 60u + rnd(120);
    master = !rnd(4); bpm_ms = 200u + rnd(400);
    song.g[G_CLOCK] = (int16_t)master;
    song.g[G_BPM] = (int16_t)(60 + rnd(180));
    if (rnd(3) && !song.playing) { punto_song_reset(); for (k = 0; k < NLOOP; k++) punto_wipe(k); prepared(); }
    for (step_n = 0; step_n < n; step_n++) {
        gesture();
        run(rnd(5) ? 5u + rnd(120) : rnd(12) ? 200u + rnd(900) : 5200u);
        if (!rnd(3)) same_screen();
    }
    snprintf(what, sizeof what, "the end");
    fm1_in.buttons = fm1_in.notes = 0;
    psong.on = 0; psong.next = PB_NONE;
    for (k = 0; k < 16u; k++) midi(0xB0u | k, 64, 0);
    for (k = 0; k < 16u; k++) midi(0xB0u | k, 123, 0);
    run(50);
    if (master) { midi(0xFC, 0, 0); master = 0; run(50); song.g[G_CLOCK] = 0; run(50); }
    if ((k = punto_busy()) < NLOOP) { host_pressed |= 1u << panel.btn[B_REC]; run(100); }
    for (k = 0; k <= KLEK; k++) if (punto_keys(k)) fail("a key left down");
    if (punto.lcm && song.playing) {             /* a bar later: no loop still silent for its player, Storto as asked for */
        uint32_t ms = 0;
        for (k = 0; k < NLOOP; k++) if (punto.loop[k].state == PT_PLAY) { uint32_t len = punto_ticks(&trk[k]) * 15000u / (uint32_t)song.g[G_BPM]; if (len > ms) ms = len; }
        run(ms + ms / 4u + 200u);
        if (punto.hand) fail("a loop that does not come back after the hands");
        if (punto.storto != punto.turn) fail("Storto never as asked for");
        same_screen();
    }
    if (song.playing) { host_pressed |= 1u << panel.btn[B_PLAY]; run(60); }
    if (song.playing) fail("it does not stop");
    for (k = 0; k < NPART; k++) if (psnd.v[k][PS_REL] > 40u) psnd.v[k][PS_REL] = 40;     /* (the longest take minutes, as they should) */
    for (i = 0; i < 60u; i++) {
        uint32_t on = 0;
        for (k = 0; k < NPART; k++) for (uint32_t v = 0; v < NVOICE; v++) on += trk[k].v[v].active;
        if (!on) break;
        run(500);
    }
    if (i == 60u) {
        fail("a note never ends");
        for (k = 0; k < NPART; k++) for (uint32_t v = 0; v < NVOICE; v++) if (trk[k].v[v].active)
            printf("    track %u voice %u: note %u gate %u stage %u level %d, engine %d, sound %u, REL %u, pedal/owners %u, held %u\n", k, v, trk[k].v[v].note, trk[k].v[v].gate, trk[k].v[v].stage,
                (int)trk[k].v[v].env_out, trk[k].eng_req, pu.sound[k], psnd.v[k][PS_REL], midi_owners[k], (uint32_t)punto_keys(k));
    }
    for (k = 0; k < NLOOP; k++) for (i = 0; i < 128u; i++) if (recording_refs[k][i]) { fail("a recorded note still counted as sounding"); k = NLOOP - 1u; break; }
    punto.req = PTQ_CLEAR_ALL;
    run(60);
    for (k = 0; k < NLOOP; k++) if (punto.loop[k].state != PT_EMPTY || recording_head[recording_owner(&trk[k])] < RECORD_MAX) fail("not all cleared");
    if (!rnd(3)) { punto_song_reset(); for (i = 0; i < RECORD_MAX; i++) if (recording[i].vel) { fail("a note of no block"); break; } }
}
int main(int argc, char **argv)
{
    uint32_t n = argc > 1 ? (uint32_t)atoi(argv[1]) : 40u, first = argc > 2 ? (uint32_t)atoi(argv[2]) : 1u;
    ui_power_on();
    song.ntrk = NPART;
    screen_clear();
    pu.intro = 2;
    run(100);
    for (seed = first; seed < first + n; seed++) { rs = seed * 2654435761u | 1u; episode(); }
    printf("punto fuzz: %u episodes from %u: %u takes, %u s with three loops, %u blocks begun, %u screens drawn twice, %u turns in NOTES   %s\n", n, first, takes, full / (FS / CTL), blocks, redraws, edits, bad_n ? "FAIL" : "ok");
    return bad_n != 0;
}
