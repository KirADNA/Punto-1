/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the free-length loop (firmware/src/punto.c) through the real sequencer and note recorder (hostsim.c).
 * Times are in eighths. A take is played by the clock; the loop is then heard for some passes and its note-ons,
 * read off the track's recorded notes, are compared with what was played. */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int check(const char *what, int ok)
{
    printf("punto: %-88s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}
static double now8;                              /* eighths since the take's first note */
static uint32_t heard_n, heard_note[512];
static double heard_at[512];
static uint8_t was[RECORD_MAX];
static uint32_t was_left[RECORD_MAX];

static void block(void)
{
    int32_t o[2 * CTL];
    mix_block(o, CTL);
    if (song.playing) now8 += (double)CTL * song.g[G_BPM] * 2.0 / (60.0 * FS);
    for (uint32_t i = 0; i < RECORD_MAX; i++) {      /* a recorded note starts: sounding, with a new end */
        uint32_t s = (uint32_t)recording_sounding(i), left = s ? recording_run[i].left : 0u;
        if (s && (!was[i] || left != was_left[i]) && heard_n < 512u) {
            heard_note[heard_n] = recorded_note(&recording[i]);
            heard_at[heard_n++] = now8;
        }
        was[i] = (uint8_t)s; was_left[i] = left;
    }
}
static void until(double at) { while (now8 < at) block(); }
static void request(uint32_t r) { punto.req = (uint8_t)r; block(); }
static void on(uint32_t n) { input_on(&trk[0], n, 100); }
static void off(uint32_t n) { input_off(&trk[0], n); }
static void fresh(uint32_t bpm)
{
    host_tracks_init();
    song.g[G_BPM] = (int16_t)bpm;
    request(PTQ_CLEAR);
    for (uint32_t i = 0; i < 4; i++) block();
    now8 = 0; heard_n = 0;
    memset(was, 0, sizeof was); memset(was_left, 0, sizeof was_left);
    request(PTQ_REC);
}
/* a riff: notes 60, 61, .. one an eighth, for count eighths; REC at close */
static void riff(uint32_t bpm, uint32_t count, double close)
{
    fresh(bpm);
    for (uint32_t k = 0; k < count; k++) {
        until(k);
        on(60 + k);
        until(k + 0.5);
        off(60 + k);
    }
    until(close);
    request(PTQ_REC);
}
static int near(double a, double b) { return a - b < 0.03 && b - a < 0.03; }
static uint32_t notes_kept(void)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < RECORD_MAX; i++) n += recording_active(&trk[0], i) != 0;
    return n;
}
/* passes a .. b-1 of the riff heard, each note once and in time */
static int riff_heard(uint32_t len, uint32_t count, uint32_t a, uint32_t b)
{
    until(b * len - 0.1);
    uint32_t good = 0, in = 0;
    for (uint32_t h = 0; h < heard_n; h++) {
        if (heard_at[h] < a * len - 0.05) continue;
        in++;
        for (uint32_t p = a; p < b; p++)
            if (near(heard_at[h], p * len + (heard_note[h] - 60.0))) good++;
    }
    if (good != (b - a) * count || in != good)
        printf("  len %u: heard %u, in time %u, expected %u\n", len, in, good, (b - a) * count);
    return good == (b - a) * count && in == good;
}

static int test_armed(void)
{
    int bad = 0;
    fresh(120);
    for (uint32_t i = 0; i < FS / CTL; i++) block();
    bad += check("REC on an empty loop waits: no clock before the first note", punto.state == PT_ARMED && !song.playing);
    on(60); block();
    bad += check("the first note starts the take at the loop's zero", punto.state == PT_REC && song.playing && now8 < 0.02 &&
                 notes_kept() == 1);
    fresh(120);
    request(PTQ_REC);
    bad += check("REC again with nothing played: empty, not armed", punto.state == PT_EMPTY && !song.rec);
    return bad;
}
static int test_lengths(void)
{
    static const uint32_t BPM[] = {40, 97, 120, 240};
    static const double OFF[] = {-0.45, -0.2, 0.0, 0.2, 0.45};
    int bad = 0, len_ok = 1, play_ok = 1;
    for (uint32_t b = 0; b < NELEM(BPM); b++)
        for (uint32_t len = 1; len <= 13; len++)
            for (uint32_t k = 0; k < NELEM(OFF); k++) {
                riff(BPM[b], len, len + OFF[k]);
                len_ok &= trk[0].p[P_SLEN] == (int32_t)len;
                play_ok &= riff_heard(len, len, 2, 5) && punto.state == PT_PLAY && !song.rec;
            }
    bad += check("1..13 eighths, 40..240 BPM, REC up to 0.45 eighths early or late: the nearest eighth", len_ok);
    bad += check(".. and every note comes back once a pass, in time with the first pass", play_ok);
    riff(120, 7, 7.3);
    bad += check("closed late: the first note is already due and sounds at once", heard_n == 1 && heard_note[0] == 60 &&
                 near(heard_at[0], 7.3));
    return bad;
}
static int test_seam(void)
{
    int bad = 0;
    riff(120, 7, 6.8);                           /* closing: the last eighth goes on */
    until(6.9); on(80); until(7.4); off(80);
    int closing = punto.state == PT_PLAY;
    heard_n = 0; until(7 * 4 - 0.02);
    uint32_t in = 0;
    for (uint32_t h = 0; h < heard_n; h++) in += heard_note[h] == 80 && near(heard_at[h] - 7 * (int)(heard_at[h] / 7), 6.9);
    if (in != 3) for (uint32_t h = 0; h < heard_n; h++) printf("  %u at %.2f\n", heard_note[h], heard_at[h]);
    bad += check("closed early: a note played before the end is kept in its place", closing && in == 3 && trk[0].p[P_SLEN] == 7);

    fresh(120);
    on(60); until(0.5); off(60); until(3); on(64); until(3.5); off(64);
    until(5.05); on(60); until(5.3); request(PTQ_REC); until(5.6); off(60);
    bad += check("the riff's first note played again before a late REC is not doubled", trk[0].p[P_SLEN] == 5 && notes_kept() == 2);
    heard_n = 0; until(9.5);
    bad += check(".. and is not struck twice under the finger", heard_n == 1 && heard_note[0] == 64);

    fresh(120);
    on(60); until(0.5); off(60); until(4.95); on(60);
    until(4.98); request(PTQ_REC); until(5.6); off(60);
    bad += check("the first note anticipated by a hair is not doubled either", trk[0].p[P_SLEN] == 5 && notes_kept() == 1);

    fresh(120);
    on(60); until(0.5); off(60); until(5.1); on(72); until(5.3); request(PTQ_REC); until(5.9); off(72);
    heard_n = 0; until(14.9);
    in = 0;
    double len = 0;
    for (uint32_t h = 0; h < heard_n; h++) in += heard_note[h] == 72 && near(heard_at[h], h < 2 ? 10.1 : 0);
    for (uint32_t i = 0; i < RECORD_MAX; i++)
        if (recording_active(&trk[0], i) && recorded_note(&recording[i]) == 72)
            len = recording_gate(&recording[i], punto_unit()) / (double)punto_unit();
    bad += check("a new note played after the end goes to the beginning, with its real length", in == 1 && near(len, 0.8));

    fresh(120);
    on(60); until(2.9); request(PTQ_REC); until(3.05);
    bad += check("a note held through the close still sounds", punto.state == PT_PLAY && trk[0].p[P_SLEN] == 3 && live_held[0][1] >> 28 & 1u);
    off(60); block();
    bad += check(".. and ends with its key", !(recording_flags[recording_head[0]] & 1u));
    return bad;
}
static int test_dub(void)
{
    int bad = 0;
    riff(120, 7, 7.0);
    until(9.5); request(PTQ_REC);
    bad += check("REC on a loop: recording at once, mid-loop", punto.state == PT_DUB && rec_on(&trk[0]));
    until(10.25); on(90); until(10.6); off(90);
    until(24.4); on(91); until(24.7); off(91);
    bad += check("the overdub goes on for several passes, the length stays", punto.state == PT_DUB && trk[0].p[P_SLEN] == 7);
    request(PTQ_REC); until(27.9); heard_n = 0; until(34.9);
    uint32_t a = 0, b = 0;
    for (uint32_t h = 0; h < heard_n; h++) {
        a += heard_note[h] == 90 && near(heard_at[h], 31.25);
        b += heard_note[h] == 91 && near(heard_at[h], 31.4);
    }
    if (heard_n != 9) for (uint32_t h = 0; h < heard_n; h++) printf("  %u at %.2f\n", heard_note[h], heard_at[h]);
    bad += check("both layers and the riff come back in time", a == 1 && b == 1 && heard_n == 9 && !song.rec);
    return bad;
}
static int test_rest(void)
{
    int bad = 0;
    fresh(240);
    on(60); until(0.5); off(60); until(63.9);
    int before = punto.state == PT_REC;
    until(64.2);
    bad += check("64 eighths: the take closes by itself", before && punto.state == PT_PLAY && trk[0].p[P_SLEN] == 64);
    riff(120, 5, 5.0);
    until(7); request(PTQ_PLAY); block();
    bad += check("PLAY stops, the loop stays", !song.playing && punto.state == PT_PLAY && notes_kept() == 5);
    now8 = 0; heard_n = 0; request(PTQ_PLAY); block();
    bad += check("PLAY starts it from its first note", song.playing && riff_heard(5, 5, 1, 3));
    request(PTQ_REC); on(70); request(PTQ_PLAY); block(); off(70); block();
    bad += check("PLAY during an overdub: stopped, no longer recording", !song.playing && !song.rec && punto.state == PT_PLAY);
    request(PTQ_CLEAR); block();
    bad += check("CLEAR: empty, nothing left", punto.state == PT_EMPTY && !notes_kept() && !song.playing);
    riff(120, 4, 3.9);
    song.g[G_BPM] = 90;
    bad += check("another tempo keeps the length in eighths and the notes in time", riff_heard(4, 4, 2, 4));
    fresh(120);
    on(60); until(0.5); off(60); until(4.1); transport_req = 2; block(); block();
    bad += check("stopped from outside during the take: the loop so far", punto.state == PT_PLAY && trk[0].p[P_SLEN] == 4 && !song.rec);
    return bad;
}
int main(void)
{
    int bad = test_armed() + test_lengths() + test_seam() + test_dub() + test_rest();
    if (bad) printf("punto: %d FAILED\n", bad);
    return bad != 0;
}
