/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: buttons, knobs, lights and a provisional screen for the loops (punto.c). It takes the place of
 * Melodee's UI in the main loop; only its maintenance screens (boot work, the UBOOT countdown) are still Melodee's.
 *   SELECT  the track the keys and the buttons below belong to: loop 1, 2, 3 or Klek. While adding notes it ends that; a first take holds it
 *   ALGORITHM  Klekiness, 0..100         PRESETS  the selected track's sound (punto_sounds.h)
 *   REC     an empty loop: record one pass; then add notes, on / off; held 1.5 s: clear the loop, 5 s: all of them.
 *           A red dot blinks while recording; on Klek a yellow one says no
 *   PLAY    start / stop, all the loops          OCT- OCT+  the keys' octave, both: back to 0
 *   ARP     held: the Taglio, only the first loop sounds; let go: the others come back one at a time
 *   SEL     held: what the selected loop plays, by hand or by itself, begins a quarter tone higher; never Klek
 *   ENV     Mantra on, off: on, the loops drift from what was recorded and are back at the Punto (punto_mantra.c)
 *   LFO     Storto: from his next bar Klek's groups move, one more turn at each tap, then as they were (klek_groups)
 *   SAVE    held 1 s, stopped: everything saved, for the next power-on (punto_save.c)
 *   HOME    KNOB 1..3 the loops' volumes, KNOB 4 Klek's
 *   SEQ     KNOB 4 the bars, 1 2 4 8, while there is no other loop; then a padlock: the others' follow (punto_fit)
 *           KNOB 2 the selected loop's beats a bar (not while recording), KNOB 3 what a beat lasts, 1/4 1/8 1/16
 *           (only while the loop is empty). At the top: how often the Punto comes, or would with this loop
 *   GLO     KNOB 1 how much the keys and buttons glow, 1..3, KNOB 2 the swing, KNOB 3 the key, semitones up or down for
 *           the loops and the keyboard, KNOB 4 the tempo
 *   EDIT    the selected track: the four knobs of its sound's own, if it has any (eng_h1.c); again: filter, resonance,
 *           attack, release; again: fuzz, delay, reverb, chorus
 *   FX      held: the keys are effects on the whole mix (punch.c), each while it is down; tapped: they stay so until
 *           the next tap or another page. The knobs: the delay's time and repeats, the reverb's size and tone */
/* not inlined into the main loop: its frame lies under the longest calls there are (tools/stack_budget.py) */
#define PU_APART __attribute__((noinline))
#define PU_BG 0x0000u
#define PU_INK 0xFFFFu
#define PU_MID 0x8410u
#define PU_LOW 0x39E7u
#define PU_RED 0xF800u
#define PU_YELLOW 0xFFE0u
#define PU_HOLD_MS 1500u
#define PU_ALL_MS 5000u
#define PU_DENY_MS 700u
#define PU_KK_MS 1200u
#define PU_TAP_MS 400u
#define PU_SAVE_MS 1000u                         /* SAVE held: everything saved */
#define PU_SAY_MS 1500u
#define PU_SOUND 9u                              /* pu.kk: a sound chosen */
enum { PU_HOME, PU_SEQ, PU_GLO, PU_CHAR, PU_EDIT, PU_EDIT2, PU_FX };
static struct {
    uint32_t rec_ms, kk_ms, fx_ms;
    uint8_t rec_down, deny, kk;                  /* REC is down, 2: the loop is cleared, all next; REC on Klek; a knob turned: its value is shown large, 1.. */
    uint8_t map, map_full;                       /* the effects' keyboard is on the screen; drawn without memory */
    int8_t map_fx;                               /* .. with this one playing */
    uint8_t fx_down, fx_lock;                    /* FX is down, 2: and has been used; the keys stay effects */
    uint8_t force, page, taken;                  /* PU_*; taken: Melodee's screen was up */
    uint8_t save_down;                           /* SAVE is down, 2: and has done it */
    uint32_t save_ms, say_ms;
    const char *say;                             /* what became of it */
    uint8_t sound[NPART];                        /* 1..: PUNTO_SOUND's; 0: none loaded yet */
} pu = {.force = 1};

#include "punto_save.c"
static int punto_ui_melodee(void) { return boot_work.state || ui.uboot; }
static const char *const PU_BEAT[] = {"1/4", "1/8", "1/16"};
static int punto_ui_bars_free(void)              /* the selected loop's bars can be chosen now */
{
    return song.sel < NLOOP && punto_alone(song.sel) && (punto.loop[song.sel].state == PT_EMPTY || punto.loop[song.sel].state == PT_PLAY);
}

static void punto_ui_knob(uint32_t role, int32_t s, int16_t *v, const param_desc_t *d)
{
    if (s) *v = (int16_t)clamp(*v + accel(role, s, d->max - d->min), d->min, d->max);
}
/* EDIT's and FX's knobs: 0..100, the delay's time apart */
static void punto_ui_byte(uint32_t role, int32_t s, volatile uint8_t *v, int32_t max)
{
    if (!s) return;
    *v = (uint8_t)clamp((int32_t)*v + (max > 10 ? accel(role, s, max) : s), 0, max);
    pu.kk = (uint8_t)(2u + role - EN_K1);
    pu.kk_ms = fm1_ms;
}
static int punto_ui_character(void) { return trk[song.sel].eng_req == ENGI_H1; }
static uint32_t punto_ui_page(void)
{
    return pu.fx_down || pu.fx_lock ? PU_FX : pu.page == PU_CHAR && !punto_ui_character() ? PU_EDIT : pu.page;
}
static void punto_ui_sound(uint32_t t, uint32_t n)
{
    const punto_sound_t *s = &PUNTO_SOUND[t][n];
    psnd.trim[t] = s->gain;                      /* (first: a note right after it must have it) */
    undo_depth++;                                /* (Melodee's undo is not here) */
    engine_load_of(&trk[t], s->engine, s->preset);
    punto_dress(t, s, pu.sound[t] ? &PUNTO_SOUND[t][pu.sound[t] - 1u] : 0);
    undo_depth--;
    pu.sound[t] = (uint8_t)(n + 1u);
}
static void punto_ui_groups(char *b, uint32_t turn)      /* Klek's count of the first loop's bar, "2+2+3", if it is short */
{
    uint32_t f = punto_first(), i, m, unit;
    uint8_t g[KG_MAX];
    char *p = b;
    str_cpy(b, "KLEK", 5);
    if (f == NLOOP) return;
    m = klek_groups((uint32_t)clamp(punto.loop[f].beats, 1, NSTEP), (uint32_t)trk[f].p[P_SDIV], turn, g);
    if (m > 5u) return;
    unit = 4u >> trk[f].p[P_SDIV];
    for (i = 0; i < m; i++) if (g[i] % unit) unit = 2;               /* (quarters, turned: in eighths) */
    for (i = 0; i < m; i++) {
        if (i) *p++ = '+';
        *p++ = (char)('0' + g[i] / unit);
    }
    *p = 0;
}
/* LFO: the next way to bend Klek's bar, after the last as it is */
static void punto_ui_storto(void)
{
    static char say[24];
    uint32_t f = punto_first(), n = f < NLOOP ? klek_turns(punto.loop[f].beats, (uint32_t)trk[f].p[P_SDIV]) : 0, turn;
    pu.say = f == NLOOP ? "SERVE UN GIRO" : "GIRO TROPPO CORTO";
    pu.say_ms = fm1_ms;
    if (!n) return;
    turn = punto.storto >= n ? 0u : punto.storto + 1u;
    punto.storto = (uint8_t)turn;
    str_cpy(say, turn ? "STORTO " : "DRITTO ", sizeof say);
    punto_ui_groups(say + 7, turn);
    if (say[7] == 'K') {                         /* (too many to write) */
        say[turn ? 7 : 6] = 0;
        if (turn) { fmt_int(say + 7, (int32_t)turn); str_cpy(say + str_len(say), " DI ", 5); fmt_int(say + str_len(say), (int32_t)n); }
    }
    pu.say = say;
}
static PU_APART void punto_ui_input(void)
{
    uint32_t pressed, notes, k, rec, both, page;
    int32_t s[NE];
    ploop_t *l;
    if (boot_work.state) {                       /* only its two keys (ui_boot.c) */
        midi_knobs_poll();
        pattern_poll();
        pressed = fm1_input_edges(0);
        (void)fm1_input_note_edges();
        for (k = 0; k < NE; k++) (void)panel_enc(k);
        panel_moved = 0;
        boot_work_input(pressed);
        return;
    }
    punto.arp_mask = 1u << panel.btn[B_ARP];
    punch_panel_mask = 1u << panel.btn[B_FX];
    punto.sel_mask = 1u << panel.btn[B_SCL];
    midi_knobs_poll();
    pattern_poll();
    pressed = fm1_input_edges(0);
    notes = fm1_input_note_edges();
    if (scr_input(pressed, notes)) return;
    for (k = 0; k < NE; k++) s[k] = panel_enc(k);
    panel_moved = 0;
    for (k = 0; k < NPART; k++) if (!pu.sound[k]) punto_ui_sound(k, 0);
    if (s[EN_PRESET]) {
        uint32_t was = pu.sound[song.sel] - 1u, now = (uint32_t)clamp((int32_t)was + s[EN_PRESET], 0, (int32_t)punto_sounds(song.sel) - 1);
        if (now != was) punto_ui_sound(song.sel, now);
        pu.kk = PU_SOUND;
        pu.kk_ms = fm1_ms;
    }
    k = punto_busy();
    if (s[EN_SELECT] && (k == NLOOP || punto.loop[k].state == PT_DUB))
        song.sel = (uint8_t)clamp((int32_t)song.sel + s[EN_SELECT], 0, KLEK);
    if (s[EN_ALGO]) {
        punto.klekiness = (uint8_t)clamp((int32_t)punto.klekiness + accel(EN_ALGO, s[EN_ALGO], 100), 0, 100);
        pu.kk = 1;
        pu.kk_ms = fm1_ms;
    }
    if (fm1_ms - pu.kk_ms >= PU_KK_MS) pu.kk = 0;
    page = pu.page;
    if ((pressed >> panel.btn[B_HOME]) & 1u) page = PU_HOME;
    if ((pressed >> panel.btn[B_SEQ]) & 1u) page = PU_SEQ;
    if ((pressed >> panel.btn[B_GLO]) & 1u) page = PU_GLO;
    if ((pressed >> panel.btn[B_EDIT]) & 1u) page = page == PU_CHAR && punto_ui_character() ? PU_EDIT : page == PU_CHAR || page == PU_EDIT ? PU_EDIT2 : punto_ui_character() ? PU_CHAR : PU_EDIT;
    if (pressed & (1u << panel.btn[B_HOME] | 1u << panel.btn[B_SEQ] | 1u << panel.btn[B_GLO] | 1u << panel.btn[B_EDIT])) {
        pu.page = (uint8_t)page;
        pu.fx_lock = pu.kk = 0;
    }
    if ((pressed >> panel.btn[B_FX]) & 1u) { pu.fx_down = 1; pu.fx_ms = fm1_ms; pu.kk = 0; }
    if (pu.fx_down && (notes || fm1_in.notes || s[EN_K1] || s[EN_K2] || s[EN_K3] || s[EN_K4])) pu.fx_down = 2;
    if (pu.fx_down && !(fm1_in.buttons & punch_panel_mask)) {
        if (pu.fx_down == 1u && fm1_ms - pu.fx_ms < PU_TAP_MS) pu.fx_lock ^= 1u;
        pu.fx_down = 0;
    }
    punch_panel_lock = pu.fx_lock;
    page = punto_ui_page();
    if (page == PU_FX)
        for (k = 0; k < PM_N; k++) punto_ui_byte(EN_K1 + k, s[EN_K1 + k], &psnd.m[k], k == PM_TIME ? (int32_t)PD_DIVS - 1 : 100);
    else if (page == PU_EDIT || page == PU_EDIT2) {
        for (k = 0; k < 4u; k++) punto_ui_byte(EN_K1 + k, s[EN_K1 + k], &psnd.v[song.sel][k + (page == PU_EDIT ? 0u : 4u)], 100);
    } else if (page == PU_CHAR) {
        for (k = 0; k < 4u; k++) {
            uint8_t v = (uint8_t)trk[song.sel].p[P_E1 + k];
            if (!s[EN_K1 + k]) continue;
            punto_ui_byte(EN_K1 + k, s[EN_K1 + k], &v, 100);
            trk[song.sel].p[P_E1 + k] = v;
        }
    } else if (page == PU_HOME) {
        for (k = 0; k <= KLEK; k++) punto_ui_knob(EN_K1 + k, s[EN_K1 + k], &trk[k].p[P_LEVEL], &TP[P_LEVEL]);
    } else if (page == PU_GLO) {
        if (s[EN_K1]) punto.lights = (uint8_t)clamp((int32_t)punto.lights + s[EN_K1], 0, 2);
        if (s[EN_K2]) punto.swing = (uint8_t)clamp((int32_t)punto.swing + accel(EN_K2, s[EN_K2], 100), 0, 100);
        if (s[EN_K3]) punto_key = (int8_t)clamp((int32_t)punto_key + s[EN_K3], -12, 12);
        punto_ui_knob(EN_K4, s[EN_K4], &song.g[G_BPM], &GP[G_BPM]);
    } else if (song.sel < NLOOP) {
        l = &punto.loop[song.sel];
        if (s[EN_K2] && (l->state == PT_EMPTY || l->state == PT_PLAY)) {
            /* the bars the player chose stay; the ones that follow follow */
            int32_t most = punto_lead() == NLOOP || punto_lead() == song.sel ? (int32_t)NSTEP / clamp(l->bars, 1, 8) : (int32_t)NSTEP;
            int32_t n = l->len + accel(EN_K2, s[EN_K2], NSTEP - 1);
            if (n > most && most < (int32_t)NSTEP) pu.say = "MASSIMO 64 TEMPI", pu.say_ms = fm1_ms;
            l->len = (uint8_t)clamp(n, 1, most);
        }
        if (s[EN_K3] && l->state == PT_EMPTY)
            l->div = (uint8_t)clamp((int32_t)l->div + s[EN_K3], 0, 2);
        if (s[EN_K4]) {
            int32_t n = l->bars, step = s[EN_K4];
            if (!punto_ui_bars_free()) pu.say = "BATTUTE BLOCCATE", pu.say_ms = fm1_ms;
            else {
                for (; step > 0 && n < 8; step--) n *= 2;
                for (; step < 0 && n > 1; step++) n /= 2;
                while (n > 1 && n * l->len > (int32_t)NSTEP) { n /= 2; pu.say = "MASSIMO 64 TEMPI"; pu.say_ms = fm1_ms; }
                l->bars = (uint8_t)n;
            }
        }
    }
    rec = (fm1_in.buttons >> panel.btn[B_REC]) & 1u;
    if ((pressed >> panel.btn[B_REC]) & 1u) {
        punto.req = PTQ_REC;                     /* on the press */
        pu.rec_ms = fm1_ms;
        pu.rec_down = 1;
        pu.deny = song.sel == KLEK;
    } else if ((pressed >> panel.btn[B_PLAY]) & 1u)
        punto.req = PTQ_PLAY;
    if (!rec) pu.rec_down = 0;
    else if (pu.rec_down == 1u && fm1_ms - pu.rec_ms >= PU_HOLD_MS) {
        punto.req = PTQ_CLEAR;
        pu.rec_down = 2;
    } else if (pu.rec_down == 2u && fm1_ms - pu.rec_ms >= PU_ALL_MS) {
        punto.req = PTQ_CLEAR_ALL;
        pu.rec_down = 0;
    }
    if (fm1_ms - pu.rec_ms >= PU_DENY_MS) pu.deny = 0;
    if ((pressed >> panel.btn[B_SAVE]) & 1u) { pu.save_down = 1; pu.save_ms = fm1_ms; pu.say = 0; }
    if (pu.save_down == 1u && !((fm1_in.buttons >> panel.btn[B_SAVE]) & 1u)) { pu.say = "TIENI SAVE"; pu.say_ms = fm1_ms; }
    if (!((fm1_in.buttons >> panel.btn[B_SAVE]) & 1u)) pu.save_down = 0;
    else if (pu.save_down == 1u && fm1_ms - pu.save_ms >= PU_SAVE_MS) {
        static const char *const SAY[] = {"SALVATO", "FERMA PER SALVARE", "NON SALVATO", "MEMORIA PIENA"};
        pu.save_down = 2;
        pu.say = SAY[punto_save()];
        pu.say_ms = fm1_ms;
    }
    if ((pressed >> panel.btn[B_ENV]) & 1u) {
        punto.mantra ^= 1u;
        pu.say = punto.mantra ? "MANTRA" : "SENZA MANTRA";
        pu.say_ms = fm1_ms;
    }
    if ((pressed >> panel.btn[B_LFO]) & 1u) {
        punto_ui_storto();
    }
    if (fm1_ms - pu.say_ms >= PU_SAY_MS) pu.say = 0;
    both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
    if (pressed & both) {
        int8_t *o = octave_control();
        if ((fm1_in.buttons & both) == both) *o = 0;
        else if ((pressed >> panel.btn[B_OCTDN]) & 1u) *o -= *o > -3;
        else *o += *o < 3;
    }
}

static uint32_t punto_ui_state(void) { return song.sel < NLOOP ? punto.loop[song.sel].state : PT_PLAY; }
static PU_APART void punto_ui_leds(void)
{
    static const uint8_t USED[] = {B_REC, B_PLAY, B_OCTDN, B_OCTUP, B_HOME, B_SEQ, B_GLO, B_ARP, B_EDIT, B_FX, B_SCL, B_SAVE, B_LFO, B_ENV};
    static const uint8_t LED[] = {B_HOME, B_SEQ, B_GLO, B_EDIT, B_EDIT, B_EDIT, B_FX};
    static const uint8_t GLOW[3] = {7, 3, 1};    /* 1/8, 1/4, 1/2 of the light */
    static uint8_t ready;
    uint8_t nl[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0};
    uint32_t k, st = punto_ui_state(), blink = (fm1_ms / 250u) & 1u;
    int32_t o = *octave_control();
    if (!ready) { led_pos_init(); ready = 1; }
    for (k = 0; k < NELEM(USED); k++) led_put(nb, panel.btn[USED[k]], 1);
    led_put(nl, panel.btn[B_REC], st == PT_REC || st == PT_DUB || (pu.deny && (fm1_ms / 100u) & 1u) || ((st == PT_COUNT || st == PT_WAIT) && blink));
    led_put(nl, panel.btn[B_ARP], punto_held() || (punto.cut && blink));
    led_put(nl, panel.btn[B_SCL], punto_sel(song.sel));
    led_put(nl, panel.btn[B_ENV], !punto.mantra && song.playing && punto.drift ? (int)blink : punto.mantra);   /* (blinks until all are as recorded) */
    led_put(nl, panel.btn[B_LFO], song.playing && punto.storto != punto.turn ? (int)blink : punto.storto != 0);   /* (blinks up to the bar) */
    led_put(nl, panel.btn[B_SAVE], pu.save_down != 0);
    led_put(nl, panel.btn[LED[punto_ui_page()]], 1);
    led_put(nl, panel.btn[B_PLAY], song.playing != 0);
    led_put(nl, panel.btn[B_OCTDN], o < 0);
    led_put(nl, panel.btn[B_OCTUP], o > 0);
    for (k = 0; k < 27u; k++) {
        led_put(nl, 14u + k, (int)((fm1_in.notes >> k) & 1u));
        led_put(nb, 14u + k, 1);
    }
    fm1_led_dim_mask[0] = 0;
    fm1_led_dim_mask[1] = GLOW[punto.lights];
    fm1_led_dim_mask[2] = 0;
    for (k = 0; k < FM1_NCOL; k++) {
        fm1_led_dim[0][k] = nl[k];
        fm1_led_dim[1][k] = nb[k];
        fm1_led_dim[2][k] = 0;
        fm1_led[k] = nl[k];
    }
}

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

static uint32_t punto_ui_every(uint32_t k)       /* seconds from Punto to Punto, with loop k as it is set */
{
    const ploop_t *l = &punto.loop[k];
    uint32_t m = l->state == PT_EMPTY ? punto_meet(punto_others(k), l->len * punto_fit(k) * (4u >> l->div)) : punto.lcm;
    return (m * 15u + (uint32_t)song.g[G_BPM] / 2u) / (uint32_t)song.g[G_BPM];
}

/* a track's line: its number, its length, its beats, and where it is; under them its bars, if it has more than one.
 * All the large dots at the left, in the first bar: the Punto.
 * Klek's (K) is the first loop's, with his groups */
static void punto_ui_track(uint32_t k)
{
    uint32_t f = k == KLEK ? punto_first() : k, i, sel = k == song.sel;
    uint8_t group[KG_MAX];
    int on = f < NLOOP && punto.loop[f].state >= PT_REC, cut = ((punto.cut | punto.hand) >> k) & 1u;
    uint16_t ink = sel ? PU_INK : PU_MID;
    char b[12];
    cv_begin(240, 24, PU_BG);
    if (k == KLEK) str_cpy(b, "K", sizeof b); else fmt_int(b, (int32_t)k + 1);
    if (sel) cv_rrect(6, 1, 18, 22, 4, PU_INK, PU_BG);
    cv_text_c(15, 3, TY_LB, b, sel ? PU_BG : PU_MID, sel ? PU_INK : PU_BG);
    if (k == KLEK && !trk[KLEK].p[P_LEVEL]) { on = 0; str_cpy(b, "muto", sizeof b); }
    else if (on) punto_ui_len(b, &punto.loop[f]);
    else str_cpy(b, k == KLEK ? "attende" : "vuoto", sizeof b);
    cv_text(32, 3, TY_LB, b, ink);
    if (on) {
        uint32_t n = (uint32_t)clamp(punto.loop[f].beats, 1, NSTEP), at = trk[f].seq_idx % n, bars = (uint32_t)trk[f].p[P_SLEN] / n, bar = trk[f].seq_idx / n;
        for (i = 0; bars > 1u && i < bars; i++)
            cv_rect(88 + (int32_t)(i * 144u / bars), 21, (int32_t)(144u / bars) - 3, 2, song.playing && i == bar ? ink : PU_LOW);
        if (n > 24u) cv_rect(92, 11, 138, 2, PU_LOW);           /* (too many for dots) */
        else {
            for (i = 0; i < n; i++) cv_disc(92 + (int32_t)(i * 138u / n), 12, 5, PU_MID, 0);
            if (k == KLEK) {
                uint32_t m = klek_groups(n, (uint32_t)trk[f].p[P_SDIV], song.playing ? punto.turn : punto.storto, group), at16 = 0;
                for (i = 0; i < m; at16 += group[i++]) cv_disc(92 + (int32_t)(at16 * 138u / (n * (4u >> trk[f].p[P_SDIV]))), 12, 9, PU_MID, 0);
            }
        }
        if (song.playing && at < n) cv_disc(92 + (int32_t)(at * 138u / n), 12, 13, ink, cut);   /* (cut: a ring) */
    }
    cv_blit(0, 104 + k * 24u);
}
/* the only colours on the screen: the black and white palette would make them gray */
static void punto_ui_lamp(uint16_t c)
{
    uint8_t mono = ux.mono;
    ux.mono = 0;
    cv_disc(130, 12, 15, c, 0);
    ux.mono = mono;
}

/* knob k of EDIT or FX: its value as text; -1: no such value there. Else 0..100, for the bar */
static int32_t punto_ui_value(uint32_t page, uint32_t k, char *b)
{
    static const char *const TIME[PD_DIVS] = {"1/16", "1/8T", "1/8", "1/4T", "1/8.", "1/4"};
    int32_t v = page == PU_CHAR ? trk[song.sel].p[P_E1 + k] : page == PU_FX ? psnd.m[k] : psnd.v[song.sel][k + (page == PU_EDIT ? 0u : 4u)];
    if (page == PU_FX && k == PM_TIME) {
        str_cpy(b, TIME[v], 8);
        return v * 100 / ((int32_t)PD_DIVS - 1);
    }
    if (page == PU_EDIT && k == PS_REL && (!v || song.sel == KLEK)) {      /* the sound's own; a drum rings as it does */
        str_cpy(b, "-", 8);
        return song.sel == KLEK ? -1 : 0;
    }
    fmt_int(b, v);
    return v;
}

/* FX: the keyboard, each key with its effect's name on it, bottom to top; the one playing inverted. Two rows of upright
 * keys, 15 px apart: the black ones over the gaps they stand in */
#define PU_KEY_H(black) ((black) ? 76u : 88u)
/* .. short where the black key is; the header has the whole name while it plays */
static const char *punto_ui_name(int32_t fx)
{
    return fx == PX_KHIGH ? "KILL HI" : fx == PX_PAN ? "PAN" : fx == PX_LOOP8T ? "1/8T" : fx == PX_FADE ? "FADE" : fx == PX_FLANGE ? "FLANGE" : PUNCH_NAME[fx];
}
static void punto_ui_key(uint32_t key, int32_t playing)
{
    int32_t fx = punch_fx_of_key(key);
    uint32_t black = key_black(key), w = 14, h = PU_KEY_H(black), x, y, i, j, x0 = key_place(key) * 15u;
    uint16_t face = black ? PU_LOW : PU_INK, ink = black ? PU_INK : PU_BG;
    uint16_t *turned;
    if (black) x0 = (key_place(key - 1u) + 1u) * 15u - 7u;
    if (fx == playing) { uint16_t t = black ? PU_BG : PU_INK; face = black ? PU_INK : PU_BG; ink = t; }
    if (punch_memory_failed && punch_needs_ring(fx)) ink = PU_MID;
    cv_begin(h, w * 2u, face);            /* drawn lying, the second half of the canvas to turn it in */
    if (fx == playing && !black) { cv_rect(0, 0, h, 1, PU_INK); cv_rect(0, w - 1u, h, 1, PU_INK); cv_rect(0, 0, 1, w, PU_INK); cv_rect(h - 1u, 0, 1, w, PU_INK); }
    cv_text_on(3, -1, TY_LB, punto_ui_name(fx), ink, face);
    turned = cv_px + h * w;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) turned[y * w + x] = cv_px[x * h + h - 1u - y];
    for (i = 0, j = h * w; i < j; i++) cv_px[i] = turned[i];
    cv_w = w; cv_h = cv_rows = h; cv_cy1 = (int16_t)h;
    cv_blit(x0, black ? 32u : 110u);
}
/* only the keys that changed; the area cleared when the map comes and goes */
static int punto_ui_map(uint32_t page)
{
    int32_t playing = punch.req >= 0 ? punch.req : punch.cur;
    uint32_t k, fresh = !pu.map, full = punch_memory_failed;
    if (page != PU_FX) {
        if (pu.map) { lcd_fill(0, 30, 240, 170, PU_BG); gfx_forget(); }
        pu.map = 0;
        return 0;
    }
    if (fresh) { lcd_fill(0, 30, 240, 170, PU_BG); gfx_forget(); }
    for (k = 0; k < PUNCH_NFX; k++) {
        int32_t fx = punch_fx_of_key(k);
        if (fresh || full != pu.map_full || ((fx == playing) != (fx == pu.map_fx))) punto_ui_key(k, playing);
    }
    pu.map = 1;
    pu.map_fx = (int8_t)playing;
    pu.map_full = (uint8_t)full;
    return 1;
}

/* the middles of a synth's four names, evenly apart whatever their lengths */
static void punto_ui_apart(const param_desc_t *d, int32_t at[4])
{
    int32_t k, x = 6, gap = 240 - 2 * 6;
    for (k = 0; k < 4; k++) gap -= at[k] = text_w(TY_LB, d[k].label);
    for (k = 0; k < 4; k++) {
        int32_t w = at[k];
        at[k] = x + w / 2;
        x += w + gap / 3;
    }
}
static void punto_ui_frame(void)
{
    static const char *const NAME[] = {"VUOTO", "REGISTRO TRA", "REGISTRO TRA", "REGISTRO", "SUONA", "AGGIUNGO"};
    static const char *const LABEL[7][4] = {{"VOL 1", "VOL 2", "VOL 3", "KLEK"}, {"", "TEMPI", "DURATA", "BATTUTE"}, {"LUCI", "SWING", "TONALITA'", "BPM"}, {"", "", "", ""},
        {"FILTRO", "RISO", "ATT", "RIL"}, {"FUZZ", "DELAY", "REVERB", "CHOR"}, {"DELAY", "RIPETE", "REVERB", "TONO"}};
    static const char *const FULL[3][4] = {{"FILTRO", "RISONANZA", "ATTACCO", "RILASCIO"}, {"FUZZ", "DELAY", "REVERB", "CHORUS"},
        {"TEMPO DELAY", "RIPETIZIONI", "AMBIENTE", "TONO REVERB"}};
    static const uint8_t AT[7][4] = {{30, 90, 150, 210}, {12, 54, 122, 197}, {26, 79, 151, 213}, {30, 90, 150, 210}, {30, 90, 150, 210}, {26, 84, 148, 211}, {26, 86, 152, 212}};
    uint32_t sel = song.sel, st = punto_ui_state(), k, left = punto_ui_left(), klek = sel == KLEK, page = punto_ui_page();
    int32_t bar = -1;
    uint32_t count = st == PT_COUNT ? cin_left : st == PT_WAIT ? (punto.wait + 3u) / 4u : 0u, all = pu.rec_down == 2u && punto_first() < NLOOP;
    const ploop_t *l = &punto.loop[klek ? 0u : sel];
    const char *what = NAME[st];
    char b[24], v[4][8] = {"", "", "", ""};
    /* what the selected track is doing, and how far the Punto is, in quarters */
    if (klek && !punto.lcm) what = "ATTENDE";
    else if (st == PT_PLAY && !song.playing) what = "FERMO";
    else if (st == PT_PLAY && (punto.hand >> sel) & 1u) what = "A MANO";
    else if (st == PT_PLAY && punto.cut) what = punto_held() ? "TAGLIO" : "RIENTRO";
    if (page == PU_FX) {
        int32_t fx = punch.req >= 0 ? punch.req : punch.cur;
        what = fx < 0 ? "EFFETTI" : punch_needs_ring(fx) && punch_memory_failed ? "MANCA MEMORIA" : PUNCH_NAME[fx];
    }
    if (pu.kk > 1u && pu.kk != PU_SOUND && page < PU_CHAR) pu.kk = 0;
    if (pu.kk == PU_SOUND && page == PU_FX) what = PUNTO_SOUND[sel][pu.sound[sel] - 1u].name;
    else if (pu.kk == PU_SOUND) {
        str_cpy(b, klek ? "KIT " : sel == 0 ? "BASSO " : sel == 1u ? "LEAD " : "SPECIAL ", sizeof b);
        fmt_int(b + str_len(b), pu.sound[sel]);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)punto_sounds(sel));
        what = b;
    } else if (pu.kk == 1u) what = "KLEKINESS";
    else if (pu.kk) what = page == PU_CHAR ? h1_desc(&trk[sel], pu.kk - 1u)->label : FULL[page - PU_EDIT][pu.kk - 2u];
    if (punto_sel(sel) && !pu.kk) what = "+1/4 TONO";
    if (pu.save_down == 1u || pu.say) what = pu.say ? pu.say : "SALVO";
    if (all) {
        str_cpy(b, "CANCELLO TUTTO: ", sizeof b);
        fmt_int(b + 16, (int32_t)(clamp((int32_t)(PU_ALL_MS + 999u - (fm1_ms - pu.rec_ms)), 0, PU_ALL_MS) / 1000));
        what = b;
    }
    cv_begin(240, 24, PU_BG);
    cv_text(8, 1, TY_TX, what, PU_INK);
    if (pu.deny) punto_ui_lamp(PU_YELLOW);
    else if ((st == PT_REC || st == PT_DUB) && !pu.kk && (fm1_ms / 250u) & 1u) punto_ui_lamp(PU_RED);
    if (page == PU_SEQ && !klek && (st == PT_EMPTY || st == PT_PLAY) && !all && !pu.say && pu.kk != 1u && pu.kk != PU_SOUND && !punto_sel(sel) && pu.save_down != 1u) {
        uint32_t s = punto_ui_every(sel);        /* before it is recorded: what this length does to the Punto */
        str_cpy(b, "PUNTO OGNI ", sizeof b);
        if (s < 60u) { fmt_int(b + 11, (int32_t)s); str_cpy(b + str_len(b), "s", 2); }
        else {
            fmt_int(b + 11, (int32_t)(s / 60u));
            str_cpy(b + str_len(b), s % 60u < 10u ? ":0" : ":", 3);
            fmt_int(b + str_len(b), (int32_t)(s % 60u));
        }
        /* (a long state and minutes: without the first word) */
        cv_text_r(232, 3, TY_LB, b + (text_w(TY_TX, what) + text_w(TY_LB, b) > 218 ? 6 : 0), PU_MID, PU_BG);
    } else if (song.playing && left && st != PT_WAIT && !all && !pu.say && pu.kk < 2u) {
        str_cpy(b, "PUNTO ", sizeof b);
        fmt_int(b + 6, (int32_t)left);
        cv_text_r(232, 1, TY_TX, b, PU_MID, PU_BG);
    }
    cv_blit(0, 6);
    if (!punto_ui_map(page)) {
    /* its length, large; in its place what is left before its start, Klek's groups, or the Klekiness just turned */
    if (pu.kk == 1u) { fmt_int(b, punto.klekiness); bar = punto.klekiness; }
    else if (pu.kk == PU_SOUND) str_cpy(b, PUNTO_SOUND[sel][pu.sound[sel] - 1u].name, sizeof b);
    else if (pu.kk) bar = punto_ui_value(page, pu.kk - 2u, b);
    else if (count) { fmt_int(b, (int32_t)count); bar = st == PT_COUNT ? (int32_t)count * 25 : (int32_t)(punto.wait < 16u ? punto.wait : 16u) * 100 / 16; }   /* (.. and it runs out) */
    else if (klek) punto_ui_groups(b, song.playing ? punto.turn : punto.storto);
    else {
        k = st == PT_EMPTY ? punto_fit(sel) : l->bars;
        punto_ui_len(b, l);
        if (k > 1u) { str_cpy(b + str_len(b), " x", 3); fmt_int(b + str_len(b), (int32_t)k); }
    }
    cv_begin(240, 60, PU_BG);
    {
        const aafont_t *f = text_w(TY_HR, b) <= 228 ? TY_HR : text_w(TY_VL, b) <= 228 ? TY_VL : TY_TX;
        cv_text_c(120, f == TY_HR ? 4 : f == TY_VL ? 14 : 18, f, b, PU_INK, PU_BG);
    }
    if (bar >= 0) {
        cv_rect(20, 55, 200, 4, PU_LOW);
        cv_rect(20, 55, bar * 2, 4, PU_INK);
    }
    cv_blit(0, 38);
    for (k = 0; k <= KLEK; k++) punto_ui_track(k);
    }
    /* the four knobs; gray: not now */
    if (page >= PU_CHAR)
        for (k = 0; k < 4u; k++) punto_ui_value(page, k, v[k]);
    else if (page == PU_HOME)
        for (k = 0; k <= KLEK; k++) fmt_int(v[k], trk[k].p[P_LEVEL]);
    else if (page == PU_GLO) {
        fmt_int(v[0], punto.lights + 1);
        fmt_int(v[1], punto.swing);
        if (punto_key > 0) v[2][0] = '+';
        fmt_int(v[2] + (punto_key > 0), punto_key);
        fmt_int(v[3], song.g[G_BPM]);
    }
    else {
        fmt_int(v[3], (int32_t)(st == PT_EMPTY ? punto_fit(sel) : l->bars));
        fmt_int(v[1], l->len);
        str_cpy(v[2], PU_BEAT[l->div], 8);
    }
    cv_begin(240, 40, PU_BG);
    cv_rect(0, 0, 240, 1, PU_LOW);
    if (page == PU_SEQ && klek)
        cv_text_c(120, 12, TY_LB, "conta il primo giro", PU_MID, PU_BG);
    else {
        int32_t at[4];
        for (k = 0; k < 4u; k++) at[k] = AT[page][k];
        if (page == PU_CHAR) punto_ui_apart(h1_desc(&trk[sel], 1), at);
        for (k = 0; k < 4u; k++) {
            int lock = page == PU_SEQ && k == 3u && !punto_ui_bars_free(), off = lock || (page == PU_SEQ && ((k == 1u && st != PT_EMPTY && st != PT_PLAY) || (k == 2u && st != PT_EMPTY)));
            cv_text_c(at[k], 4, TY_LB, page == PU_CHAR ? h1_desc(&trk[sel], k + 1u)->label : LABEL[page][k], PU_MID, PU_BG);
            cv_text_c(at[k] - (lock ? 7 : 0), 21, TY_LB, v[k], off ? PU_MID : PU_INK, PU_BG);
            if (lock) {                          /* a padlock */
                cv_rect(at[k] + 5, 22, 7, 7, PU_INK);
                cv_rect(at[k] + 7, 24, 3, 5, PU_BG);
                cv_rect(at[k] + 3, 28, 11, 8, PU_INK);
            }
        }
    }
    cv_blit(0, 200);
}

static PU_APART void punto_ui_draw(void)
{
    if (punto_ui_melodee()) {
        /* the two of Melodee's screens there are, called here and not through ui_draw: so the rest of its UI, never
         * shown, is not in the firmware */
        gfx_frame(1);
        if (boot_work.state == 4u && RES_OK()) { boot_work.state = 0; ui.force = 1; }
        scrn.idle = fm1_ms;
        if (!pu.taken) {
            lcd_fill(0, 0, 240, 240, T_BG);
            ui.force = 1;
        }
        pu.taken = 1;
        if (boot_work.state) { if (ui.force) boot_work_draw(); ui.force = 0; }
        else if (ui.uboot && scr_frame()) draw_uboot();
        gfx_frame(0);
        return;
    }
    if (!scr_frame()) return;
    if (pu.taken || ui.force) { pu.taken = ui.force = 0; pu.force = 1; }
    if (pu.force) {
        lcd_fill(0, 0, 240, 240, PU_BG);
        pu.force = pu.map = 0;
    }
    punto_ui_frame();
    scr_shown();
}
