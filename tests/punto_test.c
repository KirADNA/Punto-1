/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the loop of a chosen length (firmware/src/punto.c) through the real sequencer and note recorder (hostsim.c).
 * Times are in the loop's beats, from its zero. A take is played by the clock; the loop is then heard for some passes and its note-ons,
 * read off the track's recorded notes, are compared with what was played. */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int check(const char *what, int ok)
{
    printf("punto: %-88s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}
static double now8;                              /* beats since the loop's zero */
static uint32_t heard_n, heard_note[512];
static double heard_at[512];
static uint8_t was[RECORD_MAX];
static uint32_t was_left[RECORD_MAX];

static void block(void)
{
    int32_t o[2 * CTL];
    mix_block(o, CTL);
    if (song.playing) now8 += (double)CTL * song.g[G_BPM] * (1u << punto.div) / (60.0 * FS);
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
static double counted;                           /* quarters the count-in took */
static void fresh(uint32_t bpm, uint32_t len, uint32_t div)      /* an empty loop, REC, in the count-in */
{
    host_tracks_init();
    song.g[G_BPM] = (int16_t)bpm;
    punto.len = (uint8_t)len; punto.div = (uint8_t)div;
    request(PTQ_CLEAR);
    for (uint32_t i = 0; i < 4; i++) block();
    now8 = counted = 0; heard_n = 0;
    memset(was, 0, sizeof was); memset(was_left, 0, sizeof was_left);
    request(PTQ_REC);
}
static void zero(void)                           /* on to the loop's zero */
{
    while (!song.playing && counted < 10) { block(); counted += (double)CTL * song.g[G_BPM] / (60.0 * FS); }
}
static void note(uint32_t n, double at, double to) { until(at); on(n); until(to); off(n); }
/* a riff: note 60 + k on beat first + k, count of them, then the take left to close by itself */
static void riff(uint32_t bpm, uint32_t len, uint32_t div, uint32_t first, uint32_t count)
{
    fresh(bpm, len, div);
    zero();
    for (uint32_t k = first; k < first + count; k++) note(60 + k, k + 0.02, k + 0.5);
    until(len + 0.1);
}
static int near(double a, double b) { return a - b < 0.04 && b - a < 0.04; }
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
            if (near(heard_at[h], p * len + (heard_note[h] - 60.0) + 0.02)) good++;
    }
    if (good != (b - a) * count || in != good)
        printf("  len %u: heard %u, in time %u, expected %u\n", len, in, good, (b - a) * count);
    return good == (b - a) * count && in == good;
}

static int test_count(void)
{
    int bad = 0;
    fresh(120, 7, 1);
    int waits = punto.state == PT_COUNT && !song.playing;
    zero(); block();
    bad += check("REC counts four quarters, then the loop starts by itself", waits && near(counted, 4) && punto.state == PT_REC);
    fresh(120, 7, 1);
    for (uint32_t i = 0; i < 500; i++) block();
    request(PTQ_REC);
    for (uint32_t i = 0; i < 4 * FS / CTL; i++) block();
    bad += check("REC again during the count: empty, nothing starts", punto.state == PT_EMPTY && !song.rec && !song.playing);
    fresh(120, 4, 1);
    while (cin_left > 1) block();
    while (cin_pos < beat_samples() - FS / 50u) block();
    on(60); zero(); until(0.5); off(60); until(4.1); heard_n = 0; until(8.2);
    bad += check("a first note played a hair before the start is on the loop's zero", notes_kept() == 1 && heard_n == 1 &&
                 near(heard_at[0], 8.0));
    return bad;
}
static int test_lengths(void)
{
    static const uint32_t BPM[] = {40, 97, 120, 240};
    int bad = 0, len_ok = 1, play_ok = 1, gap_ok = 1;
    for (uint32_t b = 0; b < NELEM(BPM); b++)
        for (uint32_t div = 0; div < 3; div++)
            for (uint32_t len = 1; len <= 13; len += 2) {
                riff(BPM[b], len, div, 0, len);
                len_ok &= punto.state == PT_PLAY && !song.rec && trk[0].p[P_SLEN] == (int32_t)len && trk[0].p[P_SDIV] == (int32_t)div;
                play_ok &= riff_heard(len, len, 2, 4);
                if (len >= 5) {                  /* two beats empty at the start, one at the end */
                    riff(BPM[b], len, div, 2, len - 3);
                    gap_ok &= riff_heard(len, len - 3, 2, 4);
                }
            }
    bad += check("1..13 beats of 1/4, 1/8, 1/16 at 40..240 BPM: the take closes by itself at that length", len_ok);
    bad += check(".. and every note comes back once a pass, in time with the first pass", play_ok);
    bad += check("silence at the start and at the end stays in the loop", gap_ok);
    fresh(120, 5, 1); zero(); until(5.1);
    bad += check("a pass with nothing played: a silent loop, ready for more", punto.state == PT_PLAY && song.playing && !notes_kept());
    request(PTQ_REC); note(60, 6.0, 6.5); request(PTQ_REC); heard_n = 0; until(15.5);
    bad += check(".. filled later", heard_n == 1 && near(heard_at[0], 11));
    fresh(240, 64, 1); zero(); until(63.9);
    int before = punto.state == PT_REC;
    until(64.1);
    bad += check("the longest, 64 beats", before && punto.state == PT_PLAY);
    return bad;
}
static int test_edges(void)
{
    int bad = 0;
    fresh(120, 7, 1); zero(); note(60, 0.02, 0.5); until(3); request(PTQ_REC); note(61, 4, 4.5);
    bad += check("REC during the take: no more notes, the same length", punto.state == PT_PLAY && notes_kept() == 1 && trk[0].p[P_SLEN] == 7);
    heard_n = 0; until(13.9);
    bad += check(".. in time", heard_n == 1 && near(heard_at[0], 7.02));

    fresh(120, 5, 1); zero(); note(60, 0.02, 0.5); note(60, 4.96, 5.5);
    bad += check("the first note struck again a hair before the end is not doubled", notes_kept() == 1);
    fresh(120, 5, 1); zero(); note(60, 0.02, 0.5); note(60, 4.5, 4.8); until(5.1);
    bad += check(".. on the last sixteenth it is", notes_kept() == 2);
    fresh(120, 5, 1); zero(); note(60, 0.02, 0.5); note(72, 4.9, 5.1);
    heard_n = 0; until(19.95);
    uint32_t in = 0;
    for (uint32_t h = 0; h < heard_n; h++) in += heard_note[h] == 72;
    bad += check("another note a hair before the end stays there", in == 3 && notes_kept() == 2);

    fresh(120, 3, 1); zero(); until(1); on(60); until(3.2);
    bad += check("a note held through the end still sounds", punto.state == PT_PLAY && live_held[0][1] >> 28 & 1u);
    off(60); block();
    bad += check(".. and ends with its key", notes_kept() == 1 && !(recording_flags[recording_head[0]] & 1u));
    return bad;
}
static int test_resize(void)
{
    int bad = 0;
    riff(120, 5, 1, 0, 5);
    until(6); punto.len = 7; until(12.0); heard_n = 0; until(18.9);
    uint32_t ok = 0;
    for (uint32_t h = 0; h < heard_n; h++) ok += near(heard_at[h], 12.02 + heard_note[h] - 60);
    bad += check("two beats more: a gap at the end, the notes in place", heard_n == 5 && ok == 5 && trk[0].p[P_SLEN] == 7);
    until(23.5); punto.len = 3; block();             /* on beat 4 of 7 */
    until(23.9); heard_n = 0; until(29.9); ok = 0;
    for (uint32_t h = 0; h < heard_n; h++) ok += near(heard_at[h], 24.02 + (h / 3) * 3 + heard_note[h] - 60);
    bad += check("shorter than where it is: this beat is the last, then three beats", heard_n == 6 && ok == 6);
    punto.len = 5; until(35.1); heard_n = 0; until(39.9);
    bad += check("long again: the notes beyond the end were kept", notes_kept() == 5 && heard_n >= 4);
    punto.div = 0; until(45);
    bad += check("what a beat lasts does not change under a recorded loop", trk[0].p[P_SDIV] == 1);
    return bad;
}
static int test_dub(void)
{
    int bad = 0;
    riff(120, 7, 1, 0, 7);
    until(9.5); request(PTQ_REC);
    bad += check("REC on a loop: recording at once, mid-loop", punto.state == PT_DUB && rec_on(&trk[0]));
    punto.len = 9;
    note(90, 10.25, 10.6); note(91, 24.4, 24.7);
    bad += check("the overdub goes on for several passes, the length stays", punto.state == PT_DUB && trk[0].p[P_SLEN] == 7);
    punto.len = 7;
    request(PTQ_REC); until(27.9); heard_n = 0; until(34.9);
    uint32_t a = 0, b = 0;
    for (uint32_t h = 0; h < heard_n; h++) {
        a += heard_note[h] == 90 && near(heard_at[h], 31.25);
        b += heard_note[h] == 91 && near(heard_at[h], 31.4);
    }
    bad += check("both layers and the riff come back in time", a == 1 && b == 1 && heard_n == 9 && !song.rec);
    return bad;
}
static int test_transport(void)
{
    int bad = 0;
    riff(120, 5, 1, 0, 5);
    until(7); request(PTQ_PLAY); block();
    bad += check("PLAY stops, the loop stays", !song.playing && punto.state == PT_PLAY && notes_kept() == 5);
    now8 = 0; heard_n = 0; request(PTQ_PLAY); block();
    bad += check("PLAY starts it from its zero", song.playing && riff_heard(5, 5, 1, 3));
    request(PTQ_REC); on(70); request(PTQ_PLAY); block(); off(70); block();
    bad += check("PLAY during an overdub: stopped, no longer recording", !song.playing && !song.rec && punto.state == PT_PLAY);
    request(PTQ_CLEAR); block();
    bad += check("CLEAR: empty, nothing left", punto.state == PT_EMPTY && !notes_kept() && !song.playing);
    riff(120, 4, 1, 0, 4);
    song.g[G_BPM] = 90;
    bad += check("another tempo keeps the notes in time", riff_heard(4, 4, 2, 4));
    fresh(120, 8, 1); zero(); note(60, 0.02, 0.5); until(4.1); transport_req = 2; block(); block();
    bad += check("stopped from outside during the take: what there is, the length chosen", punto.state == PT_PLAY &&
                 trk[0].p[P_SLEN] == 8 && notes_kept() == 1 && !song.rec);
    return bad;
}
int main(void)
{
    int bad = test_count() + test_lengths() + test_edges() + test_resize() + test_dub() + test_transport();
    if (bad) printf("punto: %d FAILED\n", bad);
    return bad != 0;
}
