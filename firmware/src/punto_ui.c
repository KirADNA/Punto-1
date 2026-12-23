/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: buttons, knobs, lights and a provisional screen for the loops (punto.c). It takes the place of
 * Melodee's UI in the main loop; only its maintenance screens (boot work, the UBOOT countdown) are still Melodee's.
 *   SELECT  the loop the keys, REC and the length belong to (not while recording)
 *   REC     an empty loop: record one pass; then add notes, on / off; held 1.5 s: clear the loop
 *   PLAY    start / stop, all the loops          OCT- OCT+  the keys' octave, both: back to 0
 *   ARP     held: the Taglio, only the first loop sounds; let go: the others come back one at a time
 *   HOME    KNOB 1..3 the loops' volumes, KNOB 4 Klek's
 *   SEQ     KNOB 2 the selected loop's beats, 1..64 (not while recording), KNOB 3 what a beat lasts, 1/4 1/8 1/16
 *           (only while the loop is empty), KNOB 4 the tempo */
#define PU_BG 0x0000u
#define PU_INK 0xFFFFu
#define PU_MID 0x8410u
#define PU_LOW 0x39E7u
#define PU_HOLD_MS 1500u
static struct {
    uint32_t rec_ms;
    uint8_t rec_down, force, seq, taken;         /* seq: the SEQ page, else HOME; taken: Melodee's screen was up */
} pu = {.force = 1};

static int punto_ui_melodee(void) { return boot_work.state || ui.uboot; }

static void punto_ui_knob(uint32_t role, int32_t s, int16_t *v, const param_desc_t *d)
{
    if (s) *v = (int16_t)clamp(*v + accel(role, s, d->max - d->min), d->min, d->max);
}
static void punto_ui_input(void)
{
    uint32_t pressed, notes, k, rec, both;
    int32_t s[NE];
    ploop_t *l;
    if (boot_work.state) { ui_input(); return; }
    punto.arp_mask = 1u << panel.btn[B_ARP];
    midi_knobs_poll();
    pattern_poll();
    pressed = fm1_input_edges(0);
    notes = fm1_input_note_edges();
    if (scr_input(pressed, notes)) return;
    for (k = 0; k < NE; k++) s[k] = panel_enc(k);
    panel_moved = 0;
    if (s[EN_SELECT] && punto_busy() == NLOOP)
        song.sel = (uint8_t)clamp((int32_t)song.sel + s[EN_SELECT], 0, NLOOP - 1);
    if ((pressed >> panel.btn[B_HOME]) & 1u) pu.seq = 0;
    if ((pressed >> panel.btn[B_SEQ]) & 1u) pu.seq = 1;
    l = &punto.loop[song.sel];
    if (!pu.seq) {
        for (k = 0; k <= KLEK; k++) punto_ui_knob(EN_K1 + k, s[EN_K1 + k], &trk[k].p[P_LEVEL], &TP[P_LEVEL]);
    } else {
        punto_ui_knob(EN_K4, s[EN_K4], &song.g[G_BPM], &GP[G_BPM]);
        if (s[EN_K2] && (l->state == PT_EMPTY || l->state == PT_PLAY))
            l->len = (uint8_t)clamp((int32_t)l->len + accel(EN_K2, s[EN_K2], NSTEP - 1), 1, NSTEP);
        if (s[EN_K3] && l->state == PT_EMPTY)
            l->div = (uint8_t)clamp((int32_t)l->div + s[EN_K3], 0, 2);
    }
    rec = (fm1_in.buttons >> panel.btn[B_REC]) & 1u;
    if ((pressed >> panel.btn[B_REC]) & 1u) {
        punto.req = PTQ_REC;                     /* on the press */
        pu.rec_ms = fm1_ms;
        pu.rec_down = 1;
    } else if ((pressed >> panel.btn[B_PLAY]) & 1u)
        punto.req = PTQ_PLAY;
    if (!rec) pu.rec_down = 0;
    else if (pu.rec_down && fm1_ms - pu.rec_ms >= PU_HOLD_MS) {
        punto.req = PTQ_CLEAR;
        pu.rec_down = 0;
    }
    both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
    if (pressed & both) {
        int8_t *o = octave_control();
        if ((fm1_in.buttons & both) == both) *o = 0;
        else if ((pressed >> panel.btn[B_OCTDN]) & 1u) *o -= *o > -3;
        else *o += *o < 3;
    }
}

static void punto_ui_leds(void)
{
    static const uint8_t USED[] = {B_REC, B_PLAY, B_OCTDN, B_OCTUP, B_HOME, B_SEQ, B_ARP};
    static uint8_t ready;
    uint8_t nl[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0};
    uint32_t k, st = punto.loop[song.sel].state, blink = (fm1_ms / 250u) & 1u;
    int32_t o = *octave_control();
    if (!ready) { led_pos_init(); ready = 1; }
    for (k = 0; k < NELEM(USED); k++) led_put(nb, panel.btn[USED[k]], 1);
    led_put(nl, panel.btn[B_REC], st == PT_REC || st == PT_DUB || ((st == PT_COUNT || st == PT_WAIT) && blink));
    led_put(nl, panel.btn[B_ARP], punto_held() || (punto.cut && blink));
    led_put(nl, panel.btn[pu.seq ? B_SEQ : B_HOME], 1);
    led_put(nl, panel.btn[B_PLAY], song.playing != 0);
    led_put(nl, panel.btn[B_OCTDN], o < 0);
    led_put(nl, panel.btn[B_OCTUP], o > 0);
    for (k = 0; k < 27u; k++) led_put(nl, 14u + k, (int)((fm1_in.notes >> k) & 1u));
    fm1_led_dim_mask[0] = 0;
    fm1_led_dim_mask[1] = BTN_DIM_MASK;
    fm1_led_dim_mask[2] = 0;
    for (k = 0; k < FM1_NCOL; k++) {
        fm1_led_dim[0][k] = nl[k];
        fm1_led_dim[1][k] = nb[k];
        fm1_led_dim[2][k] = 0;
        fm1_led[k] = nl[k];
    }
}

static const char *const PU_BEAT[] = {"1/4", "1/8", "1/16"};
static void punto_ui_len(char *b, const ploop_t *l)      /* "7/8" */
{
    fmt_int(b, l->len);
    while (*b) b++;
    str_cpy(b, PU_BEAT[l->div] + 1, 5);
}
static uint32_t punto_ui_left(void)              /* quarters to the Punto, begun ones too */
{
    uint32_t m = punto.lcm, at = punto.at;
    return m > at ? (m - at + 3u) / 4u : 0u;
}

/* a loop's line: its number, its length, its beats, and where it is. All the large dots at the left: the Punto */
static void punto_ui_loop(uint32_t k)
{
    const ploop_t *l = &punto.loop[k];
    uint32_t i, sel = k == song.sel, cut = (punto.cut >> k) & 1u, on = l->state >= PT_REC, at = trk[k].seq_idx;
    uint16_t ink = sel ? PU_INK : PU_MID;
    char b[12];
    cv_begin(240, 30, PU_BG);
    fmt_int(b, (int32_t)k + 1);
    if (sel) cv_rrect(6, 4, 18, 22, 4, PU_INK, PU_BG);
    cv_text_c(15, 6, TY_LB, b, sel ? PU_BG : PU_MID, sel ? PU_INK : PU_BG);
    if (on) punto_ui_len(b, l); else str_cpy(b, "vuoto", sizeof b);
    cv_text(32, 6, TY_LB, b, ink);
    if (on) {
        if (l->len > 24u) cv_rect(92, 14, 138, 2, PU_LOW);      /* (too many for dots) */
        else for (i = 0; i < l->len; i++) cv_disc(92 + (int32_t)(i * 138u / l->len), 15, 5, PU_MID, 0);
        if (song.playing && at < l->len) cv_disc(92 + (int32_t)(at * 138u / l->len), 15, 13, ink, (int)cut);   /* (cut: a ring) */
    }
    cv_blit(0, 104 + k * 31u);
}

static void punto_ui_frame(void)
{
    static const char *const NAME[] = {"VUOTO", "CONTO", "ATTENDO", "REGISTRO", "SUONA", "AGGIUNGO"};
    static const char *const LABEL[2][4] = {{"VOL 1", "VOL 2", "VOL 3", "KLEK"}, {"", "TEMPI", "DURATA", "BPM"}};
    static const uint8_t AT[2][4] = {{30, 90, 150, 210}, {24, 82, 150, 214}};
    const ploop_t *l = &punto.loop[song.sel];
    uint32_t st = l->state, k, left = punto_ui_left(), count = st == PT_COUNT ? cin_left : st == PT_WAIT ? left : 0u;
    char b[16], v[4][8] = {"", "", "", ""};
    /* what the selected loop is doing, and how far the Punto is, in quarters */
    cv_begin(240, 24, PU_BG);
    cv_text(8, 1, TY_TX, st == PT_PLAY && !song.playing ? "FERMO" :
            punto.cut && st == PT_PLAY ? punto_held() ? "TAGLIO" : "RIENTRO" : NAME[st], PU_INK);
    if (song.playing && left && st != PT_WAIT) {
        str_cpy(b, "PUNTO ", sizeof b);
        fmt_int(b + 6, (int32_t)left);
        cv_text_r(232, 1, TY_TX, b, PU_MID, PU_BG);
    }
    cv_blit(0, 6);
    /* its length, large; what is left before its start in its place */
    cv_begin(240, 60, PU_BG);
    if (count) fmt_int(b, (int32_t)count); else punto_ui_len(b, l);
    cv_text_c(120, 4, TY_HR, b, PU_INK, PU_BG);
    cv_blit(0, 38);
    for (k = 0; k < NLOOP; k++) punto_ui_loop(k);
    /* the four knobs; gray: not now */
    if (pu.seq) {
        fmt_int(v[1], l->len);
        str_cpy(v[2], PU_BEAT[l->div], 8);
        fmt_int(v[3], song.g[G_BPM]);
    } else
        for (k = 0; k <= KLEK; k++) fmt_int(v[k], trk[k].p[P_LEVEL]);
    cv_begin(240, 40, PU_BG);
    cv_rect(0, 0, 240, 1, PU_LOW);
    for (k = 0; k < 4u; k++) {
        int off = pu.seq && ((k == 1u && st != PT_EMPTY && st != PT_PLAY) || (k == 2u && st != PT_EMPTY));
        cv_text_c(AT[pu.seq][k], 4, TY_LB, LABEL[pu.seq][k], PU_MID, PU_BG);
        cv_text_c(AT[pu.seq][k], 21, TY_LB, v[k], off ? PU_MID : PU_INK, PU_BG);
    }
    cv_blit(0, 200);
}

static void punto_ui_draw(void)
{
    if (punto_ui_melodee()) {
        pu.taken = 1;
        ui_draw();
        return;
    }
    if (!scr_frame()) return;
    if (pu.taken || ui.force) { pu.taken = ui.force = 0; pu.force = 1; }
    if (pu.force) {
        lcd_fill(0, 0, 240, 240, PU_BG);
        pu.force = 0;
    }
    punto_ui_frame();
    scr_shown();
}
