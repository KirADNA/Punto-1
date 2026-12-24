/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: what the heaviest moment costs. The instructions (counted by the kernel, this Mac's) of each audio block, with
 * three loops full of notes: the usual ones, and the one in which another block of the song begins. */
#define MELODEE_PUNTO 1
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include "../firmware/src/punto_ui.c"

static const char *shots;
static int pcheck(const char *what, int ok) { printf("punto ui: %-80s %s\n", what, ok ? "ok" : "FAIL"); return ok ? 0 : 1; }
static void p_run(uint32_t ms)
{
    for (uint32_t s = 0; s < ms * (FS / 1000u); s += CTL) { int32_t o[2 * CTL]; mix_block(o, CTL); }
    fm1_ms += ms;
}
static void p_frame(void) { punto_ui_input(); p_run(3); punto_ui_input(); punto_ui_leds(); punto_ui_draw(); }
static void p_press(uint32_t b) { host_pressed |= 1u << panel.btn[b]; fm1_in.buttons |= 1u << panel.btn[b]; p_frame(); }
static void let_go(void) { fm1_in.buttons = 0; p_frame(); }
static void p_tap(uint32_t b) { p_press(b); let_go(); }
static void p_turn(uint32_t role, int32_t n) { host_enc[panel.enc[role]] = n * panel.dir[role]; p_run(300); p_frame(); }
static void p_play(uint32_t k, uint32_t on, uint32_t gap)
{
    fm1_in.notes = host_notes = 1u << k; p_run(on); fm1_in.notes = 0; p_run(gap); p_frame();
}
#include <libproc.h>
#include <sys/resource.h>
#include <unistd.h>
static uint64_t ins(void)
{
    struct rusage_info_v4 r;
    return proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&r) ? 0 : r.ri_instructions;
}
static uint64_t own;                             /* what counting costs */
static uint64_t cost(void) { int32_t o[2 * CTL]; uint64_t a = ins(); mix_block(o, CTL); uint64_t c = ins() - a; fm1_ms += (fm1_ms & 3u) != 0; return c > own ? c - own : 0; }
static void fill(uint32_t each)
{
    for (uint32_t k = 0; k < NLOOP; k++) {
        punto.loop[k].len = 64; punto.loop[k].div = 2; punto.loop[k].bars = 1; punto_wipe(k); punto.loop[k].state = PT_PLAY;
        for (uint32_t i = 0; i < each; i++) {
            uint32_t s = i * 7u % 64u; trk[k].seq_idx = (uint16_t)s; trk[k].seq_pos = (i * 911u) % punto_unit(&trk[k]); trk[k].step[s].time = ST_NOTE;
            recording_note(&trk[k], 40 + i % 40, 90, s); recording_release(&trk[k], 40 + i % 40);
        }
    }
    punto_lcm(); punto.at = punto.frac = 0;
}
int main(void)
{
    static const uint32_t EACH[] = {16, 48, 110, 170};
    ui_power_on(); song.ntrk = NPART; screen_clear(); p_frame(); p_run(3000); p_frame(); p_tap(B_HOME);
    int bad = 0; uint64_t a = ins(), b = 0; for (int i = 0; i < 1000; i++) b = ins(); own = (b - a) / 1000;
    for (uint32_t e = 0; e < NELEM(EACH); e++) {
        uint64_t top = 0, start = 0, sum = 0, swap = 0, n = 0, copy;
        punto_song_reset(); fill(EACH[e]);
        a = ins(); uint32_t r = punto_song_add(1, 1); copy = ins() - a - own;
        psong.on = 1; seq_start();
        for (uint32_t i = 0; i < 60000 && n < 40000; i++) {
            for (uint32_t k = 0; k < NLOOP; k++) pattern_prepare(k, punto_song_ahead());
            uint32_t was = psong.cur; uint64_t c = cost();
            if (psong.cur != was) { if (c > swap) swap = c; } else { sum += c; n++; if (!i) start = c; else if (c > top) top = c; }
        }
        uint64_t turn = 0;                       /* QUANT turned while they play */
        psong.on = 0;
        for (uint32_t q = 1; q < 60u; q++) {
            punto.quant = (uint8_t)(q * 2u % PQ_N);
            for (uint32_t i = 0; i < 37u; i++) { uint64_t c = cost(); if (c > turn) turn = c; }
        }
        punto.quant = PQ_OFF;
        uint64_t put = 0, after = 0, look = 0;   /* NOTES: a note moved (the interrupts are off meanwhile), the audio right after, the page drawn */
        song.sel = 0; pu.page = PU_NOTES;
        for (uint32_t q = 0, i = 0; q < 200u; q++, i += 5u) {
            while (!pn_note(&trk[0], i % RECORD_MAX)) i++;
            recorded_note_t m = recording[i % RECORD_MAX]; pn_place(&m, q * 1777u % (punto_ticks(&trk[0]) * PT_TICK), punto_unit(&trk[0]));
            uint64_t c = ins(); (void)pn_put(&trk[0], i % RECORD_MAX, &m, trk[0].pattern); c = ins() - c; if (c > own && c - own > put) put = c - own;
            for (uint32_t z = 0; z < 9u; z++) { c = cost(); if (c > after) after = c; }
            pn.sig = 0; pview.shown = 0; c = ins(); punto_notes_view(); c = ins() - c; if (c > look) look = c;
        }
        pu.page = PU_HOME;
        seq_stop(); int32_t o[2 * CTL]; mix_block(o, CTL);
        /* another block begins for what a start costs, and a copy keeps the interrupts off for no longer than that takes */
        int ok = !own || (!r && swap <= start + start / 4u && top <= start + start / 4u && turn <= start + start / 4u && after <= start + start / 4u && put < start && copy < 600000u);
        printf("punto cost: %3u notes a loop: a block %6llu, the start %7llu, later at most %7llu, the song goes on %7llu, a copy %8llu, QUANT turned %7llu; a note moved %6llu, then %7llu, NOTES drawn %8llu %s\n", EACH[e], sum / n, start, top, swap, copy, turn, put, after, look, ok ? "ok" : "FAIL");
        bad += !ok;
    }
    return bad;
}
