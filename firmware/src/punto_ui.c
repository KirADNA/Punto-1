/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: buttons, knobs, lights and a provisional screen for the loop (punto.c). It takes the place of
 * Melodee's UI in the main loop; only its maintenance screens (boot work, the UBOOT countdown) are still Melodee's.
 *   REC     count in and record one pass; then add notes, on / off; held 1.5 s: clear the loop
 *   PLAY    start / stop          OCT- OCT+  the keys' octave, both: back to 0
 *   KNOB 1  the loop's volume     KNOB 2     its beats, 1..64 (not while recording)
 *   KNOB 3  what a beat lasts, 1/4 1/8 1/16 (only while the loop is empty)      KNOB 4  the tempo */
#define PU_BG 0x0000u
#define PU_INK 0xFFFFu
#define PU_MID 0x8410u
#define PU_LOW 0x39E7u
#define PU_HOLD_MS 1500u
static struct {
    uint32_t rec_ms;
    uint8_t rec_down, force, taken;              /* taken: Melodee's screen was up */
} pu = {.force = 1};

static int punto_ui_melodee(void) { return boot_work.state || ui.uboot; }

static void punto_ui_input(void)
{
    static const uint8_t ROLE[2] = {EN_K1, EN_K4};
    uint32_t pressed, notes, k, rec, both;
    int32_t s[NE];
    if (boot_work.state) { ui_input(); return; }
    midi_knobs_poll();
    pattern_poll();
    pressed = fm1_input_edges(0);
    notes = fm1_input_note_edges();
    if (scr_input(pressed, notes)) return;
    for (k = 0; k < NE; k++) s[k] = panel_enc(k);
    panel_moved = 0;
    for (k = 0; k < NELEM(ROLE); k++) if (s[ROLE[k]]) {
        int16_t *v = k ? &song.g[G_BPM] : &punto_trk()->p[P_LEVEL];
        const param_desc_t *d = k ? &GP[G_BPM] : &TP[P_LEVEL];
        *v = (int16_t)clamp(*v + accel(ROLE[k], s[ROLE[k]], d->max - d->min), d->min, d->max);
    }
    if (s[EN_K2] && (punto.state == PT_EMPTY || punto.state == PT_PLAY))
        punto.len = (uint8_t)clamp((int32_t)punto.len + accel(EN_K2, s[EN_K2], NSTEP - 1), 1, NSTEP);
    if (s[EN_K3] && punto.state == PT_EMPTY)
        punto.div = (uint8_t)clamp((int32_t)punto.div + s[EN_K3], 0, 2);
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
    static const uint8_t USED[4] = {B_REC, B_PLAY, B_OCTDN, B_OCTUP};
    static uint8_t ready;
    uint8_t nl[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0};
    uint32_t k, st = punto.state, blink = (fm1_ms / 250u) & 1u;
    int32_t o = *octave_control();
    if (!ready) { led_pos_init(); ready = 1; }
    for (k = 0; k < 4u; k++) led_put(nb, panel.btn[USED[k]], 1);
    led_put(nl, panel.btn[B_REC], st == PT_REC || st == PT_DUB || (st == PT_COUNT && blink));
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

static void punto_ui_frame(void)
{
    static const char *const NAME[] = {"VUOTO", "CONTO", "REGISTRO", "SUONA", "AGGIUNGO"};
    static const char *const BEAT[] = {"1/4", "1/8", "1/16"};
    static const char *const LABEL[] = {"VOL", "TEMPI", "DURATA", "BPM"};
    static const uint8_t AT[] = {24, 82, 150, 214};
    const track_t *t = punto_trk();
    uint32_t st = punto.state, len = punto.len, div = punto.div, k, count = st == PT_COUNT ? cin_left : 0u;
    uint32_t live = st >= PT_REC && song.playing, at = live ? t->seq_idx : 0u;
    char b[16], v[4][8];
    /* what it is doing, and what to do */
    cv_begin(240, 24, PU_BG);
    cv_text(8, 1, TY_TX, st == PT_PLAY && !song.playing ? "FERMO" : NAME[st], PU_INK);
    cv_blit(0, 8);
    /* the length, large; the count-in in its place */
    cv_begin(240, 60, PU_BG);
    fmt_int(b, (int32_t)(count ? count : len));
    if (!count) {
        for (k = 0; b[k]; k++) ;
        str_cpy(b + k, BEAT[div] + 1, 5);            /* "7" "/8" */
    }
    cv_text_c(120, 4, TY_HR, b, PU_INK, PU_BG);
    cv_blit(0, 48);
    /* a dot a beat, 16 a row; the one playing is the large one */
    cv_begin(240, 60, PU_BG);
    for (k = 0; k < len; k++)
        cv_disc(15 + (int32_t)(k % 16u) * 14, 8 + (int32_t)(k / 16u) * 14, live && k == at ? 13 : 7,
                live && (k == at || (st == PT_REC && k < at)) ? PU_INK : PU_MID, 0);
    cv_blit(0, 124);
    /* the four knobs; gray: not now */
    fmt_int(v[0], t->p[P_LEVEL]);
    fmt_int(v[1], (int32_t)len);
    str_cpy(v[2], BEAT[div], 8);
    fmt_int(v[3], song.g[G_BPM]);
    cv_begin(240, 40, PU_BG);
    cv_rect(0, 0, 240, 1, PU_LOW);
    for (k = 0; k < 4u; k++) {
        int off = (k == 1u && st != PT_EMPTY && st != PT_PLAY) || (k == 2u && st != PT_EMPTY);
        cv_text_c(AT[k], 4, TY_LB, LABEL[k], PU_MID, PU_BG);
        cv_text_c(AT[k], 21, TY_LB, v[k], off ? PU_MID : PU_INK, PU_BG);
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
