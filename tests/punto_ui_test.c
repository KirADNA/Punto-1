/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: buttons, knobs, lights and screen (firmware/src/punto_ui.c) on ui_test.c's stubs.
 * With a directory as argument the screens are written there as PPM. */
#define MELODEE_PUNTO 1
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include "../firmware/src/punto_ui.c"

static const char *shots;
static int pcheck(const char *what, int ok) { printf("punto ui: %-80s %s\n", what, ok ? "ok" : "FAIL"); return ok ? 0 : 1; }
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
static void p_run(uint32_t ms)
{
    for (uint32_t s = 0; s < ms * (FS / 1000u); s += CTL) { int32_t o[2 * CTL]; mix_block(o, CTL); close_pass(); }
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
static int led_on(uint32_t b) { return led_get(fm1_led, panel.btn[b]) != 0; }
static uint32_t leds(int buttons)                /* how many are lit */
{
    uint32_t n = 0;
    if (buttons) for (uint32_t b = 0; b < NB; b++) n += led_on(b); else for (uint32_t k = 0; k < 27u; k++) n += led_get(fm1_led, 14u + k) != 0;
    return n;
}
static uint32_t lit(void) { uint32_t n = 0; for (uint32_t i = 0; i < 240u * 240u; i++) n += host_screen[i] != 0; return n; }
static uint32_t colored(uint16_t want) { uint32_t n = 0; for (uint32_t i = 0; i < 240u * 240u; i++) n += swap16(host_screen[i]) == want; return n; }
static int gray(void) { return !colored(0xF800); }       /* nothing red */
static int red_blinks(uint16_t want)
{
    uint32_t on = 0, off = 0;
    for (uint32_t i = 0; i < 10; i++) { p_run(60); p_frame(); if (colored(want) > 80) on++; else if (gray()) off++; }
    return on > 1 && off > 1 && on + off == 10;
}
static uint16_t at_px(uint32_t x, uint32_t y) { return swap16(host_screen[y * 240u + x]); }
static uint32_t full_dots(void)                  /* of the Punto's line */
{
    uint32_t n = 0, unit, dots = punto_ui_dots(&unit);
    for (uint32_t k = 0; k < dots; k++) n += at_px((uint32_t)punto_ui_dot_x(k, dots), 64 + (k & 1u ? 25 : 11) - 3) > PU_OFF;
    return n;
}
static uint32_t view_hash(void)                  /* EDIT's drawing, anew, at this very moment */
{
    uint32_t h = 7;
    pview.shown = 0; pview.ms = fm1_ms; punto_ui_draw();
    for (uint32_t i = 101u * 240u; i < 188u * 240u; i++) h = h * 31u + host_screen[i];
    return h;
}
static uint32_t time_line(void)                  /* what the selected track's line shows */
{
    uint32_t h = 7;
    for (uint32_t i = 32u * 240u; i < 64u * 240u; i++) h = h * 31u + host_screen[i];
    return h;
}
static void shot(const char *name)
{
    char p[300];
    if (!shots) return;
    snprintf(p, sizeof p, "%s/%s.ppm", shots, name);
    FILE *f = fopen(p, "wb");
    if (!f) return;
    fprintf(f, "P6 240 240 255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        uint8_t q[3] = {(uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
        fwrite(q, 1, 3, f);
    }
    fclose(f);
}
int main(int argc, char **argv)
{
    int bad = 0;
    shots = argc > 1 ? argv[1] : 0;
    ui_power_on();
    song.ntrk = NPART;
    screen_clear();
    p_frame(); uint32_t wall = colored(pc.ink) + colored(pc.acc); shot("0a_accensione");
    p_run(1100); p_frame(); shot("0b_accensione"); uint32_t half = colored(pc.ink) + colored(pc.acc);
    p_run(1300); p_frame(); shot("0c_nome"); uint32_t name = colored(pc.ink) + colored(pc.acc);
    int intro = wall > 50000 && half < wall * 3 / 4 && name < 6000 && name > 500 && pu.intro == 1; p_run(800); p_frame(); intro &= pu.intro == 2;
    uint32_t w0 = colored(pc.ink); pu.intro = 0; p_frame(); p_tap(B_HOME); intro &= pu.intro == 2 && colored(pc.ink) == w0;
    bad += pcheck("power-on: the dots open on the name, then the loops; a button goes there at once", intro);
    p_frame(); shot("1_vuoto");
    bad += pcheck("power-on: empty, something on the screen, grays only", punto.loop[0].state == PT_EMPTY && lit() > 200 && gray());
    p_turn(EN_K1, -4); p_turn(EN_K2, -2); p_turn(EN_K3, 1);
    bad += pcheck("HOME: KNOB 1..3 the loops' volumes", trk[0].p[P_LEVEL] == 100 && trk[1].p[P_LEVEL] == 102 && trk[2].p[P_LEVEL] == 105 &&
                  punto.loop[0].len == 8);
    for (uint32_t k = 0; k < 41u; k++) led_pos[k] = (uint8_t)((k / 4u) << 3 | (1u + k % 4u));       /* (the host's key map is empty) */
    p_tap(B_GLO); p_turn(EN_K4, -5);
    bad += pcheck("GLO: KNOB 4 the tempo", song.g[G_BPM] == 115 && trk[0].p[P_LEVEL] == 100);
    p_tap(B_GLO); p_turn(EN_K3, 1); int glo = punto.lights == PL_ON && leds(0) == 27 && leds(1) == 14; shot("1b_luci"); p_turn(EN_K3, -9); glo &= punto.lights == PL_OFF && !leds(0) && !leds(1);
    p_tap(B_ENV); fm1_in.notes = 1; p_frame(); glo &= !leds(0) && !leds(1); fm1_in.notes = 0; p_tap(B_ENV);
    p_turn(EN_K3, 1); glo &= punto.lights == PL_ACTIVE && leds(0) == 27 && leds(1) == 1 && led_on(B_GLO); p_tap(B_ENV); glo &= leds(1) == 2 && led_on(B_ENV); p_tap(B_ENV); glo &= leds(1) == 1;
    for (uint32_t c = 0; c < FM1_NCOL; c++) glo &= !fm1_led_dim[0][c] && !fm1_led_dim[1][c] && !fm1_led_dim[2][c];
    bad += pcheck("LIGHTS: OFF none, ACTIVE the keyboard and what is on, ON all; never half lit", glo);
    p_tap(B_GLO); p_tap(B_HOME); p_tap(B_GLO);
    p_turn(EN_K1, 1); shot("1a_quant"); glo &= punto_ui_page() == PU_GLO && punto.quant == PQ_16; p_turn(EN_K1, 2); shot("1a_terzine"); glo &= punto.quant == PQ_16T; p_turn(EN_K1, 9); glo &= punto.quant == PQ_8T; p_turn(EN_K1, -9); glo &= punto.quant == PQ_OFF && punto.lights == PL_ACTIVE;
    p_turn(EN_K2, 9); p_turn(EN_K3, 3); shot("1b_glo"); glo &= punto.swing > 0 && punto_key == 3;
    p_turn(EN_K3, -30); shot("1c_glo"); glo &= punto_key == -12; p_turn(EN_K3, 60); glo &= punto_key == 12;
    p_turn(EN_K2, -90); punto_key = 0; punto.lights = PL_ACTIVE; glo &= !punto.swing;
    int names = 1;
    for (uint32_t p = 0; p < 8u + H1_SYNTHS; p++) {
        int32_t w = 0, n = 0;
        for (uint32_t k = 0; k < 4u; k++) { const char *l = p < 8u ? PU_LABEL[p][k] : H1_KNOB[p - 8u][k].label; w += text_w(TY_LB, l); n += *l != 0; }
        if (n && 228 - w < (n - 1) * 7) { names = 0; printf("  page %u: %d px of names\n", p, w); }
    }
    bad += pcheck("the knobs' names: room between them on every page", names);
    bad += pcheck("GLO: KNOB 1 QUANT, KNOB 2 the swing, KNOB 3 the key", glo);
    song.g[G_BPM] = 120;
    p_tap(B_SEQ); p_turn(EN_K4, -5);
    bad += pcheck(".. and no longer SEQ's", song.g[G_BPM] == 120);
    p_turn(EN_K3, 1); p_turn(EN_K2, 2); shot("2_dieci_sedicesimi");
    bad += pcheck("KNOB 2 the beats, KNOB 3 what one lasts", punto.loop[0].len == 10 && punto.loop[0].div == 2);
    p_turn(EN_K3, -3); p_turn(EN_K3, 1); p_turn(EN_K2, -3);
    bad += pcheck(".. within their range", punto.loop[0].len == 7 && punto.loop[0].div == 1);
    p_turn(EN_K4, 2); shot("2b_battute"); int bars = punto.loop[0].bars == 4 && punto_fit(0) == 4 && punto_ui_every(0) == 7;
    p_turn(EN_K4, 5); bars &= punto.loop[0].bars == 8; p_turn(EN_K2, 5); shot("2c_massimo"); bars &= punto.loop[0].len == 8 && pu.say && !strcmp(pu.say, "MAX 64 BEATS");
    p_turn(EN_K4, -9); bars &= punto.loop[0].bars == 1; p_turn(EN_K2, 2); p_turn(EN_K4, 3); bars &= punto.loop[0].len == 10 && punto.loop[0].bars == 4;
    p_turn(EN_K4, -9); p_turn(EN_K2, -3); p_run(1600); p_frame();
    bad += pcheck("KNOB 4 the bars, 1 2 4 8, up to 64 beats in all", bars && punto.loop[0].len == 7 && punto.loop[0].bars == 1 && !pu.say);
    p_tap(B_REC); shot("3_conto");
    bad += pcheck("REC: the count-in, large", punto.loop[0].state == PT_COUNT && cin_left == 4 && gray());
    while (punto.loop[0].state == PT_COUNT) { p_run(5); p_frame(); }      /* (each moment of the count drawn) */
    bad += pcheck("then the take, with nothing played yet", punto.loop[0].state == PT_REC && song.playing);
    bad += pcheck("a red dot blinks", red_blinks(0xF800));
    uint32_t left_over = 0;
    for (uint32_t y = 0; y < 32u; y++) for (uint32_t x = 151; x < 159u; x++) left_over += at_px(x, y) != PU_BG;
    bad += pcheck("the count's dots are gone once it records", !left_over);
    for (uint32_t k = 0; k < 3; k++) p_play(k * 2, 120, 124);
    shot("4_registro");
    p_turn(EN_K2, 5); p_turn(EN_K3, 1);
    bad += pcheck("the length is fixed during the take", punto.loop[0].len == 7 && punto.loop[0].div == 1);
    p_run(1000); p_frame(); shot("5_suona");
    bad += pcheck("it closes by itself: a loop of 7/8", punto.loop[0].state == PT_PLAY && trk[0].p[P_SLEN] == 7 && song.playing);
    p_turn(EN_K3, 1); p_turn(EN_K2, 1); p_run(10);
    bad += pcheck("a closed loop: its beats can change, not what they last", trk[0].p[P_SLEN] == 8 && punto.loop[0].div == 1);
    p_turn(EN_K2, -1); p_run(10);
    p_tap(B_REC); shot("6_aggiungo");
    bad += pcheck("REC: adding notes, red again", punto.loop[0].state == PT_DUB && red_blinks(0xF800));
    fm1_in.notes = host_notes = 1u << 4; p_run(40); p_turn(EN_SELECT, 1);
    int ended = song.sel == 1 && punto.loop[0].state == PT_PLAY && song.playing;
    fm1_in.notes = 0; p_run(40); p_frame();
    for (uint32_t i = 0; i < 4; i++) ended &= !live_held[0][i] && !live_held[1][i];
    bad += pcheck("SELECT while adding ends it and moves on, no key left hanging", ended);
    p_turn(EN_SELECT, -1); p_tap(B_REC);
    p_tap(B_REC); p_tap(B_PLAY); p_frame(); shot("7_fermo");
    bad += pcheck("REC, PLAY: stopped, the loop kept", punto.loop[0].state == PT_PLAY && !song.playing && trk[0].p[P_SLEN] == 7);
    p_tap(B_PLAY); p_run(200); p_frame();
    host_sent = 0; p_run(250); p_frame();
    printf("punto ui: pixels sent for a step of the running dot: %llu of 57600\n", (unsigned long long)host_sent);
    bad += pcheck("a running dot redraws less than a tenth of the screen", host_sent < 5760u && host_sent > 0);
    p_turn(EN_SELECT, 1); p_turn(EN_K2, -3);
    bad += pcheck("SELECT: another loop, with its own length", song.sel == 1 && punto.loop[1].len == 5 && punto.loop[0].len == 7);
    p_tap(B_REC); shot("8_attendo");
    bad += pcheck("REC there: it waits for the Punto", punto.loop[1].state == PT_WAIT && gray());
    p_turn(EN_SELECT, 1);
    bad += pcheck("SELECT does nothing meanwhile", song.sel == 1);
    p_run(3400); p_frame(); p_tap(B_HOME); shot("9_due_giri");
    bad += pcheck("two loops; HOME: the volumes again", punto.loop[1].state == PT_PLAY && punto.lcm == 70);
    p_turn(EN_K4, -9);
    bad += pcheck("HOME: KNOB 4 Klek's volume", trk[KLEK].p[P_LEVEL] < 104 && punto.klek);
    p_press(B_ARP); p_run(100); p_frame(); shot("a_taglio");
    bad += pcheck("ARP held: the Taglio", punto.cut == ((1u << KLEK) | 2u) && gray());
    let_go(); p_run(5); p_frame(); shot("b_rientro");
    int coming = punto.cut != 0;
    p_run(20000); p_frame();
    bad += pcheck("let go: all back in the end", coming && !punto.cut);
    p_turn(EN_SELECT, 2); shot("c_klek");
    bad += pcheck("SELECT: Klek comes after the loops", song.sel == KLEK && gray());
    p_turn(EN_SELECT, 1); p_tap(B_SEQ); p_turn(EN_K2, 3); p_turn(EN_K3, 1); shot("d_klek_seq");
    bad += pcheck(".. the last one; SEQ's knobs do nothing on him", song.sel == KLEK && punto.loop[0].len == 7 && punto.loop[1].len == 5);
    p_press(B_REC); shot("e_klek_rec");
    char says[24]; int yellow = pu.deny && !strcmp(punto_ui_says(says), "NO REC");
    let_go(); p_run(800); p_frame();
    bad += pcheck("REC on Klek: NO REC, briefly, and nothing recorded", yellow && gray() && punto_busy() == NLOOP && punto.lcm == 70);
    p_press(B_REC); p_run(1600); p_frame(); let_go();
    bad += pcheck(".. held: no loop cleared", punto.lcm == 70);
    p_tap(B_PLAY); p_run(5); int stopped = !song.playing; p_tap(B_PLAY); p_run(5);
    bad += pcheck(".. PLAY works as ever", stopped && song.playing);
    p_tap(B_ENV); shot("e8_mantra"); int loose = punto.mantra && pu.say && !strcmp(pu.say, "MANTRA");
    p_run(1600); p_tap(B_ENV); shot("e9_senza_mantra"); loose &= !punto.mantra && pu.say && !strcmp(pu.say, "MANTRA OFF"); p_run(1600); p_frame();
    bad += pcheck("ENV: Mantra on and off", loose);
    p_tap(B_LFO); shot("ea_storto"); int bent = punto.storto == 1 && pu.say && !strcmp(pu.say, "STORTO 3+2+2");
    p_run(3000); p_frame(); shot("eb_storto_gruppi"); bent &= punto.turn == 1;
    p_tap(B_LFO); bent &= punto.storto == 2 && !strcmp(pu.say, "STORTO 2+3+2");
    p_tap(B_LFO); bent &= !punto.storto && !strcmp(pu.say, "DRITTO 2+2+3"); p_run(3000); p_frame();
    punto.loop[0].len = 15; p_run(10); p_tap(B_LFO); shot("ec_storto_lungo"); bent &= !strcmp(pu.say, "STORTO 1/6"); punto.storto = 0; punto.loop[0].len = 7; p_run(4000); p_frame();
    bad += pcheck("LFO: Storto one way, the other, and straight, Klek's groups on the screen", bent);
    p_turn(EN_ALGO, 5); shot("f_klekiness");
    int kk = punto.klekiness;
    p_turn(EN_ALGO, -100); int none = punto.klekiness; p_turn(EN_ALGO, 100);
    bad += pcheck("ALGORITHM: Klekiness, 0 to 100", kk == 55 && none == 0 && punto.klekiness == 100);
    punto.klekiness = 50; p_run(1300); p_frame();
    p_turn(EN_SELECT, -2); p_tap(B_HOME);
    fm1_in.notes = host_notes = 1u << 5; p_run(60); p_frame(); shot("g_a_mano");
    int hand = punto.hand == 2;
    fm1_in.notes = 0; p_run(8000); p_frame();
    bad += pcheck("a key: the loop gives way, and comes back", hand && !punto.hand);
    p_turn(EN_SELECT, -1);
    p_tap(B_EDIT); p_turn(EN_K1, -30); shot("g2_edit");
    bad += pcheck("EDIT: the selected track's sound", psnd.v[0][PS_CUT] < 80 && psnd.v[1][PS_CUT] == 100 && gray());
    p_run(1300); p_frame(); shot("g3_edit");
    p_tap(B_EDIT); p_turn(EN_K2, 12); p_run(1300); p_frame(); shot("g4_edit2");
    bad += pcheck("EDIT again: its effects", psnd.v[0][PS_DELAY] > 5 && song.g[G_MFX2TYPE] == FX_ECHO && !psnd.v[0][PS_RES]);
    p_turn(EN_K2, -100);
    /* PRESETS, and the page of a sound's own knobs */
    uint32_t notes0 = trk[0].p[P_SLEN], n0 = punto.loop[0].state;
    static recorded_note_t was[RECORD_MAX];
    memcpy(was, recording, sizeof was);
    p_turn(EN_PRESET, 1); shot("g8_preset");
    bad += pcheck("PRESETS: the next sound, at once, the loop goes on", pu.sound[0] == 2 && trk[0].eng_req == ENGI_FM6 && trk[0].preset == 10 && song.playing);
    p_turn(EN_PRESET, 3); p_run(1300); p_frame();
    bad += pcheck(".. LAVA; its loop is as it was", pu.sound[0] == 5 && trk[0].eng_req == ENGI_H1 && punto.loop[0].state == n0 && (uint32_t)trk[0].p[P_SLEN] == notes0 &&
                  !memcmp(was, recording, sizeof was));
    p_tap(B_HOME); p_tap(B_EDIT); shot("g9_carattere");
    int first = punto_ui_page() == PU_CHAR;
    p_turn(EN_K1, 20); shot("ga_fold");
    first &= trk[0].p[P_E1] > 50 && trk[0].p[P_E2] == 50 && psnd.v[0][PS_CUT] < 80;
    p_tap(B_EDIT); int second = punto_ui_page() == PU_EDIT; p_tap(B_EDIT); second &= punto_ui_page() == PU_EDIT2; p_tap(B_EDIT);
    bad += pcheck("EDIT with LAVA: its own knobs, the filter, the effects, and round", first && second && punto_ui_page() == PU_CHAR && gray());
    p_turn(EN_PRESET, -1); shot("gb_clavinet");
    bad += pcheck(".. a sound without: the filter at once", punto_ui_page() == PU_EDIT);
    p_turn(EN_PRESET, 100); int last = pu.sound[0] == 8; p_turn(EN_PRESET, -100);
    bad += pcheck("PRESETS stops at the ends", last && pu.sound[0] == 1 && trk[0].eng_req == ENGI_PROPHET);
    p_turn(EN_SELECT, 2); p_turn(EN_PRESET, 1); shot("gc_special"); int sp = pu.sound[2] == 2 && pu.sound[0] == 1;
    p_turn(EN_SELECT, 1); p_turn(EN_PRESET, 1); shot("gd_kit");
    bad += pcheck(".. each track its own list, Klek his kits", sp && pu.sound[KLEK] == 2 && trk[KLEK].eng_req == ENGI_DRUM && trk[KLEK].preset == 1);
    p_turn(EN_PRESET, 1); shot("gg_analogica"); int own = trk[KLEK].p[P_E7] == 44 && drum_patch[KLEK].c[D9_CH][2] < 0;
    p_turn(EN_PRESET, -2); own &= trk[KLEK].p[P_E7] == 0 && !drum_patch[KLEK].c[D9_CH][2];
    bad += pcheck("Analog: its own drums, gone with the next kit", own);
    p_turn(EN_SELECT, -2); int guitar = pu.sound[1] == 1; p_turn(EN_PRESET, 1); guitar &= psnd.v[1][PS_FUZZ] == 60; shot("gh_dirty");
    p_turn(EN_PRESET, 1); guitar &= psnd.v[1][PS_FUZZ] == 0; p_turn(EN_PRESET, -2);
    bad += pcheck("Dirty Guitar: its fuzz comes and goes with it", guitar);
    p_turn(EN_SELECT, 1); p_tap(B_HOME);
    p_turn(EN_PRESET, 4); p_tap(B_EDIT); p_run(1300); p_frame(); shot("ge_void");
    bad += pcheck("a HAUNT sound: its own names", pu.sound[2] == 6 && punto_ui_page() == PU_CHAR && !strcmp(h1_desc(&trk[2], 3)->label, "SHIVER"));
    p_turn(EN_PRESET, 100); p_run(1300); p_frame(); shot("gf_noise");
    int apart = 1;
    for (uint32_t q = 0; q < H1_SYNTHS; q++) {
        int32_t at[4], end = 0;
        const char *nm[4] = {H1_KNOB[q][0].label, H1_KNOB[q][1].label, H1_KNOB[q][2].label, H1_KNOB[q][3].label}; punto_ui_apart(nm, at);
        for (uint32_t i = 0; i < 4; i++) {
            int32_t w = text_w(TY_LB, H1_KNOB[q][i].label);
            apart &= at[i] - w / 2 >= end + 5;
            end = at[i] + w / 2;
        }
        apart &= end <= 236;
    }
    bad += pcheck(".. every synth's names fit side by side", apart);
    p_turn(EN_PRESET, -100);
    p_turn(EN_SELECT, -2); p_tap(B_HOME); p_tap(B_EDIT); p_tap(B_EDIT);
    p_press(B_FX); p_run(500); let_go();
    bad += pcheck("FX held and let go: the page before, the keys are notes", punto_ui_page() == PU_EDIT2 && !punch_panel_lock);
    p_press(B_FX); shot("g5_fx");
    fm1_in.notes = host_notes = 1u << 5; p_run(60); p_frame(); shot("g6_fx_tasto");
    int on = punch.cur >= 0 && !live_held[0][0] && !live_held[0][1] && !live_held[0][2] && !punto.hand;
    fm1_in.notes = 0; p_run(60); p_frame();
    bad += pcheck("FX held, a key: an effect, no note, no loop interrupted", on && punch.req < 0);
    int fits = 1;
    for (uint32_t q = 0; q < PUNCH_NFX; q++) fits &= text_w(&AF_SM, punto_ui_name(punch_fx_of_key(q))) + 2 <= (int)PU_KEY_H(key_black(q));
    bad += pcheck(".. every effect's name fits on its key", fits);
    let_go(); int free = !punch_panel_lock;
    p_tap(B_FX); int locked = punch_panel_lock && punto_ui_page() == PU_FX;
    p_turn(EN_K1, -1); shot("g7_fx_tempo");
    bad += pcheck("FX tapped: the keys stay effects; its knobs", free && locked && psnd.m[PM_TIME] == 3);
    p_tap(B_FX); locked = punch_panel_lock; p_tap(B_FX); p_tap(B_HOME);
    bad += pcheck(".. until the next tap, or another page", !locked && !punch_panel_lock && punto_ui_page() == PU_HOME);
    p_press(B_REC); p_run(1000); p_frame();
    int kept = punto.loop[0].state != PT_EMPTY;
    p_run(600); p_frame(); p_run(5); p_frame(); shot("h_rec_tenuto"); let_go();
    bad += pcheck("REC held 1.5 s clears the loop, 1 s does not", kept && punto.loop[0].state == PT_EMPTY && punto.loop[1].state == PT_PLAY && song.playing);
    p_tap(B_REC); p_run(5); p_tap(B_REC); p_run(5);
    p_press(B_REC); p_run(4800); p_frame(); int others = punto.loop[1].state == PT_PLAY;
    p_run(300); p_frame(); p_run(5); let_go();
    bad += pcheck("REC held 5 s clears them all", others && !punto.lcm && !song.playing);
    /* SEL and SAVE */
    p_turn(EN_SELECT, -3); p_press(B_SCL); shot("ia_sel"); int sel = punto_sel(0); let_go(); sel &= !punto_sel(0);
    int keyed = 1;                               /* the real keys, SEL down first: they sound, and higher */
    for (uint32_t t = 0; t < NLOOP; t++) for (uint32_t q = 0; q < 2; q++) {
        song.sel = (uint8_t)t; if (q) p_press(B_SCL);
        fm1_in.notes = host_notes = 1u << 5; p_run(30); p_frame();
        int32_t rise = -1; for (uint32_t v = 0; v < NVOICE; v++) if (trk[t].v[v].active && trk[t].v[v].gate && trk[t].v[v].note == last_note) rise = trk[t].v[v].pitch16 - micro_pitch(&trk[t], last_note) * 16 / 10000;
        keyed &= rise == (int32_t)q * 8;
        fm1_in.notes = 0; p_run(30); let_go(); p_run(300); p_frame();
    }
    song.sel = 0;
    bad += pcheck("SEL held, then a key: it sounds, a quarter tone higher", keyed);
    bad += pcheck("SEL held: the selected loop's quarter tone", sel);
    p_tap(B_SAVE); int none_yet = punto_save_slot() == PROJ_SLOTS && pu.page == PU_SONG; p_tap(B_HOME); p_run(1600); p_frame(); none_yet &= !pu.say;
    p_press(B_SAVE); p_run(500); p_frame(); shot("ib_salvo"); p_run(500); p_frame(); shot("ic_salvato");
    bad += pcheck("SAVE: a tap is the SONG page, held 1 s it saves", none_yet && punto_save_slot() < PROJ_SLOTS && !strcmp(pu.say, "SAVED"));
    p_run(1600); p_frame(); int once = !pu.say; let_go();
    punto.klekiness = 12; int again = punto_load();
    bad += pcheck(".. once; and it comes back", once && again && punto.klekiness == 50);
    song.playing = 1; p_press(B_SAVE); p_run(1000); p_frame(); shot("id_ferma"); int no = !strcmp(pu.say, "STOP TO SAVE"); let_go();
    song.playing = 0; p_run(1600); p_frame();
    bad += pcheck(".. not while it plays: it says so", no);
    p_tap(B_OCTUP);
    int up = *octave_control() == 1;
    fm1_in.buttons = 1u << panel.btn[B_OCTDN]; p_press(B_OCTUP); let_go();
    bad += pcheck("OCT+ the keys' octave, both: back to 0", up && *octave_control() == 0);
    /* Melodee's two service screens, without the rest of its UI */
    ui.uboot = 3; p_frame(); shot("ha_aggiornamento"); uint32_t three = lit();
    uint8_t oct = (uint8_t)*octave_control();
    ui.uboot = 0; p_frame();
    bad += pcheck("the update's countdown, and back to the loops", three > 200 && punto_ui_page() == PU_HOME && !pu.taken && lit() > 200);
    boot_work_begin("Settings", 1, 0); boot_work_end(1); p_frame(); shot("hb_servizio");
    int up_there = boot_work.state == 2u && lit() > 200;
    p_tap(B_REC); int still = boot_work.state == 2u && punto_busy() == NLOOP;
    p_press(B_OCTUP); let_go();
    bad += pcheck("a boot error: shown, only OCT+ goes on from it", up_there && still && !boot_work.state && (uint8_t)*octave_control() == oct);
    p_frame();
    punto.loop[0].len = 64; punto.loop[0].div = 2; punto.loop[0].state = PT_PLAY; song.g[G_BPM] = 240; p_frame(); shot("i_lungo");
    bad += pcheck("the longest loop fits", gray());
    /* bars: two loops, the padlock, the others' own */
    punto.req = PTQ_CLEAR_ALL; p_run(10); song.sel = 0; song.g[G_BPM] = 120;
    punto.loop[0].len = 7; punto.loop[0].div = 1; p_tap(B_SEQ); p_turn(EN_K4, 2); p_tap(B_REC); p_run(10000); p_frame(); shot("j_sette_per_4");
    int follow = punto.loop[0].state == PT_PLAY && trk[0].p[P_SLEN] == 28 && punto_ui_bars_free();
    p_turn(EN_SELECT, 1); punto.loop[1].len = 5; punto.loop[1].div = 1; p_run(1600); p_frame(); shot("k_cinque");
    follow &= !punto_ui_bars_free() && punto_fit(1) == 4 && punto_ui_every(1) == 35;
    p_turn(EN_K4, 1); shot("l_bloccate"); follow &= pu.say && !strcmp(pu.say, "BARS LOCKED") && punto_fit(1) == 4;
    punto.loop[1].len = 11; punto.loop[1].div = 2; p_run(1600); p_frame(); shot("m_undici");
    punto.loop[1].len = 5; punto.loop[1].div = 1; p_tap(B_REC); p_run(16000); p_frame(); p_turn(EN_SELECT, -1); p_run(1600); p_frame(); shot("n_due_giri");
    follow &= punto.loop[1].state == PT_PLAY && punto.lcm == 280 && !punto_ui_bars_free() && gray();
    p_turn(EN_K4, -2); follow &= punto.loop[0].bars == 4 && trk[0].p[P_SLEN] == 28; p_run(1600); p_tap(B_HOME); shot("o_home");
    {   /* the screen: the icons, the notices, the Punto's line, an empty loop chosen while the others play */
        int line = 1, seen = 0; uint32_t was = 0, sel = song.sel, was_at = punto.at;
        for (uint32_t i = 0; i < 700; i++) {
            p_run(60); p_frame();
            uint32_t n = full_dots(), unit, due = (punto_ui_dots(&unit), 1u + punto.at / unit);
            if (punto.at < was_at) was = 0;
            was_at = punto.at;
            if (at_px(200, 82) == PU_ACC) { seen = 1; line &= punto.at <= 4u; continue; }
            line &= n + 1u >= due && n <= due && n >= was; was = n;
        }
        bad += pcheck("the Punto's line: dots fill one by one, then the band", line && seen);
        uint32_t m = punto.lcm, unit; int fill = 1;
        for (uint32_t i = 12; i < 30000; i++) {
            punto.lcm = i; uint32_t d = punto_ui_dots(&unit);
            fill &= d >= 12u && d <= PU_DOTS && (unit < 4u || unit % 4u == 0) && (d - 1u) * unit < i && d * unit >= i && punto_ui_dot_x(d - 1u, d) == 182;
        }
        punto.lcm = m;
        bad += pcheck(".. 12 to 24 of them over the whole line, however far the Punto, each a sixteenth, an eighth or quarters", fill);
        int icons = at_px(60, 17) == PU_BG && at_px(43, 14) == PU_BG;
        p_tap(B_ENV); p_frame(); icons &= at_px(60, 17) > 0xF000u;
        p_press(B_SCL); p_run(60); p_frame(); icons &= punto_sel(song.sel) && at_px(43, 14) > 0xF000u; let_go(); p_run(60); p_frame(); icons &= at_px(43, 14) == PU_BG;
        p_tap(B_FX); p_frame(); p_tap(B_FX); p_tap(B_HOME); p_run(60); p_frame(); icons &= at_px(60, 17) > 0xF000u;
        p_tap(B_ENV); p_run(1600); p_frame();
        bad += pcheck("the icons: on with what they stand for, back after FX", icons);
        uint32_t before = time_line(); int still = 1;
        p_tap(B_ENV); p_frame(); still &= time_line() == before; p_tap(B_ENV); p_frame(); still &= time_line() == before;
        p_tap(B_LFO); p_frame(); shot("o1_storto"); still &= time_line() == before; p_tap(B_LFO); p_tap(B_LFO); p_frame(); still &= time_line() == before;
        p_turn(EN_ALGO, 1); p_frame(); shot("o2_klekiness"); still &= time_line() == before; p_turn(EN_ALGO, -1);
        p_press(B_ARP); p_run(60); p_frame(); p_run(1600); p_frame(); shot("o3_taglio"); still &= time_line() == before; let_go(); p_run(60); p_frame(); still &= time_line() == before;
        bad += pcheck("the notices are at the top right: the time and PLAY stay put", still);
        int fits = 1;
        for (uint32_t t = 0; t < NPART; t++) for (uint32_t q = 0; q < punto_sounds(t); q++) fits &= text_w(TY_LB, PUNTO_SOUND[t][q].name) <= PU_SAY_W;
        for (uint32_t q = 0; q < 12u; q++) { char w[24]; str_cpy(w, PU_FULL[q / 4u][q & 3u], 20); str_cpy(w + str_len(w), " 100", 5); fits &= text_w(TY_LB, w) <= PU_SAY_W; }
        static const char *const SAY[] = {"NEEDS A LOOP", "TOO SHORT", "MAX 64 BEATS", "BARS LOCKED", "SCALE LOCKED", "LOOP 1/32", "EMPTY BLOCK", "LAST ACTIVE", "SAVE: ADD", "H 99/99", "RECORDING", "HOLD SAVE", "STOP TO SAVE", "MEMORY FULL", "CLEAR ALL: 5", "MANTRA OFF", "+1/4 TONE", "KLEKINESS 100"};
        for (uint32_t q = 0; q < NELEM(SAY); q++) fits &= text_w(TY_LB, SAY[q]) <= PU_SAY_W;
        bad += pcheck(".. and there is room for each", fits);
        p_run(9000);
        int count = 1;                           /* the count to a take, in HOME: each number its own, the last one gone */
        for (uint32_t q = 5; q-- > 0;) {
            punto_ui_top(PU_HOME, q, 0); gfx_frame(0);
            for (uint32_t d = 0; d < 4u; d++) count &= (at_px(160 + d * 22, 16) > 0xF000u) == (d < q);
            count &= q || at_px(153, 16) == PU_BG;
        }
        bad += pcheck("the count's dots go out one by one, and then all are gone", count);
        p_tap(B_SEQ); p_run(60); p_frame(); uint32_t sel2 = song.sel, tops[3]; int often = 1; song.sel = 2;
        for (uint32_t q = 0; q < 3u; q++) { p_turn(EN_K2, q ? 1 : 0); p_run(10); p_frame(); tops[q] = pu.top_text; often &= !!punto_ui_every(2); if (!q) shot("o4_seq"); }
        often &= tops[0] != tops[1] && tops[1] != tops[2]; p_turn(EN_K2, -2); song.sel = (uint8_t)sel2; p_tap(B_HOME); p_run(60); p_frame();
        for (uint32_t y = 0; y < 32u; y++) for (uint32_t x = 116; x < 240u; x++) often &= at_px(x, y) == PU_BG;
        bad += pcheck("SEQ: how often the Punto comes, at the top right, with each turn; not in HOME", often);
        song.sel = 2; p_run(1600); p_frame(); shot("p_vuoto_play");
        fm1_in.notes = host_notes = 1u << 4; p_run(60); p_frame(); shot("q_vuoto_live");
        bad += pcheck("an empty loop chosen: PLAY, LIVE under the fingers", punto_keys(2) && punto.loop[2].state == PT_EMPTY);
        fm1_in.notes = host_notes = 0; p_run(60); song.sel = (uint8_t)sel; p_run(60); p_frame();
    }
    p_turn(EN_SELECT, 3); shot("p_klek"); p_turn(EN_SELECT, -2); song.g[G_BPM] = 80; punto.hand = 2; p_tap(B_SEQ); shot("q_a_mano_lungo"); song.sel = 2; punto.loop[2].len = 13; p_frame(); shot("r_lontano"); song.g[G_BPM] = 120;
    bad += pcheck("the first loop's bars; then a padlock, the others' follow", follow);
    /* the themes, on GLO's second page; the credits on its third */
    punto.req = PTQ_CLEAR_ALL; p_run(10); song.sel = 0; punto.loop[0].len = 7; punto.loop[0].div = 1; p_tap(B_HOME); p_tap(B_REC); p_run(6000); p_frame();
    p_tap(B_GLO); p_tap(B_GLO); int look = punto_ui_page() == PU_LOOK;
    for (uint32_t t = 0; t < PUNTO_THEMES; t++) {
        char n[24]; punto.theme = (uint8_t)t; p_frame(); p_run(1200); p_frame(); snprintf(n, sizeof n, "s%u_tema", t); shot(n);
        int32_t b = (int32_t)ux_luma(pc.bg), c[4] = {(int32_t)ux_luma(pc.ink), (int32_t)ux_luma(pc.acc), (int32_t)ux_luma(pc.mid), (int32_t)ux_luma(pc.off)};
        look &= at_px(0, 239) == PU_THEME[t].bg && colored(PU_THEME[t].acc) > 100 && colored(PU_THEME[t].ink) > 100;
        for (uint32_t q = 0; q < 4; q++) look &= (c[q] > b ? c[q] - b : b - c[q]) > (q < 2u ? 90 : q == 2u ? 60 : 30);
    }
    punto.theme = 0; p_frame(); p_turn(EN_K1, 1); look &= punto.theme == 1 && at_px(0, 239) == PU_THEME[1].bg; p_turn(EN_K1, 20); look &= punto.theme == PUNTO_THEMES - 1u; p_turn(EN_K1, -20); look &= !punto.theme;
    bad += pcheck("GLO again: KNOB 1 the theme, all of the screen in it, all to be read", look);
    p_tap(B_HOME); int toys = pu.page == PU_HOME; p_tap(B_HOME); toys &= pu.page == PU_PLAY; int16_t klek = trk[KLEK].p[P_LEVEL]; int32_t bpm = song.g[G_BPM]; uint32_t len = punto.loop[0].len, lcm = punto.lcm;
    for (uint32_t t = 0; t < PUNTO_TOYS; t++) {
        char n[24]; punto.toy = (uint8_t)t; memset(&ptoy, 0, sizeof ptoy); ptoy.rng = 1; ptoy.face = 5; p_run(1200); p_frame(); snprintf(n, sizeof n, "u%u0_gioco", t); shot(n);
        uint32_t rest[40 * 42], moved = 0, back = 0; for (uint32_t i = 0; i < 40u * 42u; i++) rest[i] = at_px(193u + i % 42u, 200 + i / 42u);
        for (uint32_t f = 0; f < 120; f++) {
            if (f < 4) p_turn(EN_K4, 3); else { p_run(30); p_frame(); }
            if (f == 6 || f == 30 || f == 60) { snprintf(n, sizeof n, "u%u%u_gioco", t, f / 10 + 1); shot(n); }
            uint32_t d = 0; for (uint32_t i = 0; i < 40u * 42u; i++) d += rest[i] != at_px(193u + i % 42u, 200 + i / 42u);
            moved += d > 20;
            for (uint32_t y = 201; y < 240; y++) toys &= at_px(235, y) == PU_BG && at_px(192, y) == PU_BG && at_px(0, y) == PU_BG;       /* it keeps to its place */
        }
        for (uint32_t f = 0; f < 300; f++) { p_run(100); p_frame(); }
        uint32_t still = 0; for (uint32_t i = 0; i < 40u * 42u; i++) rest[i] = at_px(193u + i % 42u, 200 + i / 42u);
        p_run(400); p_frame(); for (uint32_t i = 0; i < 40u * 42u; i++) still += rest[i] != at_px(193u + i % 42u, 200 + i / 42u);
        toys &= moved > 60 && !still; if (moved <= 60 || still) printf("  toy %u: moved %u, still %u\n", t, moved, still);
    }
    toys &= song.g[G_BPM] == bpm && punto.loop[0].len == len && punto.lcm == lcm && trk[KLEK].p[P_LEVEL] == klek;
    for (uint32_t x = 100; x < 240; x++) toys &= at_px(x, 194) == PU_LOW;       /* (a secret: no dots) */
    p_tap(B_GLO); p_tap(B_GLO); p_turn(EN_K2, -9); toys &= !punto.toy; p_turn(EN_K2, 1); toys &= punto.toy == 1; 
    for (uint32_t t = 0; t < PUNTO_TOYS; t++) toys &= PU_LOOK_X[1] + text_w(TY_LB, PU_TOY[t]) + 5 < PU_LOOK_X[2];
    for (uint32_t t = 0; t < PUNTO_THEMES; t++) toys &= PU_LOOK_X[0] + text_w(TY_LB, PU_THEME[t].name) + 5 < PU_LOOK_X[1];
    for (uint32_t t = 0; t < 3; t++) toys &= PU_LOOK_X[2] + text_w(TY_LB, PU_LIGHTS[t]) < 238;
    punto.toy = 1; shot("s8_look");  p_turn(EN_K2, -1); shot("s9_gioco");
    bad += pcheck("HOME again, KNOB 4: each toy moves, comes to rest, keeps to its place, and changes nothing else", toys);
    p_tap(B_GLO); shot("t0_crediti"); int cred = punto_ui_page() == PU_CRED && pu.cred_max > 1000; p_turn(EN_K1, 3); shot("t1_crediti"); cred &= pu.cred == 78;
    p_turn(EN_K1, 500); shot("t2_crediti"); cred &= pu.cred == pu.cred_max && punto_key == 0 && !punto.theme;
    p_tap(B_HOME); cred &= punto_ui_page() == PU_HOME && at_px(2, 239) == PU_BG && colored(PU_ACC) > 100; p_tap(B_GLO); cred &= punto_ui_page() == PU_GLO;
    bad += pcheck(".. again: the credits, all the way down, and back", cred);
    /* EDIT: the sound drawn */
    punto.theme = 0; p_tap(B_HOME); p_frame(); int seen = 1;
    static const struct { uint8_t t, n; const char *name; } H1S[5] = {{0, 4, "lava"}, {1, 5, "ink"}, {2, 6, "urchin"}, {1, 9, "pip"}, {2, 5, "haunt"}};
    for (uint32_t q = 0; q < 5; q++) {
        char n[24]; song.sel = H1S[q].t; punto_ui_sound(song.sel, H1S[q].n); p_run(100); p_tap(B_EDIT); p_run(1300);
        seen &= punto_ui_page() == PU_CHAR;
        static const int16_t K[4][4] = {{45, 50, 40, 20}, {0, 0, 0, 0}, {100, 100, 100, 100}, {60, 40, 75, 60}};
        for (uint32_t c = 0; c < 4; c++) {
            for (uint32_t k = 0; k < 4; k++) trk[song.sel].p[P_E1 + k] = K[c][k];
            if (c != 1) { fm1_in.notes = host_notes = 1u << 5; p_run(60); p_frame(); }
            p_run(60); p_frame(); snprintf(n, sizeof n, "v%u%u_%s", q, c, H1S[q].name); shot(n);
            fm1_in.notes = host_notes = 0; p_run(1200); p_frame();
        }
        for (uint32_t k = 0; k < 4; k++) for (uint32_t c = 0; c < 4; c++) trk[song.sel].p[P_E1 + c] = 60;
        for (uint32_t k = 0; k < 4; k++) {
            int other = 0;                       /* (they move: at one instant two may look the same) */
            for (uint32_t a = 0; a < 4 && !other; a++) {
                if (a) p_run(130);
                uint32_t base = view_hash(); seen &= base == view_hash();
                trk[song.sel].p[P_E1 + k] = 95; other = view_hash() != base; trk[song.sel].p[P_E1 + k] = 60;
            }
            if (!other) printf("  %s: knob %u changes nothing\n", H1S[q].name, k + 1); seen &= other;
        }
        p_tap(B_HOME);
    }
    bad += pcheck("EDIT: each h1 synth's own drawing, each knob changes it", seen);
    song.sel = 0; punto_ui_sound(0, 0); p_run(100); p_tap(B_EDIT); p_run(1300); p_frame(); seen = punto_ui_page() == PU_EDIT;
    for (uint32_t c = 0; c < 5; c++) {
        static const uint8_t V[5][8] = {{100, 0, 0, 0, 0, 0, 0, 0}, {55, 45, 60, 0, 20, 55, 45, 30}, {30, 100, 0, 80, 100, 100, 100, 100}, {70, 30, 100, 100, 0, 60, 0, 0}, {0, 0, 40, 40, 50, 0, 100, 0}};
        char n[24]; for (uint32_t k = 0; k < 8; k++) psnd.v[0][k] = V[c][k];
        for (uint32_t g = 0; g < 2; g++) {
            fm1_in.notes = host_notes = 1u << 5; p_run(300); p_frame(); fm1_in.notes = host_notes = 0; p_run(60); p_frame(); snprintf(n, sizeof n, "w%u%u_edit", c, g); shot(n);
            p_run(2500); p_frame(); p_tap(B_EDIT);
        }
        if (punto_ui_page() != PU_EDIT) p_tap(B_EDIT);
    }
    for (uint32_t k = 0; k < 8; k++) psnd.v[0][k] = 50;
    for (uint32_t g = 0; g < 2; g++) {
        pu.page = (uint8_t)(PU_EDIT + g); pview.on_ms = fm1_ms - 100u; uint32_t base = view_hash();
        for (uint32_t k = 0; k < 4; k++) { uint8_t *v = (uint8_t *)&psnd.v[0][g * 4u + k]; *v = 85; pview.on_ms = fm1_ms - 100u; int other = view_hash() != base; *v = 50; if (!other) printf("  page %u: knob %u changes nothing\n", g, k + 1); seen &= other; }
    }
    song.sel = 0; pu.page = PU_EDIT; punto.req = PTQ_CLEAR_ALL; p_run(4000); p_frame(); p_run(60); p_frame();
    uint32_t quiet = view_hash(); fm1_in.notes = host_notes = 1u << 5; p_run(60); p_frame(); seen &= view_hash() != quiet && pview.gate; fm1_in.notes = host_notes = 0; p_run(60); p_frame(); seen &= !pview.gate;
    p_tap(B_HOME); p_frame(); uint32_t left = 0; for (uint32_t y = 101; y < 200; y += 1) if (y == 99 || y == 100 || y == 187) for (uint32_t x = y == 187 ? 110 : 0; x < 240; x++) left += at_px(x, y) != PU_BG;
    bad += pcheck(".. the filter, a note's life, the effects: each knob, and the notes played; nothing left behind", seen && !left);
    /* the second look at everything (v0.2) */
    punto.req = PTQ_CLEAR_ALL; p_run(3000); p_frame(); song.sel = 0; pu.page = PU_HOME;
    for (uint32_t k = 0; k < NLOOP; k++) punto.loop[k].len = 4, punto.loop[k].div = 1, punto.loop[k].bars = 1;
    for (uint32_t k = 0; k < 2; k++) { song.sel = (uint8_t)k; p_tap(B_REC); for (uint32_t i = 0; i < 900 && punto.loop[k].state != PT_PLAY; i++) { p_run(10); p_frame(); } }
    song.sel = 0; int two = punto.loop[0].state == PT_PLAY && punto.loop[1].state == PT_PLAY;
    p_press(B_REC); p_run(300); p_turn(EN_SELECT, 1); for (uint32_t i = 0; i < 60; i++) { p_run(100); p_frame(); } let_go();
    bad += pcheck("REC held while SELECT moves on: nothing is cleared", two && song.sel == 1 && punto.loop[0].state == PT_PLAY && punto.loop[1].state == PT_PLAY);
    p_press(B_REC); for (uint32_t i = 0; i < 17; i++) { p_run(100); p_frame(); } let_go();
    bad += pcheck(".. held on its own loop it still clears that one", punto.loop[0].state == PT_PLAY && punto.loop[1].state == PT_EMPTY);
    static const int32_t RAW[] = {600, 575, 540, 500}; int batt = 1;
    for (uint32_t from = 0; from < 5; from++) for (uint32_t i = 0; i < 4; i++) {
        static const uint8_t PAGE[] = {PU_HOME, PU_SEQ, PU_GLO, PU_LOOK, PU_EDIT};
        pu.page = PAGE[from]; pu.fx_lock = from == 0u && i == 3u; song.batt_raw = RAW[i]; p_run(1600); p_frame();
        uint32_t lock = pu.fx_lock; p_press(B_GLO); batt &= !pu.say; for (uint32_t k = 0; k < 14; k++) { p_run(50); p_frame(); }
        batt &= pu.say && !strncmp(pu.say, "BATTERY ", 8) && pu.say[8] == (char)('3' - i) && pu.page == PAGE[from] && pu.fx_lock == lock && text_w(TY_LB, pu.say) <= PU_SAY_W;
        if (!from && !i) shot("x_batteria");
        let_go(); p_run(1600); p_frame(); batt &= !pu.say && pu.page == PAGE[from];
    }
    pu.fx_lock = 0; pu.page = PU_HOME; p_tap(B_GLO); int tap = pu.page == PU_GLO && !pu.say; p_tap(B_GLO); tap &= pu.page == PU_LOOK; p_tap(B_GLO); tap &= pu.page == PU_CRED; p_tap(B_HOME);
    p_press(B_GLO); p_turn(EN_K4, 1); p_run(900); p_frame(); tap &= pu.page == PU_GLO && !pu.say; let_go(); p_tap(B_HOME);
    usb.config = 1; p_press(B_GLO); p_run(700); p_frame(); batt &= pu.say && !strcmp(pu.say, "USB POWER"); usb.config = 0; let_go();
    bad += pcheck("GLO held: the battery, and the page it was on; a tap is as before", batt && tap);
    p_run(1600); p_frame(); recording_full = 1; p_frame();
    bad += pcheck("a note there was no memory for: it says so", pu.say && !strcmp(pu.say, "MEMORY FULL"));
    settings_screen = 2; settings_click = CLICK_ON; p_run(10); p_frame(); fm1_ms += 6u * 60000u; p_frame(); p_frame();
    bad += pcheck("Melodee's screen sleep and click are not in force here", scrn.st == SCR_ON && !kb_asleep && !click_wanted());
    settings_screen = settings_click = 0;
    /* the scales, each loop its own */
    punto.req = PTQ_CLEAR_ALL; p_run(3000); p_frame(); song.sel = 0; pu.page = PU_HOME; *octave_control() = 0; punto_key = 0; p_frame();
    int sc = punto_scale(0) == 1 && punto_scale(1) == 1 && punto_scale(2) == 1, fit = 1;
    for (uint32_t q = 0; q < 2; q++) { fm1_in.notes = host_notes = 1u << (10 + q); p_run(30); static int32_t was; int32_t now = 0; for (uint32_t v = 0; v < NVOICE; v++) if (trk[0].v[v].active && trk[0].v[v].gate) now = trk[0].v[v].pitch16; sc &= !q || now == was + 8; was = now; fm1_in.notes = 0; p_run(400); }
    bad += pcheck("as it begins, a key is a quarter tone from the next, through the real keys", sc);
    p_tap(B_SEQ); p_turn(EN_K1, 1); sc = punto_scale(0) == 2 && punto_scale(1) == 1 && pu.say && !strcmp(pu.say, "RAST"); shot("y0_scala");
    p_turn(EN_K1, 50); sc &= punto_scale(0) == PUNTO_SCALES - 1; p_turn(EN_K1, -50); sc &= !punto_scale(0) && trk[0].p[P_QUANT] == Q_ALL; p_turn(EN_K1, 2);
    punto.loop[0].len = 4; punto.loop[0].div = punto.loop[0].bars = 1; song.g[G_BPM] = 120; p_tap(B_REC); p_run(20); p_turn(EN_K1, 3); sc &= punto_scale(0) == 2 && pu.say && !strcmp(pu.say, "SCALE LOCKED"); p_run(8000); p_frame(); p_turn(EN_K1, 3); sc &= punto.loop[0].state == PT_PLAY && punto_scale(0) == 2; shot("y1_scala");
    p_turn(EN_SELECT, 3); p_turn(EN_K1, 2); sc &= punto_scale(0) == 2 && punto_scale(1) == 1 && trk[KLEK].p[P_QUANT] == Q_OFF; p_turn(EN_SELECT, -3);
    punto.req = PTQ_CLEAR; p_run(100); p_turn(EN_K1, 1); sc &= punto_scale(0) == 3;
    bad += pcheck("SEQ, KNOB 1: the selected loop's scale, locked once it is recorded, never Klek's", sc);
    for (uint32_t q = 0; q < PUNTO_SCALES; q++) fit &= text_w(TY_LB, PUNTO_SCALE[q].name) <= 56 && text_w(TY_LB, PUNTO_SCALE[q].full) <= PU_SAY_W;
    bad += pcheck(".. their names fit", fit);
    static const struct { uint8_t page, dots, at; } DOT[] = {{PU_HOME, 0, 0}, {PU_SEQ, 0, 0}, {PU_GLO, 3, 0}, {PU_LOOK, 3, 1}, {PU_PLAY, 0, 0}, {PU_SONG, 0, 0}, {PU_EDIT, 2, 0}, {PU_EDIT2, 2, 1}}; int dots = 1;
    punto_ui_sound(0, 0); for (uint32_t q = 0; q < NELEM(DOT); q++) { pu.page = DOT[q].page; p_frame(); for (uint32_t d = 0; d < DOT[q].dots; d++) dots &= at_px(234 - 9 * (DOT[q].dots - 1 - d), 194) == (d == DOT[q].at ? PU_ACC : PU_OFF); if (!DOT[q].dots) dots &= at_px(234, 194) == PU_LOW; dots &= at_px(3, 194) == PU_BG; }
    punto_ui_sound(0, 4); pu.page = PU_CHAR; p_frame(); dots &= at_px(216, 194) == PU_ACC && at_px(225, 194) == PU_OFF; pu.page = PU_EDIT; p_frame(); dots &= at_px(216, 194) == PU_OFF && at_px(225, 194) == PU_ACC; pu.page = PU_HOME;
    bad += pcheck("a page's name, and which of its button's it is", dots);
    /* the song, by its buttons */
    #define SAID(t) (pu.say && !strcmp(pu.say, t))
    punto.req = PTQ_CLEAR_ALL; p_run(100); song.playing = 0; song.sel = 0; punto_song_reset(); p_run(1600); p_frame();
    punto.loop[0].len = 4; punto.loop[0].div = punto.loop[0].bars = 1; punto_scale_set(0, 2); song.g[G_BPM] = 120; p_tap(B_REC); p_run(5000); p_frame();
    int so = punto.loop[0].state == PT_PLAY && punto.lcm == 8; p_tap(B_SAVE); p_frame(); so &= pu.page == PU_SONG && pu.frame == 0; p_run(1600); p_frame(); shot("z0_song");
    p_turn(EN_K1, 5); so &= pu.frame == 1 && psong.n == 1 && psong.cur == 0; p_turn(EN_K2, 1); so &= pu.new_punti == 2 && psong.b[0].punti == 1; p_run(1600); p_frame(); shot("z1_song_nuovo");
    p_tap(B_SAVE); so &= SAID("NEW: B") && psong.n == 2 && psong.cur == 0 && psong.b[1].punti == 2 && song.playing && pu.frame == 1; shot("z2_song_b");
    p_turn(EN_K1, 1); p_turn(EN_K3, -1); so &= pu.new_empty == 1; p_tap(B_SAVE); so &= psong.n == 3 && !punto_song_lcm(2) && punto_song_lcm(1) == 8;
    bad += pcheck("SAVE: the SONG page; KNOB 1 to the last, SAVE again: a copy, or an empty one", so);
    so = pu.frame == 2; p_tap(B_SAVE); so &= SAID("EMPTY BLOCK") && psong.next == PB_NONE; p_turn(EN_K1, -1); p_run(1200); so &= psong.cur == 0 && pu.frame == 1; shot("z3_song_guarda");
    while (punto.at > 1) p_run(1); p_tap(B_SAVE); so &= SAID("NEXT: B") && psong.next == 1 && psong.cur == 0; shot("z4_song_lancio");
    p_tap(B_SAVE); so &= SAID("STAY: A") && psong.next == PB_NONE; while (punto.at > 1) p_run(1); p_tap(B_SAVE); p_run(1100); p_frame(); so &= psong.cur == 1 && song.playing;
    bad += pcheck("playing: KNOB 1 only looks, SAVE launches it for the next Punto, or takes it back", so);
    so = !psong.on; p_press(B_PLAY); p_run(300); p_frame(); so &= !psong.on && song.playing; p_run(400); p_frame(); so &= psong.on && SAID("SONG ON") && song.playing; p_run(2000); p_frame(); so &= psong.on; let_go(); so &= song.playing; p_run(200); p_frame(); so &= song.playing != 0;
    uint32_t heard = 0; for (uint32_t q = 0; q < 700; q++) { p_run(10); p_frame(); heard |= 1u << psong.cur; so &= song.playing != 0; } so &= heard == 3; shot("z5_song_va");
    p_press(B_PLAY); p_run(700); p_frame(); let_go(); so &= !psong.on && song.playing;
    p_press(B_PLAY); p_run(50); p_frame(); so &= song.playing != 0; let_go(); p_run(20); p_frame(); so &= !song.playing; p_press(B_PLAY); p_run(20); so &= song.playing != 0; let_go(); p_run(50); so &= song.playing && !psong.on;
    bad += pcheck("PLAY held: SONG on and off, the music goes on; a tap stops as it is let go, starts at once", so);
    p_turn(EN_K1, -5); so = pu.frame == 0; p_turn(EN_K4, -1); so &= psong.b[0].off; p_turn(EN_K1, 1); p_turn(EN_K4, -1); so &= psong.b[1].off; p_turn(EN_K1, 1); p_turn(EN_K4, -1); so &= SAID("LAST ACTIVE") && !psong.b[2].off; p_turn(EN_K1, -1); p_turn(EN_K4, 1); so &= !psong.b[1].off; shot("z6_song_off");
    p_turn(EN_K2, 60); so &= psong.b[1].punti > 40; p_turn(EN_K2, -90); so &= psong.b[1].punti == 1;
    bad += pcheck("KNOB 2 its Punti, KNOB 4 on and off, one always on", so);
    p_tap(B_PLAY); p_run(1600); p_frame(); so = !song.playing && pu.frame == psong.cur; p_turn(EN_K1, 5); so &= psong.cur == 1 && pu.frame == 3; p_turn(EN_K1, -1); so &= psong.cur == 2 && pu.frame == 2 && punto.loop[0].state == PT_EMPTY && punto_scale(0) == 1; p_turn(EN_K1, -2); so &= psong.cur == 0 && punto_scale(0) == 2 && punto.lcm == 8;
    bad += pcheck("stopped: KNOB 1 opens them at once", so);
    /* the buttons together: none does another's work */
    psong.b[0].off = 0;
    p_turn(EN_K1, 5); so = pu.frame == 3 && psong.n == 3; p_press(B_SAVE); p_run(1100); p_frame(); so &= SAID("SAVED") && psong.n == 3; let_go(); so &= psong.n == 3 && pu.page == PU_SONG; p_run(1600); p_frame();
    bad += pcheck("SAVE held on the SONG page's +: it saves, and adds no block", so);
    p_turn(EN_K1, -1); so = pu.frame == 2 && psong.cur == 2 && !punto.lcm; p_press(B_PLAY); p_run(700); p_frame(); so &= psong.on && !song.playing; let_go(); so &= !song.playing;
    p_press(B_PLAY); p_run(60); p_frame(); so &= song.playing && psong.cur == 0 && pu.frame == 0; let_go(); so &= song.playing != 0;
    bad += pcheck("SONG on and an empty block there: PLAY begins from one that has something", so);
    p_tap(B_FX); so = pu.fx_lock && punto_ui_page() == PU_FX; p_tap(B_SAVE); so &= !pu.fx_lock && punto_ui_page() == PU_SONG && psong.next == PB_NONE; p_run(100);
    p_press(B_FX); p_run(400); p_frame(); int t0 = psnd.m[PM_TIME]; p_turn(EN_K2, 3); so &= psong.b[0].punti == 1; let_go(); so &= punto_ui_page() == PU_SONG; psnd.m[PM_TIME] = (uint8_t)t0;
    bad += pcheck("FX locked, then SAVE: the SONG page and the notes; FX held on it: its knobs are the effects'", so);
    p_press(B_GLO); p_run(PU_BATT_MS + 100); p_frame(); so = pu.page == PU_SONG && pu.say; let_go(); so &= pu.page == PU_SONG && psong.on; p_run(1600); p_frame();
    p_turn(EN_SELECT, 1); so &= song.sel == 1 && pu.page == PU_SONG; p_turn(EN_SELECT, -1); so &= song.sel == 0;
    bad += pcheck("on the SONG page GLO held is the battery and comes back, SELECT chooses the loop", so);
    psong.on = 0; p_tap(B_PLAY); p_run(50); p_frame(); p_turn(EN_K1, -9); p_tap(B_PLAY); p_run(1000); p_frame(); p_tap(B_REC); p_run(100); so = psong.cur == 0 && punto.loop[0].state == PT_DUB; p_turn(EN_K1, 1); so &= pu.frame == 1; p_tap(B_SAVE); so &= psong.next == 1; p_turn(EN_K1, 2); p_tap(B_SAVE); so &= SAID("RECORDING") && psong.n == 3; p_run(2500); so &= psong.cur == 0 && punto.loop[0].state == PT_DUB;
    p_tap(B_REC); p_run(1100); p_frame(); so &= psong.cur == 1 && psong.next == PB_NONE; p_tap(B_PLAY); p_run(50); p_frame(); p_turn(EN_K1, -9); so &= !song.playing && psong.cur == 0;
    bad += pcheck("while adding notes: one launched waits for REC, a new one is refused", so);
    p_tap(B_HOME); song.sel = 1; p_run(1500); p_tap(B_REC); p_run(100); p_frame(); int cnt = punto.loop[1].state == PT_COUNT || punto.loop[1].state == PT_DUB || punto.loop[1].state == PT_REC; p_tap(B_PLAY); p_run(100); p_frame(); so = cnt && punto_busy() == NLOOP; if (song.playing) p_tap(B_PLAY); p_run(60); p_frame(); so &= !song.playing; song.sel = 0;
    bad += pcheck("PLAY during a take's count or a take: that ends, as before", so);
    /* a take until REC, or another page */
    one_pass = 0; punto.req = PTQ_CLEAR_ALL; p_run(100); song.sel = 0; psong.on = 0; p_tap(B_HOME); p_run(1600); p_frame(); if (pu.page != PU_HOME) p_tap(B_HOME);
    #define TAKE() (punto.req = PTQ_CLEAR_ALL, p_run(100), punto.loop[0].len = 4, punto.loop[0].div = punto.loop[0].bars = 1, song.g[G_BPM] = 120, p_tap(B_REC), p_run(2300), p_frame(), punto.loop[0].state == PT_REC)
    #define TAKING() (punto.loop[0].state == PT_REC || punto.loop[0].state == PT_DUB)
    so = TAKE(); p_run(6000); p_frame(); so &= punto.loop[0].state == PT_DUB && red_blinks(0xF800) && led_on(B_REC); shot("z8_ancora_rec"); p_tap(B_REC); p_run(20); so &= punto.loop[0].state == PT_PLAY && song.playing; p_run(300); p_frame(); so &= !led_on(B_REC);
    bad += pcheck("REC: it records on after the first pass, until REC again", so);
    static const uint8_t TO[] = {B_SEQ, B_GLO, B_EDIT, B_FX, B_SAVE, B_HOME}; so = 1;
    for (uint32_t q = 0; q < NELEM(TO); q++) for (uint32_t late = 0; late < 2u; late++) {
        pu.page = TO[q] == B_HOME ? PU_SEQ : PU_HOME; pu.fx_lock = 0; p_frame(); p_run(20); so &= TAKE(); if (late) { p_run(3000); p_frame(); so &= punto.loop[0].state == PT_DUB; }
        p_tap(TO[q]); p_run(20); p_frame(); so &= punto.loop[0].state == PT_PLAY && !song.rec && song.playing; if (!so) { printf("  page button %u, late %u: state %d\n", q, late, punto.loop[0].state); break; }
    }
    pu.fx_lock = 0; pu.page = PU_SEQ; p_frame(); p_run(20);
    bad += pcheck(".. or another page, in the first pass or later", so);
    so = TAKE(); p_tap(B_SEQ); p_turn(EN_K4, 1); p_tap(B_ENV); p_tap(B_ENV); p_tap(B_LFO); p_run(3000); so &= TAKING(); p_tap(B_PLAY); p_run(20); so &= !song.playing && punto.loop[0].state == PT_PLAY; punto.storto = 0;
    p_tap(B_HOME); p_tap(B_SEQ); p_tap(B_PLAY); p_run(200); so &= punto.loop[0].state == PT_PLAY && song.playing && !song.rec; punto.req = PTQ_CLEAR_ALL; p_run(50); p_tap(B_REC); p_run(300); p_tap(B_HOME); p_run(50); so &= punto.loop[0].state == PT_COUNT;
    bad += pcheck(".. the same page's button, Mantra, Storto do not end it; pages never start one, nor stop the count", so); one_pass = 1; punto.req = PTQ_CLEAR_ALL; p_run(100);
    /* EDIT: whose sound it is, where the time was */
    static uint16_t row[4][240 * 32]; so = 1; pu.page = PU_HOME; p_frame(); uint16_t home[240 * 32]; memcpy(home, &host_screen[240 * 32], sizeof home);
    for (uint32_t q = 0; q < 4u; q++) { song.sel = (uint8_t)q; pu.page = PU_EDIT; p_run(60); p_frame(); memcpy(row[q], &host_screen[240 * 32], sizeof row[q]); shot(q == 0 ? "z9_edit_bass" : q == 1 ? "z9_edit_lead" : q == 2 ? "z9_edit_spec" : "z9_edit_klek");
        so &= memcmp(row[q], home, sizeof home) != 0; for (uint32_t p = 0; p < q; p++) so &= memcmp(row[q], row[p], sizeof row[q]) != 0; pu.page = PU_EDIT2; p_run(60); p_frame(); so &= !memcmp(row[q], &host_screen[240 * 32], sizeof row[q]); }
    song.sel = 0; pu.page = PU_HOME; p_frame(); so &= !memcmp(home, &host_screen[240 * 32], sizeof home);
    bad += pcheck("EDIT: the track's number and name in place of its time, on each of its pages; elsewhere the time", so);
    /* the top line: SONG's note, the letter, then SEL ENV LFO ARP; all on, nothing touches */
    p_tap(B_HOME); punto.mantra = 1; punto.storto = 1; psong.on = 1; psong.cur = 0; p_press(B_SCL); fm1_in.buttons |= 1u << panel.btn[B_ARP]; pu.say = 0; pu.kk = 1; pu.kk_ms = fm1_ms; punto.klekiness = 100; p_frame(); shot("z7_icone");
    int gaps = 0, run = 0, clean = 1; for (uint32_t x = 0; x < 240; x++) { int k = 0; for (uint32_t y = 2; y < 25; y++) k |= at_px(x, y) != PU_BG; if (x < 118) { if (k) { gaps += run >= 2; run = 0; } else run++; } if (x == 116 || x == 117) clean &= !k; if (shots) putchar(k ? '#' : '.'); } if (shots) puts("");
    punto.mantra = punto.storto = psong.on = 0; let_go(); pu.kk = 0; p_run(300);
    bad += pcheck("the icons keep apart, all on, from each other and from the longest notice", gaps >= 5 && clean);
    return bad != 0;
}
