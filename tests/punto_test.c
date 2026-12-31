/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the loop of a chosen length (firmware/src/punto.c) through the real sequencer and note recorder (hostsim.c).
 * Times are in the loop's beats, from its zero. A take is played by the clock; the loop is then heard for some passes and its note-ons,
 * read off the track's recorded notes, are compared with what was played. */
#define MELODEE_PUNTO 1
#define main hostsim_main
#include "hostsim.c"
#undef main
static uint32_t pattern_room(void) { return 1u << 20; }     /* (a save's: project.c, not here) */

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

/* most tests want a loop of one pass: REC again as soon as it has gone round (0: nobody presses it) */
static int one_pass = 1;
static void close_pass(void)
{
    static uint8_t was_[NLOOP];
    for (uint32_t k = 0; k < NLOOP; k++) {
        if (one_pass && was_[k] == PT_REC && punto.loop[k].state == PT_DUB) punto_disarm(k);
        was_[k] = punto.loop[k].state;
    }
}
static void block(void)
{
    int32_t o[2 * CTL];
    mix_block(o, CTL);
    close_pass();
    if (song.playing) now8 += (double)CTL * song.g[G_BPM] * (1u << punto.loop[0].div) / (60.0 * FS);
    for (uint32_t i = 0; i < RECORD_MAX; i++) {      /* a recorded note starts: sounding, with a new end */
        uint32_t s = (uint32_t)recording_sounding(i), left = s ? recording_run[i].left : 0u;
        if (s && (!was[i] || left != was_left[i]) && heard_n < 512u) {
            heard_note[heard_n] = recording_message[i] & 127u;   /* (as played: Mantra) */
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
    for (uint32_t k = NLOOP; k--;) { song.sel = (uint8_t)k; request(PTQ_CLEAR); }
    punto.loop[0].len = (uint8_t)len; punto.loop[0].div = (uint8_t)div;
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
    int waits = punto.loop[0].state == PT_COUNT && !song.playing;
    zero(); block();
    bad += check("REC counts four quarters, then the loop starts by itself", waits && near(counted, 4) && punto.loop[0].state == PT_REC);
    fresh(120, 7, 1);
    for (uint32_t i = 0; i < 500; i++) block();
    request(PTQ_REC);
    for (uint32_t i = 0; i < 4 * FS / CTL; i++) block();
    bad += check("REC again during the count: empty, nothing starts", punto.loop[0].state == PT_EMPTY && !song.rec && !song.playing);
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
                len_ok &= punto.loop[0].state == PT_PLAY && !song.rec && trk[0].p[P_SLEN] == (int32_t)len && trk[0].p[P_SDIV] == (int32_t)div;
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
    bad += check("a pass with nothing played: a silent loop, ready for more", punto.loop[0].state == PT_PLAY && song.playing && !notes_kept());
    request(PTQ_REC); note(60, 6.0, 6.5); request(PTQ_REC); heard_n = 0; until(15.5);
    bad += check(".. filled later", heard_n == 1 && near(heard_at[0], 11));
    fresh(240, 64, 1); zero(); until(63.9);
    int before = punto.loop[0].state == PT_REC;
    until(64.1);
    bad += check("the longest, 64 beats", before && punto.loop[0].state == PT_PLAY);
    return bad;
}
static int test_edges(void)
{
    int bad = 0;
    fresh(120, 7, 1); zero(); note(60, 0.02, 0.5); until(3); request(PTQ_REC); note(61, 4, 4.5);
    bad += check("REC during the take: no more notes, the same length", punto.loop[0].state == PT_PLAY && notes_kept() == 1 && trk[0].p[P_SLEN] == 7);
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
    bad += check("a note held through the end still sounds", punto.loop[0].state == PT_PLAY && live_held[0][1] >> 28 & 1u);
    off(60); block();
    bad += check(".. and ends with its key", notes_kept() == 1 && !(recording_flags[recording_head[0]] & 1u));
    return bad;
}
static int test_resize(void)
{
    int bad = 0;
    riff(120, 5, 1, 0, 5);
    until(6); punto.loop[0].len = 7; until(12.0); heard_n = 0; until(18.9);
    uint32_t ok = 0;
    for (uint32_t h = 0; h < heard_n; h++) ok += near(heard_at[h], 12.02 + heard_note[h] - 60);
    bad += check("two beats more: a gap at the end, the notes in place", heard_n == 5 && ok == 5 && trk[0].p[P_SLEN] == 7);
    until(23.5); punto.loop[0].len = 3; block();     /* 4.5 beats from the last start, at 19 */
    bad += check("shorter: where the count of beats from the last start says", trk[0].seq_idx == 1);
    heard_n = 0; until(30.9); ok = 0;
    for (uint32_t h = 0; h < heard_n; h++) ok += near(heard_at[h], 24.02 + h) && heard_note[h] == 60 + (h + 2) % 3;
    bad += check(".. then three beats a pass", heard_n == 7 && ok == 7);
    punto.loop[0].len = 5; until(31.5);
    bad += check("long again: the notes beyond the end were kept", notes_kept() == 5);
    punto.loop[0].div = 0; until(45);
    bad += check("what a beat lasts does not change under a recorded loop", trk[0].p[P_SDIV] == 1);
    return bad;
}
static int test_dub(void)
{
    int bad = 0;
    riff(120, 7, 1, 0, 7);
    until(9.5); request(PTQ_REC);
    bad += check("REC on a loop: recording at once, mid-loop", punto.loop[0].state == PT_DUB && rec_on(&trk[0]));
    punto.loop[0].len = 9;
    note(90, 10.25, 10.6); note(91, 24.4, 24.7);
    bad += check("the overdub goes on for several passes, the length stays", punto.loop[0].state == PT_DUB && trk[0].p[P_SLEN] == 7);
    punto.loop[0].len = 7;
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
    bad += check("PLAY stops, the loop stays", !song.playing && punto.loop[0].state == PT_PLAY && notes_kept() == 5);
    now8 = 0; heard_n = 0; request(PTQ_PLAY); block();
    bad += check("PLAY starts it from its zero", song.playing && riff_heard(5, 5, 1, 3));
    request(PTQ_REC); on(70); request(PTQ_PLAY); block(); off(70); block();
    bad += check("PLAY during an overdub: stopped, no longer recording", !song.playing && !song.rec && punto.loop[0].state == PT_PLAY);
    request(PTQ_CLEAR); block();
    bad += check("CLEAR: empty, nothing left", punto.loop[0].state == PT_EMPTY && !notes_kept() && !song.playing);
    riff(120, 4, 1, 0, 4);
    song.g[G_BPM] = 90;
    bad += check("another tempo keeps the notes in time", riff_heard(4, 4, 2, 4));
    fresh(120, 8, 1); zero(); note(60, 0.02, 0.5); until(4.1); transport_req = 2; block(); block();
    bad += check("stopped from outside during the take: what there is, the length chosen", punto.loop[0].state == PT_PLAY &&
                 trk[0].p[P_SLEN] == 8 && notes_kept() == 1 && !song.rec);
    return bad;
}
/* loop k, empty: length, REC */
static void loop_rec(uint32_t k, uint32_t len, uint32_t div)
{
    song.sel = (uint8_t)k;
    punto.loop[k].len = (uint8_t)len; punto.loop[k].div = (uint8_t)div;
    request(PTQ_REC);
    if (punto.loop[k].state == PT_WAIT) punto.wait = punto.lcm - punto.at;   /* (at the Punto, for these tests' times; test_soon: as it is) */
}
static void key(uint32_t n, double at, double to) { track_t *t = &trk[song.sel]; until(at); input_on(t, n, 100); until(to); input_off(t, n); }
static uint32_t ticks_of(uint32_t k) { return punto_pos(&trk[k]) / PT_TICK; }
static int together(void)                        /* every loop at the common clock modulo its length */
{
    int ok = 1;
    for (uint32_t k = 0; k < NLOOP; k++)
        if (punto.loop[k].state >= PT_REC)
            ok &= punto_pos(&trk[k]) == punto.at % punto_ticks(&trk[k]) * PT_TICK + punto.frac;
    return ok;
}
static int test_loops(void)
{
    int bad = 0, ok = 1;
    riff(120, 7, 1, 0, 1);                       /* note 60 on the one of 7/8 */
    until(9); loop_rec(1, 5, 1);
    int waits = punto.loop[1].state == PT_WAIT && song.playing;
    until(13.9); waits &= punto.loop[1].state == PT_WAIT;
    until(14.05);
    bad += check("REC on a second loop waits for the first one's start", waits && punto.loop[1].state == PT_REC && ticks_of(1) == 0);
    key(80, 14.1, 14.4); key(84, 17, 17.3); until(19.05);
    bad += check(".. records its own length and closes", punto.loop[1].state == PT_PLAY && punto.loop[0].state == PT_PLAY &&
                 trk[1].p[P_SLEN] == 5 && trk[0].p[P_SLEN] == 7 && punto.lcm == 70);
    heard_n = 0; until(48.95);
    uint32_t a = 0, b = 0, c = 0;
    for (uint32_t h = 0; h < heard_n; h++) {
        double x = heard_at[h] - 14;
        if (heard_note[h] == 60) a += near(x - 7 * (int)((x + 0.5) / 7), 0.02);
        if (heard_note[h] == 80) b += near(x - 5 * (int)(x / 5), 0.1);
        if (heard_note[h] == 84) c += near(x - 5 * (int)(x / 5), 3);
    }
    bad += check("7/8 and 5/8 each go round on their own", a == 4 && b == 6 && c == 6 && heard_n == 16);
    ok = punto_pos(&trk[0]) / punto_unit(&trk[0]) == 6 && punto_pos(&trk[1]) / punto_unit(&trk[1]) == 4;
    until(49.05);
    bad += check("they meet after 35 eighths: the Punto", ok && punto.at == 0 && !trk[0].seq_idx && !trk[1].seq_idx);

    until(60); loop_rec(2, 6, 2);                /* the third in sixteenths */
    until(83.9); waits = punto.loop[2].state == PT_WAIT;
    until(84.05); key(90, 85, 85.2); until(90);
    bad += check("a third loop waits for both, in sixteenths", waits && punto.loop[2].state == PT_PLAY && punto.lcm == 210 && together());
    until(84 + 105 + 0.05);
    bad += check("7/8, 5/8, 6/16 meet every 105 eighths", punto.at == 0 && !trk[0].seq_idx && !trk[1].seq_idx && !trk[2].seq_idx);

    until(200); punto.loop[1].len = 4; block(); block();
    ok = together() && punto.lcm == 168;
    until(230); punto.loop[0].len = 9; block(); block();
    bad += check("lengths changed while playing: the loops still meet", ok && together() && punto.lcm == 72);
    until(240); song.sel = 1; request(PTQ_CLEAR); block();
    bad += check("one loop cleared: the others go on", song.playing && punto.loop[1].state == PT_EMPTY && punto.lcm == 18 && together());
    request(PTQ_REC); request(PTQ_PLAY); block();
    bad += check("any button while waiting: never mind, still playing", song.playing && punto.loop[1].state == PT_EMPTY);
    request(PTQ_PLAY); block(); now8 = 0; request(PTQ_PLAY); until(1.1);
    bad += check("stop and start: all from their zero", song.playing && together() && punto.at == 2);
    request(PTQ_PLAY); block(); request(PTQ_REC);
    waits = punto.loop[1].state == PT_COUNT && !song.playing;
    while (!song.playing) block();
    block();
    bad += check("REC on an empty loop from stopped: count-in, then all together", waits && punto.loop[1].state == PT_REC && together());
    for (uint32_t k = NLOOP; k--;) { song.sel = (uint8_t)k; request(PTQ_CLEAR); }
    block();
    bad += check("the last loop cleared: stopped", !song.playing && !punto.lcm);

    riff(120, 3, 1, 0, 1); until(4); loop_rec(1, 4, 1);
    until(5.97); input_on(&trk[1], 80, 100); until(6.5); input_off(&trk[1], 80); until(10.05);
    uint32_t n = 0, zero_ok = 0;
    for (uint32_t i = 0; i < RECORD_MAX; i++) if (recording_active(&trk[1], i)) { n++; zero_ok = punto_note_pos(&trk[1], i) < 500; }
    bad += check("the second loop's first note a hair early: on its zero", n == 1 && zero_ok);

    riff(120, 63, 2, 0, 1); loop_rec(1, 64, 0); request(PTQ_PLAY); request(PTQ_PLAY); block(); request(PTQ_REC);
    while (!song.playing) block();
    block(); request(PTQ_REC); block(); request(PTQ_PLAY); block();
    song.sel = 2; punto.loop[2].len = 61; punto.loop[2].div = 0; request(PTQ_REC);
    while (!song.playing) block();
    block();
    bad += check("the largest meeting fits", punto.lcm == 63u * 256u * 61u);
    return bad;
}
/* Klek's hits, a sixteenth each: k kick, s snare, h hat alone, X the Punto, o open hat, - nothing */
static void drums(char *b, uint32_t n)
{
    uint32_t last = punto.at;
    for (uint32_t i = 0; i < n; i++) {
        while (punto.at == last) block();
        last = punto.at;
        b[i] = '-';
        for (uint32_t j = 0; j < klek_n; j++) {
            uint32_t h = klek_on[j];
            if (h == KK_CRASH) b[i] = 'X';
            else if (h == KK_OPEN) b[i] = 'o';
            else if (b[i] == 'X' || b[i] == 'o') ;
            else if (h == KK_KICK) b[i] = 'k';
            else if (h == KK_SNARE) b[i] = 's';
            else if (b[i] == '-') b[i] = 'h';
        }
    }
    b[n] = 0;
}
static int drums_are(const char *want)
{
    char got[200];
    while (punto.at != punto.lcm - 1u) block();
    drums(got, (uint32_t)strlen(want));
    if (strcmp(got, want)) printf("  got  %s\n  want %s\n", got, want);
    return !strcmp(got, want);
}
static void drum_setup(void)
{
    trk[KLEK].eng_req = trk[KLEK].engine = ENGI_DRUM;
    trk[KLEK].p[P_LEVEL] = 100;
}
static int metre(uint32_t len, uint32_t div, const char *want) { riff(120, len, div, 0, 1); return drums_are(want); }
static int klek_audio(void)                      /* peak of the mix over a while: is anything heard? */
{
    int32_t o[2 * CTL], pk = 0;
    for (uint32_t i = 0; i < FS / 4 / CTL; i++) { mix_block(o, CTL); for (uint32_t j = 0; j < 2 * CTL; j++) if (o[j] > pk) pk = o[j]; }
    return pk;
}
static int test_klek(void)
{
    int bad = 0;
    drum_setup();
    bad += check("Klek counts 7/8 as 2+2+3", metre(7, 1, "k-h-k-h-s-h-h-"));
    bad += check("5/8, 9/8, 6/8, 8/8", metre(5, 1, "k-h-s-h-h-") && metre(9, 1, "k-h-s-h-k-h-s-h-h-") &&
                 metre(6, 1, "k-h-h-s-h-h-") && metre(8, 1, "k-h-s-h-k-h-s-h-"));
    bad += check("4/4, 3/4, 7/16, 16/16", metre(4, 0, "k-h-s-h-k-h-s-h-") && metre(3, 0, "k-h-k-h-s-h-") &&
                 metre(7, 2, "k-h-s-h") && metre(16, 2, "k-h-s-h-k-h-s-h-"));
    fresh(120, 7, 1); zero(); until(6.9);
    bad += check("he waits for the first take to close", !klek_n && !punto.klek && punto_click());
    until(7.3);
    bad += check(".. then he is heard, and the click is not", punto.klek && !punto_click() && klek_audio() > 500);
    loop_rec(1, 5, 1); until(14.1); until(19.1);
    bad += check("two loops: he plays into the Punto and marks it", punto.lcm == 70 &&
                 drums_are("X-h-k-h-s-h-h-k-h-k-h-s-h-h-k-h-k-h-s-h-h-k-h-k-h-s-h-h-k-h-k-h-s-ssso" "X-h-"));
    trk[KLEK].p[P_LEVEL] = 0; block();
    char b[20]; drums(b, 14);
    bad += check("volume 0: he does not play", !strcmp(b, "--------------"));
    trk[KLEK].p[P_LEVEL] = 100;
    return bad;
}
/* his groups in sixteenths, as text */
static int groups(uint32_t n, uint32_t div, uint32_t turn, const char *want)
{
    uint8_t g[KG_MAX]; char b[400] = "", *p = b;
    uint32_t m = klek_groups(n, div, turn, g);
    for (uint32_t i = 0; i < m; i++) p += sprintf(p, "%s%u", i ? "+" : "", g[i]);
    if (strcmp(b, want)) printf("  %u of %u, turn %u: got %s, want %s\n", n, div, turn, b, want);
    return !strcmp(b, want);
}
static int test_storto(void)
{
    int bad = 0, whole = 1, moves = 1, ok_turns = 1;
    bad += check("STORTO: 7/8 is 2+2+3, 3+2+2, 2+3+2 and round", groups(7, 1, 0, "4+4+6") && groups(7, 1, 1, "6+4+4") && groups(7, 1, 2, "4+6+4") && groups(7, 1, 3, "4+4+6"));
    bad += check(".. alike ones are made uneven: 8/8, 4/4, 6/8, 3/4, 16/16", groups(8, 1, 1, "6+6+4") && groups(8, 1, 2, "4+6+6") && groups(4, 0, 1, "6+6+4") &&
                 groups(6, 1, 1, "8+4") && groups(3, 0, 1, "8+4") && groups(16, 2, 1, "3+3+3+3+4") && groups(16, 2, 2, "4+3+3+3+3"));
    for (uint32_t div = 0; div < 3; div++) for (uint32_t n = 1; n <= NSTEP; n++) for (uint32_t turn = 0; turn < 260; turn++) {
        uint8_t g[KG_MAX], h[KG_MAX]; uint32_t m = klek_groups(n, div, turn, g), k = klek_groups(n, div, turn + 1u, h), sum = 0;
        for (uint32_t i = 0; i < m; i++) { sum += g[i]; whole &= g[i] > 0; }
        whole &= m && m <= KG_MAX && sum == n * (4u >> div);
        if (turn && n * (4u >> div) > (div == 2 ? 2u : 4u)) moves &= m == k && memcmp(g, h, m) != 0;
    }
    bad += check(".. any length: the same length, and other accents at every turn", whole && moves);
    ok_turns &= klek_turns(7, 1) == 2 && klek_turns(8, 1) == 3 && klek_turns(4, 0) == 3 && klek_turns(6, 1) == 2 && klek_turns(5, 1) == 1 && !klek_turns(2, 1) && !klek_turns(1, 0);
    for (uint32_t div = 0; div < 3; div++) for (uint32_t n = 1; n <= NSTEP; n++) {     /* every way another one, none left out */
        uint32_t w = klek_turns(n, div);
        uint8_t g[2][KG_MAX];
        for (uint32_t a = 0; a <= w; a++) for (uint32_t b = 0; b < a; b++) {
            uint32_t m = klek_groups(n, div, a, g[0]), k = klek_groups(n, div, b, g[1]);
            ok_turns &= m != k || memcmp(g[0], g[1], m) != 0;
        }
    }
    bad += check(".. how many ways there are, each unlike the others", ok_turns);
    drum_setup(); punto.klekiness = 50;
    riff(120, 7, 1, 0, 1); punto.storto = 1; int waits = !punto.turn;
    bad += check("one tap: from the next bar, and it stays so", waits && drums_are("k-h-h-k-h-s-h-" "k-h-h-k-h-s-h-" "k-h-h-k-h-s-h-") && notes_kept() == 1 && punto.lcm == 14);
    punto.storto = 2;
    bad += check("another: another way", drums_are("k-h-k-h-h-s-h-" "k-h-k-h-h-s-h-"));
    until(now8 + 3); punto.storto = 0; waits = punto.turn == 2;
    bad += check("then as he was", waits && drums_are("k-h-k-h-s-h-h-") && !punto.turn);
    punto.storto = 1; loop_rec(1, 5, 1); while (punto.loop[1].state != PT_PLAY) block();
    while (punto.at != 20) block();
    punto.storto = 2; while (punto.at != 27) block(); waits = punto.turn == 1; while (punto.at != 29) block();
    bad += check("two loops: at his bar, not only at the Punto; they stay together", waits && punto.turn == 2 && together() && punto.lcm == 70);
    punto.loop[0].len = 5; while (punto.at) block(); block();
    bad += check("a shorter bar with fewer ways: the last of them", punto.turn == 1);
    song.sel = 0; request(PTQ_CLEAR_ALL); block();
    bad += check("everything cleared: straight again", !punto.storto && !punto.turn);
    return bad;
}
static uint32_t heard_of_(uint32_t n) { uint32_t c = 0; for (uint32_t h = 0; h < heard_n; h++) c += heard_note[h] == n; return c; }
static uint32_t drifted(uint32_t k)              /* loop k's notes that are not as recorded */
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < RECORD_MAX; i++) n += recording[i].vel && recorded_owner(&recording[i]) / NPAT == k && punto_drift[i] != 0;
    return n;
}
static int as_played(double from, double to)     /* the first loop's notes heard there are what punto_drift says, each in its place */
{
    uint32_t want = 0, got = 0, all = 0;
    for (uint32_t i = 0; i < RECORD_MAX; i++) if (recording[i].vel && recorded_owner(&recording[i]) / NPAT == 0 && punto_drift[i] != PD_SILENT) {
        want++;
        for (uint32_t h = 0; h < heard_n; h++)
            got += heard_at[h] >= from && heard_at[h] < to && near(heard_at[h], from + 0.05 + (double)punto_note_pos(&trk[0], i) / punto_unit(&trk[0])) &&
                   heard_note[h] == (punto_drift[i] ? punto_drift[i] & 127u : recorded_note(&recording[i]));
    }
    for (uint32_t h = 0; h < heard_n; h++) all += heard_at[h] >= from && heard_at[h] < to;
    if (want != got || all != want) printf("  %.0f..%.0f: want %u, got %u of %u\n", from, to, want, got, all);
    return want == got && all == want;
}
static int test_mantra(void)
{
    static recorded_note_t kept[RECORD_MAX];
    int bad = 0, ok = 1, played = 1, kinds = 0;
    riff(120, 8, 1, 0, 8); memcpy(kept, recording, sizeof kept);
    for (uint32_t r = 2; r < 6; r++) { until(r * 8 - 0.05); ok &= !drifted(0) && !punto.drift; }
    bad += check("MANTRA off: the riff is always the same", ok && riff_heard(8, 8, 2, 7));
    punto.mantra = 1; ok = 1;
    uint32_t back = 0, last = 0, top = 0, grows = 1, r;
    for (r = 7; r < 7 + 40; r++) {
        heard_n = 0; until(r * 8 + 7.95);
        uint32_t d = drifted(0);
        played &= as_played(r * 8 - 0.05, r * 8 + 7.95);
        if (!d) { ok &= r == 7 + 7 + 8 * back; back++; }
        else grows &= d >= last && d <= last + 2 && (d > last || d >= 3);
        if (d > top) top = d;
        last = d;
        for (uint32_t i = 0; i < RECORD_MAX; i++) if (recording[i].vel && punto_drift[i])
            kinds |= punto_drift[i] == PD_SILENT ? 1 : (punto_drift[i] & 127u) % 12u == recorded_note(&recording[i]) % 12u ? 2 : 4;
    }
    bad += check("on: one more change a round, up to half of the notes", grows && top == 4);
    bad += check(".. one loop: as recorded again every eight rounds", ok && back == 5);
    bad += check(".. silent, an octave away, in another's place; heard so, and in time", kinds == 7 && played);
    bad += check(".. the recorded notes are not touched", !memcmp(kept, recording, sizeof kept));
    while (drifted(0) < 3) block();
    punto.mantra = 0; r = (uint32_t)(now8 / 8) + 1; until(r * 8 - 0.1); ok = drifted(0) >= 3; until(r * 8 + 0.1);
    bad += check("off again: as recorded from its next start", ok && !drifted(0) && !punto.drift);
    punto.mantra = 1; while (drifted(0) < 3) block();
    request(PTQ_PLAY); for (uint32_t i = 0; i < 50; i++) block(); request(PTQ_PLAY); for (uint32_t i = 0; i < 4; i++) block();
    bad += check("stop and start: from the riff as it is", song.playing && !drifted(0) && !punto.drift);
    while (drifted(0) < 3) block();
    song.sel = 0; request(PTQ_REC); while (drifted(0)) block();
    ok = punto.at % 16u == 0 || punto.at % 16u == 15u; uint32_t p = punto.lcm * 3u; while (p--) { uint32_t a = punto.at; while (punto.at == a) block(); ok &= !drifted(0); }
    request(PTQ_REC); while (!drifted(0)) block();
    bad += check("adding notes: on the riff as it is; then it drifts again", ok);

    punto.mantra = 0; request(PTQ_CLEAR_ALL); block();
    riff(120, 7, 1, 0, 7); loop_rec(1, 5, 1); while (punto.loop[1].state != PT_REC) block();
    input_on(&trk[1], 80, 100); for (uint32_t i = 0; i < 200; i++) block(); input_off(&trk[1], 80);
    for (uint32_t i = 0; i < 200; i++) block();
    input_on(&trk[1], 82, 100); for (uint32_t i = 0; i < 200; i++) block(); input_off(&trk[1], 82);
    while (punto.loop[1].state != PT_PLAY) block();
    song.sel = 0; punto.mantra = 1; while (punto.at) block(); while (!punto.at) block();
    int together_home = 1, far = 1, never = 1;
    for (uint32_t c = 0; c < 6; c++) {
        together_home &= !drifted(0) && !drifted(1);
        while (punto.at < 69) { block(); never &= punto.at < 15 || drifted(0); }
        far &= drifted(0) == 3 && drifted(1) == 1;
        while (punto.at) block();
        while (!punto.at) block();
    }
    bad += check("7/8 and 5/8: they drift apart from it, and are both back at every Punto", together_home && far && never && together());
    uint32_t every[4];
    static const uint8_t LEN[4][2] = {{8, 8}, {4, 8}, {4, 6}, {4, 3}};
    for (uint32_t i = 0; i < 4; i++) { trk[0].p[P_SLEN] = LEN[i][0]; trk[1].p[P_SLEN] = LEN[i][1]; punto_lcm(); every[i] = mantra_every(); }
    bad += check(".. where the Punto comes too soon, at a later one", every[0] == 8 && every[1] == 4 && every[2] == 3 && every[3] == 1);
    punto.mantra = 0; request(PTQ_CLEAR_ALL); block();

    /* notes as long as the loop, that begin again as something else while they sound */
    fresh(240, 4, 2); zero(); until(0.02); on(60); on(64); until(0.6); on(67); until(1.5); on(72); until(4.1); off(60); off(64); off(67); off(72);
    punto.mantra = 1; until(1200);
    ok = drifted(0) > 0 || punto.rounds <= 1; request(PTQ_PLAY); for (uint32_t i = 0; i < 2000; i++) block();
    uint32_t left = 0;
    for (uint32_t i = 0; i < 128; i++) left += recording_refs[0][i] + ((live_held[0][i >> 5] >> (i & 31u)) & 1u);
    for (uint32_t i = 0; i < NVOICE; i++) left += trk[0].v[i].active && trk[0].v[i].gate;
    bad += check("long notes over 300 rounds: none is left hanging", ok && !left && !song.playing);
    request(PTQ_CLEAR); fresh(240, 4, 2); zero(); note(60, 0.02, 0.5); until(4.1); punto.mantra = 1; heard_n = 0; until(100);
    for (uint32_t h = ok = 0; h < heard_n; h++) ok |= heard_note[h] == 60 ? 1 : heard_note[h] == 48 || heard_note[h] == 72 ? 2 : 4;
    bad += check("a loop of one note: an octave away, never gone", ok == 3 && heard_n == 23);
    punto.mantra = 0; request(PTQ_CLEAR_ALL); block();
    return bad;
}
static uint32_t brute(uint32_t a, uint32_t b) { uint32_t m = a; while (m % b) m += a; return m; }
static int test_bars(void)
{
    static const uint8_t WANT[][4] = {{7, 1, 4, 28}, {8, 1, 1, 56}, {3, 0, 2, 84}, {5, 1, 4, 140}, {7, 2, 8, 28}};   /* beats, div, bars, eighths to the Punto */
    int bad = 0, ok = 1;
    song.sel = 0; punto.loop[0].bars = 4; fresh(120, 7, 1); zero(); note(60, 0.02, 0.4); note(62, 21.02, 21.4); until(27.9);
    ok = punto.loop[0].state == PT_REC; until(28.1);
    bad += check("7/8 x4: the take closes after four bars, and goes round so", ok && punto.loop[0].state == PT_PLAY && trk[0].p[P_SLEN] == 28 && punto.lcm == 56 && punto_lead() == 0);
    heard_n = 0; until(83.9);
    bad += check(".. its notes each in their own bar", heard_n == 3 && heard_note[0] == 62 && near(heard_at[0], 49.02) && heard_note[1] == 60 && near(heard_at[1], 56.02) && heard_note[2] == 62 && near(heard_at[2], 77.02));
    bad += check(".. Klek counts 2+2+3 in every bar", drums_are("k-h-k-h-s-h-h-k-h-k-h-s-h-h-k-h-k-h-s-h-h-k-h-k-h-s-h-h-"));
    for (uint32_t i = ok = 1; i <= NELEM(WANT); i++) {
        const uint8_t *w = WANT[i - 1];
        punto.loop[1].len = w[0]; punto.loop[1].div = w[1];
        ok &= punto_fit(1) == w[2] && punto_meet(punto_others(1), w[0] * w[2] * (4u >> w[1])) == 2u * w[3];
    }
    bad += check("the others' bars follow: 7/8 4, 4/4 1, 3/4 2, 5/8 4, 7/16 8", ok);
    ok = !punto_alone(1) && punto_alone(0);
    loop_rec(1, 5, 1); block(); ok &= !punto_alone(0); while (punto.loop[1].state != PT_PLAY) block();
    bad += check("5/8 recorded with it: four bars, the Punto at 140 eighths, the first loop's bars locked", ok && trk[1].p[P_SLEN] == 20 && punto.loop[1].bars == 4 && punto.lcm == 280 && together());
    punto.loop[1].len = 8; block(); block();
    bad += check(".. its beats changed: other bars, still together", trk[1].p[P_SLEN] == 8 && punto.loop[1].bars == 1 && punto.lcm == 112 && together());
    song.sel = 1; request(PTQ_CLEAR); block();
    bad += check(".. cleared: the first loop's bars can be chosen again, and it goes on", punto_alone(0) && song.playing && punto.loop[1].bars == 1 && punto.lcm == 56);
    punto.loop[0].bars = 2; block(); block(); ok = trk[0].p[P_SLEN] == 14 && punto.lcm == 28; punto.loop[0].bars = 4; block(); block();
    heard_n = 0; while (punto.at) block(); while (!punto.at) block(); while (punto.at) block(); block();
    bad += check(".. fewer bars and more again: nothing is lost", ok && trk[0].p[P_SLEN] == 28 && heard_of_(62) >= 1 && heard_of_(60) >= 1 && together());
    loop_rec(1, 3, 0); while (punto.loop[1].state != PT_PLAY) block();
    song.sel = 0; request(PTQ_CLEAR); block();
    bad += check("the first loop cleared: the one that is left can choose", punto_lead() == 1 && punto_alone(1) && punto.loop[1].bars == 2 && punto.lcm == 24);
    request(PTQ_CLEAR_ALL); block();

    /* every pair of bars: no more than 64 beats, no longer than the first loop, and the Punto as near as one bar would have it */
    ok = 1;
    for (uint32_t d0 = 0; d0 < 3; d0++) for (uint32_t n0 = 1; n0 <= 64; n0 += 1 + n0 / 9) for (uint32_t b0 = 1; b0 <= 8; b0 *= 2) {
        if (n0 * b0 > 64) continue;
        punto.loop[0].len = (uint8_t)n0; punto.loop[0].div = (uint8_t)d0; punto.loop[0].bars = (uint8_t)b0; punto_wipe(0); punto.loop[0].state = PT_PLAY; punto_lcm();
        uint32_t t0 = n0 * b0 * (4u >> d0);
        ok &= punto.lcm == t0;
        for (uint32_t d1 = 0; d1 < 3; d1++) for (uint32_t n1 = 1; n1 <= 64; n1++) {
            uint32_t one = n1 * (4u >> d1), b, more;
            punto.loop[1].len = (uint8_t)n1; punto.loop[1].div = (uint8_t)d1;
            b = punto_fit(1); more = 2 * b;
            ok &= (b == 1 || (n1 * b <= 64 && one * b <= t0)) && brute(t0, one * b) == brute(t0, one);
            for (; more <= 8; more *= 2) ok &= n1 * more > 64 || one * more > t0 || brute(t0, one * more) != brute(t0, one);
        }
    }
    bad += check("any two lengths: the most bars that fit and leave the Punto where one would put it", ok);
    for (uint32_t k = 0; k < NLOOP; k++) punto.loop[k].bars = 1;
    request(PTQ_CLEAR_ALL); block(); song.sel = 0;
    return bad;
}
/* what was heard from beat t0 on is these riffs one after the other: note n0 + k on beat k of len, times rounds */
static int parts_heard(double t0, const uint32_t (*q)[3], uint32_t n)
{
    double t = t0; uint32_t h = 0, bad = 0;
    while (h < heard_n && heard_at[h] < t0 - 0.05) h++;
    for (uint32_t i = 0; i < n; i++) for (uint32_t r = 0; r < q[i][2]; r++, t += q[i][1]) for (uint32_t k = 0; k < q[i][1]; k++, h++)
        if (h >= heard_n || heard_note[h] != q[i][0] + k || !near(heard_at[h], t + k + 0.02)) { if (!bad++) printf("  part %u round %u beat %u: note %u at %.2f, expected %u at %.2f\n", i, r, k, h < heard_n ? heard_note[h] : 0, h < heard_n ? heard_at[h] : 0, q[i][0] + k, t + k + 0.02); }
    return !bad;
}
static uint32_t alive(void) { uint32_t n = 0; for (uint32_t i = 0; i < RECORD_MAX; i++) n += recording[i].vel != 0; return n; }
static int test_song(void)
{
    int bad = 0, ok;
    punto_song_reset();
    riff(120, 7, 1, 0, 7);
    ok = !punto_song_add(1, 2) && psong.n == 2 && psong.cur == 0 && alive() == 14 && punto_song_lcm(1) == 14;
    psong.next = 1; until(13.5); ok &= psong.cur == 0; until(14.5);
    ok &= psong.cur == 1 && psong.next == PB_NONE && trk[0].pattern == 1 && punto.loop[0].state == PT_PLAY;
    bad += check("SONG: a copy launched begins at the next Punto, and not a note is late, lost or twice", ok && riff_heard(7, 7, 1, 6));
    until(43); psong.next = 0; until(48); psong.next = PB_NONE; until(50); ok = psong.cur == 1; psong.next = 1; until(57); ok &= psong.cur == 1 && song.playing;
    request(PTQ_PLAY); for (uint32_t i = 0; i < 50; i++) block();
    psong.next = 0; block(); ok &= psong.next == PB_NONE && psong.cur == 1;
    bad += check(".. taken back it does not; nor once stopped", ok);
    punto.klekiness = 80; psong.b[1].klek = 33; ok = !punto_song_add(1, 1) && psong.b[2].klek == 33 && punto.klekiness == 80; psong.n = 2; punto_song_fill(PB_BLANK, 2); psong.b[1].klek = 50;
    bad += check("a copy has its block's Klekiness, not the one heard", ok);
    ok = !punto_song_add(0, 1) && psong.b[2].klek == 50 && punto_song_open(2) && punto.klekiness == 50 && psong.cur == 2 && punto.loop[0].state == PT_EMPTY && !punto.lcm && !notes_kept() && punto_scale(0) == PUNTO_SCALE_NEW;
    punto_scale_set(0, 6); punto.loop[0].len = 5; song.sel = 0; now8 = counted = 0; request(PTQ_REC); ok &= !punto_song_open(0); zero();
    ok &= !punto_song_open(0);
    for (uint32_t k = 0; k < 5; k++) note(70 + k, k + 0.02, k + 0.5);
    until(5.1); ok &= punto.loop[0].state == PT_PLAY && punto.lcm == 10 && punto_song_lcm(0) == 14;
    bad += check("an empty one opens at once when stopped, not during a take, and is recorded as always", ok);
    /* A twice, C three times, B is passed over; round and round */
    psong.b[0].punti = 2; psong.b[1].off = 1; psong.b[2].punti = 3; psong.on = 1; psong.next = 0; heard_n = 0;
    while (psong.cur != 0) block();
    static const uint32_t Q[][3] = {{60, 7, 2}, {70, 5, 3}, {60, 7, 2}, {70, 5, 3}, {60, 7, 1}};
    double t0 = now8 - 0.01; ok = punto_scale(0) != 6; until(t0 + 15); ok &= psong.cur == 2 && punto_scale(0) == 6; until(t0 + 64.8);
    bad += check("SONG on: each block its Punti, the inactive passed over, then from the first again, in time", ok && psong.cur == 0 && parts_heard(t0, Q, 5));
    until(t0 + 66); song.sel = 0; request(PTQ_REC); ok = punto.loop[0].state == PT_DUB; until(t0 + 66 + 42); ok &= psong.cur == 0;
    request(PTQ_REC); until(t0 + 66 + 42 + 21); bad += check(".. it stays where notes are being added, then goes on", ok && psong.cur == 2);
    psong.on = 0; until(now8 + 60); bad += check(".. off again: this block, for as long as it is wanted", psong.cur == 2);
    psong.next = 1; while (psong.cur == 2) block(); bad += check("one that SONG passes over can be launched by hand", psong.cur == 1);
    /* Mantra: a block begins as it was recorded, and is so when it comes back */
    punto.mantra = 1; until(now8 + 25); ok = drifted(0) > 0; psong.next = 2; while (psong.cur == 1) block();
    for (uint32_t i = 0; i < 4; i++) block(); ok &= !punto.drift; for (uint32_t i = 0; i < RECORD_MAX; i++) ok &= !punto_drift[i];
    punto.mantra = 0; bad += check("Mantra: another block begins as it was recorded, the one left is itself again", ok);
    /* the Taglio held across a Punto; the Punto's distance; an empty one is not for SONG */
    psong.on = 1; psong.b[0].off = 1; psong.b[1].off = 1; ok = !punto_song_add(0, 1); until(now8 + 40);
    bad += check("SONG with nowhere else to go stays, never on an empty one", ok && psong.cur == 2 && song.playing);
    request(PTQ_PLAY); for (uint32_t i = 0; i < 200; i++) block();
    /* no room for the copy: nothing half done */
    uint32_t had = alive(); psong.on = 0;
    for (uint32_t i = 0; i < RECORD_MAX && alive() < 700; i++) if (!recording[i].vel) { recording[i] = recording[recording_head[recording_owner(&trk[0])]]; }
    recording_reindex(); uint32_t much = alive();
    ok = much == 700 && had < 60 && punto_song_add(1, 1) == 1 && alive() == much && psong.n == 4;
    bad += check("a copy there is no room for: refused, and nothing is left of it", ok);
    /* opened while stopped, then made longer, then a master's Continue: from its zero with the others */
    (void)punto_song_open(2); ok = psong.cur == 2; (void)punto_song_open(0); for (uint32_t i = 0; i < 9; i++) block(); punto.loop[0].len = 9; block(); ok &= !song.playing && trk[0].p[P_SLEN] == 9;
    song.playing = 1; for (uint32_t i = 0; i < 9000; i++) { block(); ok &= together(); }
    seq_stop(); for (uint32_t i = 0; i < 20; i++) block(); punto.loop[0].len = 7; block(); (void)punto_song_open(2); song.sel = 0;
    bad += check("a block opened, a loop's beats changed, a master's Continue: all together", ok);
    /* a master starts an empty block: it has no Punto to wait for, the one launched begins at a quarter */
    ok = punto_song_open(3) && !punto.lcm; seq_start(); for (uint32_t i = 0; i < 700; i++) block(); psong.next = 0; ok &= song.playing && psong.cur == 3;
    for (uint32_t i = 0; i < 4000 && psong.cur; i++) block(); ok &= psong.cur == 0 && punto.lcm == 14; for (uint32_t i = 0; i < 4000; i++) { block(); ok &= together(); }
    seq_stop(); for (uint32_t i = 0; i < 20; i++) block(); (void)punto_song_open(2); song.sel = 0;
    bad += check("from an empty one that a master's clock started: at the next quarter", ok);
    request(PTQ_CLEAR); while (psong.n < NBLOCK) ok &= !punto_song_add(0, 1); ok &= punto_song_add(0, 1) == 1;
    punto_song_reset(); ok &= psong.n == 1 && !trk[0].pattern && !alive();
    bad += check("eight at most; one again from the start", ok);
    return bad;
}
static int test_lowest(void)                     /* note 0 is a note: it ends (arp_note 0 means "none") */
{
    punto_song_reset(); riff(120, 4, 1, 0, 1); song.sel = 0; until(4.9);      /* (not while it sounds) */
    for (uint32_t i = recording_head[0]; i < RECORD_MAX; i = recording_next[i]) recording[i].note7 = 0;
    trk[0].step[0].note[0] = 0;
    recording_reindex(); uint32_t ends = 0, most = 0, now = 0, before; double t0 = now8;
    while (now8 < t0 + 24) { block(); before = now; now = 0; for (uint32_t i = 0; i < NVOICE; i++) now += trk[0].v[i].active && trk[0].v[i].gate; if (now > most) most = now; ends += before && !now; }
    int ok = most == 1 && ends == 6; request(PTQ_PLAY); for (uint32_t i = 0; i < 50; i++) block();
    return check("the lowest note there is ends like the others", ok);
}
/* the place QUANT should give, looked for one by one */
static uint32_t quant_slow(uint32_t at, uint32_t bar, uint32_t loop, uint32_t q)
{
    static const double STEP[] = {0, 1, 2, 2.0 / 3, 4.0 / 3};
    double best = 0, far = 1e18, in = at % bar;
    for (uint32_t n = 0; ; n++) {
        double g = n * STEP[q] * PT_TICK, d; if (g > bar) g = bar;
        d = g > in ? g - in : in - g;
        if (d <= far) { far = d; best = g; }
        if (g >= bar) break;
    }
    double to = at - at % bar + best;
    return to > loop - 0.6 ? 0u : (uint32_t)(to + 0.5);
}
static int test_quant(void)
{
    int bad = 0, ok = 1; track_t *t = &trk[0]; uint32_t rnd = 7, tried = 0;
    riff(120, 4, 1, 0, 4); seq_stop();
    for (uint32_t div = 0; div < 3; div++) for (uint32_t beats = 1; beats <= 16; beats++) for (uint32_t bars = 1; bars <= 4; bars *= 2) {
        int16_t len = t->p[P_SLEN], was_div = t->p[P_SDIV]; uint8_t b = punto.loop[0].beats;
        t->p[P_SDIV] = (int16_t)div; t->p[P_SLEN] = (int16_t)(beats * bars); punto.loop[0].beats = (uint8_t)beats;
        uint32_t unit = punto_unit(t), loop = beats * bars * unit;
        for (uint32_t q = 1; q < PQ_N; q++) for (uint32_t i = 0; i < 200; i++, tried++) {
            punto.quant = (uint8_t)q; rnd = rnd * 1664525u + 1013904223u;
            uint32_t at = i < 4 ? loop - 1 - i : i < 8 ? i - 4 : (rnd >> 3) % loop, got = punto_quant_on(t, at, unit), want = quant_slow(at, beats * unit, loop, q), d = got > want ? got - want : want - got;
            if (d > 1 && ok) { printf("  div %u, %u x %u, grid %u: %u goes to %u, not %u\n", div, beats, bars, q, at, got, want); ok = 0; }
        }
        t->p[P_SDIV] = was_div; t->p[P_SLEN] = len; punto.loop[0].beats = b; punto.quant = 0;
    }
    bad += check("QUANT: the nearest place, the grid anew at each bar, in every metre", ok && tried > 100000);

    fresh(120, 7, 1); punto.quant = PQ_16; zero();
    note(61, 1.15, 1.6); note(62, 2.3, 2.6); note(63, 3.35, 3.6); note(64, 6.85, 6.92); heard_n = 0;
    until(13.9); ok = heard_n == 3 && near(heard_at[0], 8) && near(heard_at[1], 9.5) && near(heard_at[2], 10.5);
    bad += check(".. struck just before the end: it is the next start's, but not at once a second time", ok);
    heard_n = 0; until(20.9); ok = heard_n == 4 && heard_note[0] == 64 && near(heard_at[0], 14) && near(heard_at[1], 15) && near(heard_at[2], 16.5);
    bad += check(".. then once a pass, on the grid", ok);
    until(21.2); punto.quant = PQ_OFF; until(27.95); heard_n = 0; until(34.95);
    ok = heard_n == 4 && near(heard_at[0], 29.15) && near(heard_at[1], 30.3) && near(heard_at[2], 31.35) && near(heard_at[3], 34.85);
    bad += check(".. off again: every note where it was played", ok);

    ok = 1;
    for (uint32_t i = 0; i < 14; i++) {          /* turned in the middle of a pass, from any to any; heard from the next one on */
        uint32_t q = (i * 3u + i / 5u) % PQ_N; double z = 7 * (6 + 3 * i);
        until(z - 7 + 0.4 * i); punto.quant = (uint8_t)q; until(z - 0.1); heard_n = 0; until(z + 13.9 - (q ? 0 : 0.01));
        uint32_t want = 8, good = 0;
        for (uint32_t h = 0; h < heard_n; h++) for (uint32_t p = 0; p < 2; p++) {
            double raw[4] = {1.15, 2.3, 3.35, 6.85}, at = 0;
            uint32_t k = heard_note[h] - 61; if (k > 3) continue;
            static const double STEP[] = {0, 0.5, 1, 1.0 / 3, 2.0 / 3};
            at = raw[k]; if (q) { double b = 1e9; for (double g = 0; g < 7.01; g += STEP[q]) if (fabs(g - raw[k]) < fabs(b - raw[k])) b = g; if (fabs(7 - raw[k]) <= fabs(b - raw[k])) b = 0; at = b >= 6.99 ? 0 : b; }
            good += near(heard_at[h], z + p * 7 + at);
        }
        /* (off: the last one of the pass before is heard just before this one's start) */
        if (good != want || heard_n > want + (q == PQ_OFF)) { printf("  grid %u: %u heard, %u right\n", q, heard_n, good); ok = 0; }
    }
    bad += check(".. turned while it plays: each note once a pass, where it should be", ok);

    fresh(120, 4, 1); punto.quant = PQ_8; zero(); note(60, 2.1, 2.2); until(2.3); on(67); until(2.35); on(60); until(2.6); off(67); until(3); off(60);
    until(5); heard_n = 0; until(6.4); until(7.9);
    ok = heard_n == 2 && heard_note[0] + heard_note[1] == 127 && near(heard_at[0], 6) && near(heard_at[1], 6) && notes_kept() == 3;
    if (!ok) for (uint32_t h = 0; h < heard_n; h++) printf("  heard %u at %.3f\n", heard_note[h], heard_at[h]);
    bad += check(".. the same note twice in one place: once; the others with it are heard", ok);
    until(8.05); punto.loop[0].len = 5; until(12.9); heard_n = 0; until(17.9);
    ok = heard_n == 2 && near(heard_at[0], 15) && near(heard_at[1], 15) && trk[0].p[P_SLEN] == 5;
    if (!ok) for (uint32_t h = 0; h < heard_n; h++) printf("  heard %u at %.3f\n", heard_note[h], heard_at[h]);
    bad += check(".. a beat more: still on the grid", ok);
    fresh(120, 4, 1); punto.quant = PQ_16; zero(); note(60, 1.05, 1.2); note(62, 2.4, 2.7); until(4.5); punto.swing = 100; while (punto.at) block(); while (!punto.at) block(); while (punto.at) block();
    double from = now8; heard_n = 0; until(from + 3.9);
    ok = heard_n == 2 && near(heard_at[0], from + 1) && near(heard_at[1], from + 2.7);
    if (!ok) for (uint32_t h = 0; h < heard_n; h++) printf("  heard %u at %.3f\n", heard_note[h], heard_at[h] - from);
    bad += check(".. with SWING: what is between the beats swings", ok);
    punto.swing = 0;
    punto.quant = PQ_OFF; request(PTQ_CLEAR_ALL); block(); song.sel = 0;
    return bad;
}
static int test_swing(void)
{
    int bad = 0, ok = 1;
    static const uint8_t LEN[3][2] = {{8, 1}, {7, 1}, {7, 2}};
    riff(120, 7, 1, 0, 1); request(PTQ_REC); note(62, 9.5, 9.7); note(64, 11.02, 11.3); request(PTQ_REC);      /* one between two beats, one on a beat */
    until(14.1 + 14); punto.swing = 100; heard_n = 0; until(41.9);
    bad += check("SWING: what is between the beats comes later, what is on them does not", heard_n == 5 && near(heard_at[0], 30.7) && near(heard_at[1], 32.02) && near(heard_at[2], 35.02) && near(heard_at[3], 37.7) && near(heard_at[4], 39.02));
    until(42.1); request(PTQ_REC); while (punto.at != 7) block();
    on(65); double struck = now8; while (punto.at != 8) block(); off(65); request(PTQ_REC); double rest = now8 - struck; punto.swing = 0;   /* (the short sixteenth: 0.3) */ heard_n = 0; until(55.9);
    double one = 0, between = 0;
    for (uint32_t h = 0; h < heard_n; h++) { if (heard_note[h] == 60) one = heard_at[h]; if (heard_note[h] == 65) between = heard_at[h]; }
    ok = near(rest, 0.3) && near(between - one, 3.48);
    bad += check(".. a note played with it is recorded without: swing off, it is straight", ok);
    ok = 1;
    for (uint32_t i = 0; i < 3; i++) {           /* the loops last as long as they did, from any swing */
        punto.swing = 0; riff(120, LEN[i][0], LEN[i][1], 0, 1);
        for (uint32_t sw = 0; sw <= 100; sw += 25) {
            while (punto.at) block(); while (!punto.at) block(); while (punto.at) block();
            punto.swing = (uint8_t)sw; double from = now8;
            for (uint32_t r = 0; r < 20; r++) { while (!punto.at) block(); while (punto.at) block(); }
            double err = now8 - from - 20.0 * LEN[i][0];
            ok &= err < 0.02 && err > -0.02;
        }
    }
    bad += check(".. the loops last as long as before: 8/8, 7/8, 7/16", ok);
    punto.swing = 60; loop_rec(1, 5, 1); while (punto.loop[1].state != PT_PLAY) block();
    for (uint32_t i = ok = 1; i < 30000; i++) { block(); ok &= together(); if (i % 5000 == 0) punto.swing = (uint8_t)(i / 300); }
    bad += check(".. two loops stay together while it is turned", ok);
    punto.swing = 0; request(PTQ_CLEAR_ALL); block(); song.sel = 0;
    return bad;
}
static int test_soon(void)                      /* where a new loop begins */
{
    int bad = 0, ok = 1;
    uint32_t worst = 0;
    song.sel = 0; punto.loop[0].bars = 4; riff(120, 7, 1, 0, 1); while (punto.loop[0].state != PT_PLAY) block();
    loop_rec(1, 5, 1); while (punto.loop[1].state != PT_PLAY) block();
    for (uint32_t i = 0; i < 40; i++) {          /* a third one, asked for all over the 35 seconds */
        for (uint32_t w = punto.at + 7u; punto.at != w % 280u;) block();
        song.sel = 2; punto.loop[2].len = (uint8_t)(3 + i % 3 * 2); punto.loop[2].div = (uint8_t)(i & 1u); request(PTQ_REC);
        uint32_t left = punto.wait, n = punto_ticks(&trk[2]), was = left;
        ok &= punto.loop[2].state == PT_WAIT && left >= 16 && left < 17 + n;
        if (left > worst) worst = left;
        while (punto.loop[2].state == PT_WAIT) { block(); ok &= punto.wait == was || punto.wait + 1u == was; was = punto.wait; }
        ok &= punto.loop[2].state == PT_REC && ticks_of(2) == 0 && together() && punto.at % n == 0;
        uint32_t m = punto.lcm; ok &= m % 280u == 0 && m % n == 0;
        if (i % 13 == 0) { while (punto.loop[2].state != PT_PLAY) block(); while (punto.at) { block(); ok &= together(); } ok &= !trk[0].seq_idx && !trk[1].seq_idx && !trk[2].seq_idx; }
        request(PTQ_CLEAR); block();
        ok &= punto.lcm == 280;
    }
    bad += check("a third loop begins a count-in ahead at least, its own length more at most", ok && worst > 16);
    bad += check(".. and they all meet at the Punto", ok);
    song.sel = 2; punto.loop[2].len = 3; punto.loop[2].div = 0; request(PTQ_REC); request(PTQ_REC); block(); block();
    bad += check(".. REC again meanwhile: never mind", punto.loop[2].state == PT_EMPTY && punto.lcm == 280);
    punto.loop[0].bars = 1; request(PTQ_CLEAR_ALL); block(); song.sel = 0;
    return bad;
}
static uint32_t heard_of(uint32_t lo, uint32_t hi) { uint32_t n = 0; for (uint32_t h = 0; h < heard_n; h++) n += heard_note[h] >= lo && heard_note[h] <= hi; return n; }
static int test_taglio(void)
{
    int bad = 0;
    drum_setup();
    punto.arp_mask = 1u << 10;
    riff(120, 4, 1, 0, 4);                       /* 60..63 on 4/8 */
    loop_rec(1, 4, 1); until(8.05); key(80, 8.1, 8.4); key(81, 9.1, 11.9); until(12.05);
    loop_rec(2, 6, 1); until(16.05); key(90, 16.05, 16.3); until(22.05);
    until(33.5);                                 /* loop 2 is in its long note */
    int voices = 0, after = 0;
    for (uint32_t i = 0; i < NVOICE; i++) voices += trk[1].v[i].active;
    fm1_in.buttons = 1u << 10; heard_n = 0; block(); block(); block();
    for (uint32_t i = 0; i < NVOICE; i++) after += trk[1].v[i].active;
    bad += check("ARP held: the other loops stop at once, mid-note", voices > 0 && !after && punto.cut == 0xE);
    until(45.5);
    bad += check(".. only the first loop goes on, no Klek", heard_of(60, 63) == 12 && heard_n == 12 && !klek_n && song.playing);
    input_on(&trk[1], 70, 100); block();
    for (uint32_t i = after = 0; i < NVOICE; i++) after += trk[1].v[i].active;
    bad += check(".. and what is played by hand", after > 0);
    input_off(&trk[1], 70);
    until(45.6); fm1_in.buttons = 0; heard_n = 0; until(47.9);
    bad += check("let go: nothing comes back before the first loop's start", punto.cut == 0xE && !heard_of(80, 90));
    until(48.05); int k1 = punto.cut == 6;       /* 48: 4/8 starts */
    until(51.9); int k2 = !heard_of(80, 90);
    until(52.5); int k3 = punto.cut == 4 && heard_of(80, 80) == 1 && !heard_of(90, 90);
    bad += check("Klek at the first start, loop 2 at the next, from its first note", k1 && k2 && k3);
    double back = 0;
    while (punto.cut && now8 < 100) block();
    back = now8; until(back + 0.3);
    bad += check("loop 3 where it starts together with the first, from its first note", near(back, 64) && heard_of(90, 90) == 1 && together());
    fm1_in.buttons = 1u << 10; until(65); fm1_in.buttons = 0; until(66); int part = punto.cut != 0;
    fm1_in.buttons = 1u << 10; block();
    bad += check("again while they are coming back: all cut again", part && punto.cut == 0xE);
    song.sel = 0; request(PTQ_PLAY); block(); fm1_in.buttons = 0; block();
    bad += check("stop: nothing stays cut", !punto.cut && !song.playing);
    request(PTQ_PLAY); fm1_in.buttons = 1u << 10; block(); block();
    request(PTQ_CLEAR); block(); block();
    bad += check("the first loop cleared: the next one gives the metre, and is heard", punto_first() == 1 && !((punto.cut >> 1) & 1u) &&
                 (punto.cut >> 2) & 1u);
    fm1_in.buttons = 0; punto.arp_mask = 0;
    return bad;
}
static int test_hand(void)
{
    int bad = 0;
    drum_setup();
    riff(120, 4, 1, 0, 4); until(8.05); heard_n = 0;
    loop_rec(1, 4, 1); until(12.05); key(80, 12.1, 12.4); until(17.5);
    song.sel = 0; heard_n = 0;
    key(50, 17.7, 18.2);
    bad += check("a key on a loop that plays: it gives way at once", punto.hand == 1 && !punto.cut);
    until(19.9);
    bad += check(".. alone: the other loop and Klek go on", !heard_of(60, 63) && punto.klek);
    key(52, 19.95, 20.3); until(23.9);
    bad += check("no return while there are keys", punto.hand == 1 && !heard_of(60, 63) && heard_of(80, 80) == 1);
    until(27.9);
    bad += check(".. then from the loop's start, whole", !punto.hand && heard_of(60, 63) == 4 && heard_of(60, 60) == 1 && together());
    until(29.1); song.octave = 2; heard_n = 0; until(37.05);
    bad += check("OCT moves the keys, not the loop", heard_of(60, 63) == 8 && notes_kept() == 4);
    song.octave = 0;
    key(50, 38.5, 39.9); until(39.98); int silent = punto.hand == 1; until(40.05);
    bad += check(".. at once at its start, however short the pause; in the middle silence", silent && !punto.hand);
    until(41.05); song.sel = KLEK; key(36, 41.2, 41.4); until(41.6); int gave = punto.hand == 1 << KLEK && !klek_n;
    until(43.9); gave &= punto.hand == 1 << KLEK; until(44.05);
    bad += check("Klek too: played by hand he stops, back at the first loop's start", gave && !punto.hand && klek_n);
    song.sel = 0; request(PTQ_REC); heard_n = 0; key(70, 45.1, 45.4); until(48);
    bad += check("adding notes: the loop goes on under them", !punto.hand && heard_of(61, 63) == 3 && notes_kept() == 5);
    until(49); input_on(&trk[0], 72, 100); block(); song.sel = 1; block(); block();
    int moved = punto.loop[0].state == PT_PLAY && !rec_on(&trk[0]) && song.playing;
    until(49.6); input_off(&trk[0], 72); heard_n = 0; until(57.9);
    bad += check("SELECT while adding: that is ended, what was played kept", moved && notes_kept() == 6 && heard_of(72, 72) == 2 && heard_of(70, 70) == 2);
    key(50, 58, 58.1); request(PTQ_PLAY); block(); block();
    bad += check("stop: nobody stays silent", !punto.hand);
    song.sel = 2; request(PTQ_CLEAR_ALL); block();
    bad += check("clear all: three empty loops, stopped", !punto.lcm && !song.playing && punto_first() == NLOOP);
    /* a take goes on, pass after pass, until it is ended */
    one_pass = 0; riff(120, 4, 1, 0, 4); fresh(120, 4, 1); zero(); key(60, 0.02, 0.5); input_on(&trk[0], 64, 100); until(3.6);
    until(4.3); input_off(&trk[0], 64); int on_ = punto.loop[0].state == PT_DUB && rec_on(&trk[0]) && !punto.hand;
    key(62, 9.02, 9.3); key(65, 18.02, 18.3); until(23.5); on_ &= punto.loop[0].state == PT_DUB && notes_kept() == 4 && trk[0].p[P_SLEN] == 4 && punto.lcm == 8 && together();
    bad += check("a take goes on past its first pass: what is played in each is added, a note held across the end too", on_);
    request(PTQ_STOP); on_ = punto.loop[0].state == PT_PLAY && !song.rec && song.playing; request(PTQ_STOP); on_ &= punto.loop[0].state == PT_PLAY && !song.rec;
    until(23.9); heard_n = 0; until(27.9); on_ &= heard_of(60, 60) == 1 && heard_of(62, 62) == 1 && heard_of(64, 64) == 1 && heard_of(65, 65) == 1;
    bad += check("ended from another page: it plays on, and that never starts a take", on_);
    request(PTQ_CLEAR); request(PTQ_STOP); on_ = punto.loop[0].state == PT_EMPTY; request(PTQ_REC); request(PTQ_STOP); on_ &= punto.loop[0].state == PT_COUNT; request(PTQ_CLEAR);
    bad += check(".. nor touches the count to one", on_); one_pass = 1;
    return bad;
}
static uint32_t hits(uint32_t kk)                /* Klek's hits in 16 rounds of 7/8 */
{
    uint32_t n = 0;
    riff(120, 7, 1, 0, 1);
    punto.klekiness = (uint8_t)kk;
    while (punto.at != punto.lcm - 1u) block();
    for (uint32_t i = 0, last = punto.at; i < 16 * 14; i++) {
        while (punto.at == last) block();
        last = punto.at;
        n += klek_n;
    }
    return n;
}
static int test_klekiness(void)
{
    int bad = 0;
    drum_setup();
    uint32_t n[11], up = 1, step = 0;
    printf("punto: Klek's hits in 16 rounds of 7/8, Klekiness 0, 10 .. 100:");
    for (uint32_t i = 0; i < 11; i++) {
        n[i] = hits(i * 10);
        printf(" %u", n[i]);
        up &= !i || n[i] > n[i - 1];
        if (i && n[i] - n[i - 1] > step) step = n[i] - n[i - 1];
    }
    printf("\n");
    bad += check("more Klekiness, more Klek, at every tenth", up);
    bad += check(".. and no tenth is a leap", step * 4 < n[10] - n[0]);
    punto.klekiness = 0;
    bad += check("0: kicks alone", drums_are("k---k---------"));
    punto.klekiness = 100;
    char a[60], b[60]; int differ = 0;
    drums(a, 14);
    for (uint32_t i = 0; i < 8; i++) { drums(b, 14); differ |= strcmp(a, b) != 0; }
    bad += check("100: no two rounds need be the same", differ);
    punto.klekiness = 50;
    return bad;
}
/* the second look at everything (v0.2) */
static int test_again(void)
{
    int bad = 0;
    drum_setup();
    riff(120, 7, 1, 0, 1); punto.storto = 2; until(now8 + 8); int two = punto.turn == 2;
    punto.loop[0].len = 5; until(now8 + 11);
    bad += check("Storto: with beats that bend in fewer ways it is one of those, and stays so", two && punto.storto == punto.turn && punto.turn == 1);
    /* stopped halfway, REC on another loop, and the master goes on from there */
    riff(120, 7, 1, 0, 1); until(now8 + 3.5); request(PTQ_PLAY); for (uint32_t i = 0; i < 9; i++) block();
    int halfway = !song.playing && punto.at > 2; song.sel = 1; punto.loop[1].len = 4; punto.loop[1].div = 1; request(PTQ_REC);
    cin_left = 0; song.playing = 1; block(); block();
    int zero_ = punto.loop[1].state == PT_REC && punto_pos(&trk[1]) < PT_TICK && punto.at == 0; uint32_t blocks = 0;
    while (punto.loop[1].state == PT_REC && blocks < 9999) { block(); blocks++; }
    bad += check("a master's Continue: the take still begins at the zero and lasts all of its beats", halfway && zero_ && blocks * CTL > FS * 97 / 100 && blocks * CTL < FS * 103 / 100);
    trk[0].p[P_SDIV] = 7; trk[0].p[P_SLEN] = 3; block();
    bad += check("a length written from outside does not last", trk[0].p[P_SDIV] == 1 && trk[0].p[P_SLEN] == 7);
    song.sel = 0; request(PTQ_CLEAR_ALL);
    return bad;
}
int main(void)
{
    int bad = test_again() + test_quant() + test_count() + test_lengths() + test_edges() + test_resize() + test_dub() + test_transport() + test_loops() + test_storto() + test_mantra() + test_song() + test_lowest() + test_bars() + test_soon() + test_swing() + test_klek() + test_taglio() + test_hand() + test_klekiness();
    if (bad) printf("punto: %d FAILED\n", bad);
    return bad != 0;
}
