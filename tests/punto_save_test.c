/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: SAVE and power-on (firmware/src/punto_save.c) against the NOR flash of persistence_test.c. */
#define MELODEE_PUNTO 1
#define PERSISTENCE_NO_MAIN 1
#include "persistence_test.c"
static struct { uint8_t sound[NPART]; } pu;      /* (the one thing it needs of punto_ui.c) */
#include "../firmware/src/punto_save.c"

static int scheck(const char *what, int ok) { printf("punto save: %-78s %s\n", what, ok ? "ok" : "FAIL"); return ok ? 0 : 1; }
static void pick(uint32_t t, uint32_t n)         /* punto_ui_sound */
{
    const punto_sound_t *s = &PUNTO_SOUND[t][n];
    psnd.trim[t] = s->gain;
    engine_load_of(&trk[t], s->engine, s->preset);
    punto_dress(t, s, pu.sound[t] ? &PUNTO_SOUND[t][pu.sound[t] - 1u] : 0);
    pu.sound[t] = (uint8_t)(n + 1u);
}
static void hush(void) { for (uint32_t i = 0; i < 400; i++) { int32_t o[2 * CTL]; mix_block(o, CTL); } }
static void run_until(uint32_t at) { while (punto.at != at) { int32_t o[2 * CTL]; mix_block(o, CTL); } }
static void off_and_on(void)                     /* the power goes, and is back */
{
    static uint8_t keep[sizeof nor];
    static const __typeof__(psnd) clean = {.trim = {64, 64, 64, 64}, .v = {{100}, {100}, {100}, {100}}, .m = {4, 40, 60, 60}, .cut = {127 << 8, 127 << 8, 127 << 8, 127 << 8}};
    memcpy(keep, nor, sizeof nor);
    reset();
    memcpy(nor, keep, sizeof nor);
    memset(&proj_meta, 0, sizeof proj_meta); memset(proj_bank_slot, 0, sizeof proj_bank_slot);
    recording_reset(); memset(drum_patch, 0, sizeof drum_patch); memset(&pu, 0, sizeof pu); memcpy(&psnd, &clean, sizeof psnd);
    memset(punto_quarter, 0, sizeof punto_quarter);
    memset(&psong, 0, sizeof psong); psong.n = 1; psong.next = PB_NONE; psong.b[0].punti = 1;
    memset(&punto, 0, sizeof punto); punto.klekiness = 50;
    for (uint32_t k = 0; k < NLOOP; k++) punto.loop[k].len = 8, punto.loop[k].div = 1, punto.loop[k].bars = 1;
    song.ntrk = NPART; proj_cur = PROJ_NO_SLOT; proj_name[0] = 0;
    persist_boot();
}
/* a loop of 7/8 with a note, and one a quarter tone up, on loop 1; 5/16 with one on loop 3; sounds, effects */
static void music(void)
{
    static const uint32_t N[][3] = {{0, 48, 0}, {0, 50, 1}, {2, 72, 1}};
    song.g[G_BPM] = 97; punto.klekiness = 73; punto.mantra = 1; song.sel = 2;
    pick(0, 4); pick(1, 1); pick(2, 5); pick(KLEK, 2);
    trk[0].p[P_E1] = 81; psnd.v[2][PS_REVERB] = 66; psnd.v[1][PS_CUT] = 40; psnd.m[PM_TIME] = 2;
    trk[1].p[P_LEVEL] = 77;
    punto.loop[0].bars = 4; punto.loop[1].len = 13; punto.loop[1].div = 0;
    punto.loop[0].len = 7; punto.loop[2].len = 5; punto.loop[2].div = 2;
    for (uint32_t k = 0; k < NLOOP; k += 2) { punto_wipe(k); punto.loop[k].state = PT_PLAY; }
    punto_scale_set(0, 6); punto_scale_set(1, 0); punto_scale_set(2, 9);
    punto.lead = 2; punto.storto = 1; punto.swing = 35; punto_key = -5; punto.lights = 2; punto.quant = PQ_8T; punto.theme = 4; punto.toy = 3;
    for (uint32_t i = 0; i < 3; i++) {
        track_t *t = &trk[N[i][0]];
        punto_quarter[N[i][0]][N[i][1]] = (uint8_t)N[i][2];
        t->seq_idx = (uint16_t)(1u + i); t->seq_pos = 0;
        t->step[1u + i].time = ST_NOTE;
        recording_note(t, N[i][1], 100, 1u + i); recording_release(t, N[i][1]);
    }
    for (uint32_t k = 0; k < NLOOP; k++) trk[k].seq_idx = 0;
    punto_lcm();
}
static int same(uint32_t bpm)
{
    uint32_t n[3] = {0}, q = 0;
    for (uint32_t i = 0; i < RECORD_MAX; i++) if (recording[i].vel) {
        uint32_t k = recorded_owner(&recording[i]) / NPAT;
        if (k < 3) n[k]++;
        q += recording[i].pitch == (recorded_note(&recording[i]) != 48);
    }
    return punto_scale(0) == 6 && punto_scale(1) == 0 && trk[1].p[P_QUANT] == Q_ALL && punto_scale(2) == 9 && trk[KLEK].p[P_QUANT] == Q_OFF && n[0] == 2 && !n[1] && n[2] == 1 && q == 3 && song.g[G_BPM] == (int16_t)bpm && punto.klekiness == 73 && punto.storto == 1 && punto.mantra == 1 && song.sel == 2 &&
        pu.sound[0] == 5 && pu.sound[1] == 2 && pu.sound[2] == 6 && pu.sound[KLEK] == 3 && trk[0].eng_req == ENGI_H1 && trk[0].p[P_E1] == 81 &&
        psnd.v[2][PS_REVERB] == 66 && psnd.v[1][PS_CUT] == 40 && psnd.v[1][PS_FUZZ] == 60 && psnd.m[PM_TIME] == 2 && psnd.trim[0] == PUNTO_SOUND[0][4].gain &&
        trk[1].p[P_LEVEL] == 77 && trk[KLEK].p[P_E7] == 44 && drum_patch[KLEK].c[D9_CH][2] == -34 &&
        punto.loop[0].state == PT_PLAY && punto.loop[1].state == PT_EMPTY && punto.loop[2].state == PT_PLAY &&
        punto.loop[0].len == 7 && punto.loop[0].beats == 7 && punto.loop[0].bars == 4 && punto.loop[2].bars == 1 && punto.lead == 2 && punto.swing == 35 && punto_key == -5 && punto.lights == 2 && punto.quant == PQ_8T && punto.theme == 4 && punto.toy == 3 && trk[0].p[P_SLEN] == 28 && punto.loop[1].len == 13 && punto.loop[1].div == 0 && punto.loop[2].len == 5 && punto.loop[2].div == 2 && punto.lcm == 280;
}
int main(void)
{
    int bad = 0;
    reset(); off_and_on();
    bad += scheck("nothing saved: nothing loaded", !punto_load());
    /* a sound no longer on the list, and Casio's guitar as it was saved: the first stays, the second is ours now */
    pick(2, 9); pick(1, 0); cz_factory(PUNTO_CZ_GUITAR - 1u, cz_patch_of(1)->raw);
    int put = punto_save() == 0; off_and_on(); put &= punto_load();
    bad += scheck("a sound off the list: still there with its level; the old guitar: the new one", put && pu.sound[2] == 10 && trk[2].eng_req == ENGI_H1 &&
        trk[2].p[P_E0] == H1_STATIC && psnd.trim[2] == 110 && cz_patch_of(1)->raw[24] == (128u | 55u) && cz_patch_of(1)->raw[73] == 48u);
    reset(); off_and_on();
    /* the sounds' own knobs: where they were, and the sounds with them; an older save: as its sounds are */
    static const uint8_t OWN[3][4] = {{0, 71, 23, 64}, {83, 12, 40, 21}, {30, 48, 77, 31}};
    int16_t e[3][8]; int8_t at[3][4];
    pick(0, 2); pick(1, 0); pick(2, 7);
    for (uint32_t t = 0; t < 3; t++) for (uint32_t k = 0; k < 4; k++) punto_own_set(t, k, OWN[t][k]);
    for (uint32_t t = 0; t < 3; t++) { memcpy(e[t], &trk[t].p[P_E0], sizeof e[t]); memcpy(at[t], (void *)psnd.own[t], 4); }
    int hold = punto_save() == 0; off_and_on(); memset((void *)psnd.own, 9, sizeof psnd.own); hold &= punto_load();
    for (uint32_t t = 0; t < 3; t++) {
        hold &= !memcmp(e[t], &trk[t].p[P_E0], sizeof e[t]) && !memcmp(at[t], (void *)psnd.own[t], 4);
        for (uint32_t k = 0; k < 4; k++) hold &= punto_own(t, k) == OWN[t][k];
    }
    bad += scheck("SOUND's knobs: back where they were, on CZ-1, SID and Prophet", hold);
    for (uint32_t n = 0; n < 10; n++) for (uint32_t end = 0; end < 2; end++) {      /* every sound, at both ends: a project has 7 bits a value */
        for (uint32_t t = 0; t < 3; t++) {
            pick(t, n % punto_sounds(t));
            for (uint32_t k = 0; k < 4; k++) punto_own_set(t, k, end ? punto_own_max(t, k) : 0);
            for (uint32_t k = 0; k < 8; k++) {
                const param_desc_t *d = param_desc_of(trk[t].eng_req, P_E0 + k);
                if (trk[t].p[P_E0 + k] < d->min || trk[t].p[P_E0 + k] > d->max) { hold = 0; printf("  %s, parameter %u: %d\n", PUNTO_SOUND[t][pu.sound[t] - 1u].name, k, trk[t].p[P_E0 + k]); }
            }
        }
        hold &= punto_save() == 0;
    }
    bad += scheck(".. every sound's, at both ends, can be saved", hold);
    pick(0, 2); pick(1, 0); punto_save();
    { uint32_t i = PV_OWN_AT; punto_save_put(&i, 0); project_save_as(punto_save_slot(), PV_NAME); }
    off_and_on(); memset((void *)psnd.own, 9, sizeof psnd.own); hold = punto_load();
    bad += scheck(".. a save from before them: as the sounds are", hold && punto_own(0, 0) == 2 && punto_own(0, 1) == 20 && punto_own(1, 0) == 50 && !punto_own(1, 1) && punto_own(1, 3) == 50);
    reset(); off_and_on();
    /* somebody's Melodee project first: it stays as it is */
    trk[0].p[P_LEVEL] = 33; int other = project_save_as(0, "MIO") == 0;
    music();
    song.playing = 1; uint32_t busy = punto_save(); song.playing = 0;
    bad += scheck("while it plays it does not save", busy == 1 && punto_save_slot() == PROJ_SLOTS);
    uint32_t rc = punto_save();
    bad += scheck("SAVE: in a slot of its own", other && !rc && punto_save_slot() == 1);
    bad += scheck(".. and what is there goes on as it was", same(97));
    off_and_on(); int back = punto_load();
    bad += scheck("power-on: loops, quarter tones, sounds, kit, effects, lengths, Klekiness", back && same(97));
    seq_start(); run_until(4); int plays = song.playing && punto.klek; run_until(8);
    bad += scheck(".. and PLAY plays them", plays && punto.lcm == 280); seq_stop(); hush();
    /* the power goes in the middle of a save, at every kind of place */
    int whole = 1; uint32_t olds = 0, news = 0;
    for (int f = 0; f < 200; f += f < 8 ? 1 : 13) {
        off_and_on(); (void)punto_load();
        uint32_t was = (uint32_t)song.g[G_BPM];
        song.g[G_BPM] = (int16_t)(100 + f % 97);
        fail_after = f; (void)punto_save(); fail_after = -1;
        off_and_on(); whole &= punto_load();
        int is_new = same(100u + (uint32_t)f % 97u), is_old = same(was);
        whole &= is_new || is_old; olds += is_old && !is_new; news += is_new;
    }
    printf("punto save: cut short: %u times the one before, %u times the new one\n", olds, news);
    bad += scheck("a save cut short leaves a whole one", whole && olds);
    for (int i = 0; i < 40; i++) { song.g[G_BPM] = (int16_t)(100 + i); whole &= !punto_save(); }
    off_and_on(); whole &= punto_load() && same(139);
    bad += scheck("forty saves: always the same slot, the last one", whole && punto_save_slot() == 1);
    /* a song: A as it was, B its copy, C of its own, saved while it is on C, and again from B */
    (void)punto_song_add(1, 7); (void)punto_song_add(0, 99); psong.on = 1; psong.b[1].off = 1; psong.b[0].punti = 3; psong.b[0].klek = 0; psong.b[1].klek = 100; psong.b[2].klek = 41;
    (void)punto_song_open(2); punto_scale_set(1, 7); punto.loop[1].len = 9; punto.loop[1].bars = 2; punto.loop[1].div = 0; punto_wipe(1); punto.loop[1].state = PT_PLAY; punto.lead = 1; punto_lcm(); punto.storto = 2;
    whole = !punto_save(); off_and_on(); punto.klekiness = 3; psong.b[0].klek = psong.b[1].klek = psong.b[2].klek = 9; whole &= punto_load() && psong.b[0].klek == 0 && psong.b[1].klek == 100 && psong.b[2].klek == 41 && psong.n == 3 && psong.cur == 2 && psong.on && psong.b[0].punti == 3 && psong.b[1].punti == 7 && psong.b[2].punti == 99 && !psong.b[0].off && psong.b[1].off && !psong.b[2].off;
    whole &= punto.loop[0].state == PT_EMPTY && punto.loop[1].state == PT_PLAY && punto_scale(1) == 7 && punto.lcm == 72 && punto.storto == 2 && punto.lead == 1 && punto_song_lcm(0) == 280 && punto_song_lcm(1) == 280;
    bad += scheck("a song of three blocks: back on the one it was left on", whole);
    { uint32_t i = PV_OWN_AT - 1u; punto_save_put(&i, 0); punto_save_blocks(1, 3, 1); project_save_as(punto_save_slot(), PV_NAME); }
    uint32_t heard = punto.klekiness; off_and_on(); punto.klekiness = 7; whole = punto_load() && psong.n == 3 && punto.klekiness == heard && psong.b[0].klek == heard && psong.b[1].klek == heard && psong.b[2].klek == heard && psong.b[2].punti == 99;
    bad += scheck("a song saved by v0.5: every block has the Klekiness there was", whole);
    punto.klekiness = psong.b[0].klek = psong.b[1].klek = psong.b[2].klek = 73;
    (void)punto_song_open(1); whole = punto.lcm == 280 && punto_scale(0) == 6 && punto_scale(2) == 9 && punto.storto == 1 && punto.lead == 2 && recording_head[NPAT + 1] == RECORD_MAX && recording_head[1] < RECORD_MAX;
    whole &= !punto_save(); off_and_on(); whole &= punto_load() && psong.cur == 1 && punto_song_open(0) && punto.lcm == 280 && punto.loop[0].bars == 4;
    uint32_t each = 0; for (uint32_t i = 0; i < RECORD_MAX; i++) if (recording[i].vel) each += recorded_owner(&recording[i]) % NPAT < 2u ? 1u : 100u;
    whole &= each == 6; seq_start(); run_until(4); whole &= song.playing != 0; seq_stop(); hush();
    bad += scheck(".. each with its notes, scales, lengths and Storto", whole);
    { uint32_t i = PV_OWN_AT - 7u; punto_save_put(&i, 0); punto_song_open(1); project_save_as(punto_save_slot(), PV_NAME); }
    off_and_on(); whole = punto_load() && psong.n == 1 && psong.cur == 0 && !trk[0].pattern && punto.loop[0].state == PT_PLAY && !punto.quant; punto.quant = PQ_8T; whole &= same(139);
    bad += scheck("saved again by a version without the song: the block it had, and only that", whole);
    { uint32_t i = PV_OWN_AT - 11u; punto_save_put(&i, 0); project_save_as(punto_save_slot(), PV_NAME); }
    off_and_on(); whole = punto_load() && !punto_scale(0) && !punto_scale(2) && trk[1].p[P_QUANT] == Q_OFF && punto.loop[0].state == PT_PLAY;
    whole &= punto.quant == PQ_OFF;
    bad += scheck("a save from before the scales: its loops in semitones, as they were", whole);
    whole = 1; for (int32_t was = -12; was <= 12; was++) { punto_key = (int8_t)was; whole &= !punto_save(); off_and_on(); punto_key = 99; whole &= punto_load() && punto_key >= -5 && punto_key <= 6 && (punto_key - was) % 12 == 0 && (was < -5 || was > 6 || punto_key == was); }
    punto_key = -5; bad += scheck("KEY is one of twelve notes; an older save's, farther away, keeps its note", whole);
    /* as full as it gets: eight blocks, a note on every step until there is no room; it can still be saved, all of it */
    punto_song_reset(); for (uint32_t k = 0; k < NLOOP; k++) { punto.loop[k].len = 64; punto.loop[k].div = 2; punto.loop[k].bars = 1; punto_wipe(k); punto.loop[k].state = PT_PLAY; }
    punto_lcm(); uint32_t kept = 0, refused = 0;
    for (uint32_t b = 0; b < NBLOCK; b++) {
        if (b) { (void)punto_song_add(0, 1); (void)punto_song_open(b); for (uint32_t k = 0; k < NLOOP; k++) { punto.loop[k].len = 64; punto.loop[k].div = 2; punto.loop[k].bars = 1; punto_wipe(k); punto.loop[k].state = PT_PLAY; } punto_lcm(); }
        for (uint32_t k = 0; k < NLOOP; k++) for (uint32_t s = 0; s < 64; s++) {
            uint32_t n0 = 0, n1 = 0; for (uint32_t i = 0; i < RECORD_MAX; i++) n0 += recording[i].vel != 0;
            trk[k].seq_idx = (uint16_t)s; trk[k].seq_pos = 0; trk[k].step[s].time = ST_NOTE; if (!recording_note(&trk[k], 40 + s % 40, 100, s)) trk[k].step[s].time = ST_REST; recording_release(&trk[k], 40 + s % 40);
            for (uint32_t i = 0; i < RECORD_MAX; i++) n1 += recording[i].vel != 0;
            kept += n1 > n0; refused += n1 <= n0;
        }
    }
    printf("punto save: full: %u notes kept, %u refused; steps %u B of %u\n", kept, refused, pattern_file_cost(), pattern_room());
    whole = !punto_save(); off_and_on(); whole &= punto_load() && psong.n == NBLOCK; uint32_t after = 0; for (uint32_t i = 0; i < RECORD_MAX; i++) after += recording[i].vel != 0;
    bad += scheck("full, it is saved, and all of it comes back", whole && kept == RECORD_MAX && after == kept);
    { uint32_t i = 0; punto_save_put(&i, PV_VERSION + 1u); project_save_as(punto_save_slot(), PV_NAME); }
    off_and_on(); int newer = !punto_load(); for (uint32_t i = 0; i < RECORD_MAX; i++) newer &= !recording[i].vel || recorded_owner(&recording[i]) / NPAT >= NLOOP;
    bad += scheck("a save of another version: not loaded, and no notes left without a loop", newer);
    project_load(0);
    bad += scheck("the other project is as it was", trk[0].p[P_LEVEL] == 33);
    return bad != 0;
}
