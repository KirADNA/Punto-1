/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: buttons, knobs, lights and a provisional screen for the free-length loop (punto.c). It takes the place of
 * Melodee's UI in the main loop; only its maintenance screens (boot work, the UBOOT countdown) are still Melodee's.
 *   REC     arm, close, add notes; held 1.5 s: clear the loop
 *   PLAY    start / stop          OCT- OCT+  the keys' octave, both: back to 0
 *   KNOB 1  the loop's volume     KNOB 4     the tempo */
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
    rec = (fm1_in.buttons >> panel.btn[B_REC]) & 1u;
    if ((pressed >> panel.btn[B_REC]) & 1u) {
        punto.req = PTQ_REC;                     /* on the press: a take closes when the finger comes down */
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
    led_put(nl, panel.btn[B_REC], st == PT_REC || st == PT_DUB || ((st == PT_ARMED || st == PT_CLOSING) && blink));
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

static void punto_ui_eighths(char *b, uint32_t n)    /* "7/8" */
{
    fmt_int(b, (int32_t)n);
    while (*b) b++;
    b[0] = '/'; b[1] = '8'; b[2] = 0;
}

static void punto_ui_frame(void)
{
    static const char *const NAME[] = {"VUOTO", "PRONTO", "REGISTRO", "CHIUDO", "SUONA", "AGGIUNGO"};
    const track_t *t = punto_trk();
    uint32_t st = punto.state, pos = punto_pos(t), unit = punto_unit(), len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    uint32_t on = st >= PT_REC, live = on && song.playing, at = pos / unit, k;
    char b[16], v[8];
    if (st == PT_REC) len = punto_round(pos);         /* the length REC would give now */
    /* what it is doing, and the tempo */
    cv_begin(240, 24, PU_BG);
    cv_text(8, 1, TY_TX, st == PT_PLAY && !song.playing ? "FERMO" : NAME[st], PU_INK);
    str_cpy(b, "BPM ", sizeof b); fmt_int(v, song.g[G_BPM]); str_cpy(b + 4, v, 8);
    cv_text_r(232, 1, TY_TX, b, PU_INK, PU_BG);
    cv_blit(0, 8);
    /* the length, large */
    cv_begin(240, 60, PU_BG);
    if (on) {
        punto_ui_eighths(b, len);
        cv_text_c(120, 4, TY_HR, b, PU_INK, PU_BG);
    } else
        cv_text_c(120, 18, TY_TX, st == PT_ARMED ? "Suona per iniziare" : "REC per iniziare", PU_INK, PU_BG);
    cv_blit(0, 48);
    /* a dot an eighth, 16 a row; the one playing is the large one */
    cv_begin(240, 60, PU_BG);
    for (k = 0; on && k < len; k++)
        cv_disc(15 + (int32_t)(k % 16u) * 14, 8 + (int32_t)(k / 16u) * 14, live && k == at ? 13 : 7,
                live && k == at ? PU_INK : st == PT_REC && k < at ? PU_INK : PU_MID, 0);
    cv_blit(0, 124);
    /* the four knobs */
    cv_begin(240, 40, PU_BG);
    cv_rect(0, 0, 240, 1, PU_LOW);
    cv_text(8, 4, TY_LB, "VOLUME", PU_MID);           /* KNOB 1, KNOB 4: at the screen's two sides */
    fmt_int(v, t->p[P_LEVEL]);
    cv_text(8, 21, TY_LB, v, PU_INK);
    cv_text_r(232, 4, TY_LB, "TEMPO", PU_MID, PU_BG);
    fmt_int(v, song.g[G_BPM]);
    cv_text_r(232, 21, TY_LB, v, PU_INK, PU_BG);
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
