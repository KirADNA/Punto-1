/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: buttons, knobs, lights and the screen for the loops (punto.c). It takes the place of
 * Melodee's UI in the main loop; only its maintenance screens (boot work, the UBOOT countdown) are still Melodee's.
 *   SELECT  the track the keys and the buttons below belong to: loop 1, 2, 3 or Klek. While adding notes it ends that; a first take holds it
 *   ALGORITHM  Klekiness, 0..100         PRESETS  the selected track's sound (punto_sounds.h)
 *   REC     record, pass after pass, until REC again or another page; an empty loop's first pass is as long as was
 *           chosen, and the notes of the next ones are added. Held 1.5 s: clear the loop, 5 s: all of them.
 *           A red dot blinks while recording; on Klek: "NO REC"
 *   PLAY    start (on the press) / stop (on the release), all the loops; held 0.6 s: SONG on, off (punto_song.c), and
 *           what plays goes on
 *           OCT- OCT+  the keys' octave, both: back to 0
 *   ARP     held: the Taglio, only the first loop sounds; let go: the others come back one at a time
 *   SEL     held: what the selected loop plays, by hand or by itself, begins a quarter tone higher; never Klek
 *   ENV     Mantra on, off: on, the loops drift from what was recorded and are back at the Punto (punto_mantra.c)
 *   LFO     Storto: from his next bar Klek's groups move, one more turn at each tap, then as they were (klek_groups)
 *   SAVE    the song's blocks. KNOB 1 which one: stopped it opens at once, playing it is only looked at; KNOB 2 how many
 *           Punti it lasts in SONG (how long that is: at the top), KNOB 3 the Klekiness it begins with, KNOB 4 whether
 *           SONG plays it. After the last, a new one: KNOB 3 empty or a copy
 *           SAVE again, playing: the block looked at begins at the next Punto, or not after all; on the new one: made
 *           held 1 s, stopped: everything saved, for the next power-on (punto_save.c)
 *   HOME    KNOB 1..3 the loops' volumes, KNOB 4 Klek's; again, and nothing says so: KNOB 4 a toy (punto_draw.c)
 *   SEQ     KNOB 4 the bars, 1 2 4 8, while there is no other loop; then a padlock: the others' follow (punto_fit)
 *           KNOB 1 the loop's scale, while it is empty: every key is its next note (punto_scale)
 *           KNOB 2 the selected loop's beats a bar (not while recording), KNOB 3 what a beat lasts, 1/4 1/8 1/16
 *           (only while the loop is empty). SEQ again: NOTES, the loop note by note (punto_notes.c). At the top right: how often the Punto comes, or would with this loop
 *   GLO     KNOB 1 the grid the loops are heard on: OFF as they were played (punto_quant_on), KNOB 2 the swing, KNOB 3 the key,
 *           the note where C was, from the G below to the F# above, for the loops and the keyboard, KNOB 4 the tempo
 *           GLO again: KNOB 1 the theme, KNOB 2 the toy, KNOB 3 the lights: OFF, ACTIVE (the keyboard, and the buttons that
 *           are doing something), ON (all of them); again: the credits
 *           held 0.6 s: what is left in the battery, and the page stays the one it was
 *   A MIDI controller: its keys play the selected track, its pads (channel 10) Klek; its eight knobs are MASTER, SELECT,
 *           PRESETS, ALGORITHM and KNOB 1..4 (midi_knobs.c)
 *   EDIT    the selected track: the four knobs of its sound's own (punto_own.h; not Klek's kits); again: filter, resonance,
 *           attack, release; again: fuzz, delay, reverb, chorus
 *   FX      held: the keys are effects on the whole mix (punch.c), each while it is down; tapped: they stay so until
 *           the next tap or another page. The knobs: the delay's time and repeats, the reverb's size (ROOM) and tone
 * EDIT's pages show the sound in place of the tracks (punto_draw.c).
 * The screen, from the top: SONG and the block that plays, what is on (the quarter tone, Mantra, Storto, Taglio: in the
 * order of their buttons) and, for a moment, what was just
 * done, turned or chosen; the selected track's time (in EDIT its number and name) and what it does, the Punto coming, the four tracks, the four knobs */
/* not inlined into the main loop: its frame lies under the longest calls there are (tools/stack_budget.py) */
#define PU_APART __attribute__((noinline))
/* the theme's colours (punto_theme) */
static struct { uint16_t bg, ink, acc, mid, low, off; } pc;
#define PU_BG pc.bg
#define PU_INK pc.ink
#define PU_ACC pc.acc                             /* the Punto, what is selected, what is on */
#define PU_MID pc.mid
#define PU_LOW pc.low
#define PU_OFF pc.off                             /* an icon that is off */
#define PU_RED 0xF800u
#ifndef PUNTO_VERSION
#define PUNTO_VERSION "v0.6.1"
#endif
#define PU_HOLD_MS 1500u
#define PU_ALL_MS 5000u
#define PU_DENY_MS 700u
#define PU_KK_MS 1200u
#define PU_TAP_MS 400u
#define PU_SAVE_MS 1000u                         /* SAVE held: everything saved */
#define PU_SAY_MS 1500u
#define PU_BATT_MS 600u                          /* GLO held: the battery */
#define PU_SONG_MS 600u                          /* PLAY held: SONG */
#define PU_SAY_W 120                             /* the room for a notice, at the icons' right */
#define PU_SOUND 9u                              /* pu.kk: a sound chosen */
enum { PU_HOME, PU_SEQ, PU_GLO, PU_LOOK, PU_PLAY, PU_SONG, PU_NOTES, PU_CHAR, PU_EDIT, PU_EDIT2, PU_FX, PU_CRED };
static struct {
    uint32_t rec_ms, kk_ms, fx_ms;
    uint8_t rec_down, deny, kk;                  /* REC is down, 2: the loop is cleared, all next; REC on Klek; a knob turned: its value is shown large, 1.. */
    uint8_t map, map_full;                       /* the effects' keyboard is on the screen; drawn without memory */
    int8_t map_fx;                               /* .. with this one playing */
    uint8_t fx_down, fx_lock;                    /* FX is down, 2: and has been used; the keys stay effects */
    uint32_t top, top_text, line;                /* what the icons' and the Punto's lines show: drawn when it changes; 0: anew */
    uint8_t force, page, taken;                  /* PU_*; taken: Melodee's screen was up */
    uint8_t was_page;                            /* the one on the screen, FX included, at the last look */
    uint8_t save_down;                           /* SAVE is down, 2: and has done it */
    uint8_t glo_down, glo_page, glo_lock;        /* GLO is down, 2: and shows the battery; the page and FX lock it found */
    uint8_t play_down;                           /* PLAY is down, 2: and has started, 3: and has switched SONG */
    uint8_t frame, frame_cur;                    /* the block looked at (psong.n: a new one); the one that played then */
    uint8_t new_punti, new_empty;                /* .. what a new one will be */
    uint32_t save_ms, say_ms, glo_ms, play_ms;
    const char *say;                             /* what became of it */
    uint8_t theme;                               /* 1..: PU_THEME's on the screen */
    uint8_t intro;                               /* the power-on's dots: 0 to come, 1 now, 2 done */
    uint32_t intro_ms, hit_ms;                   /* .. since; the Punto came */
    int32_t cred, cred_at, cred_max;             /* the credits: scrolled to, 1 + as drawn, at most */
    uint8_t hit;
    uint8_t sound[NPART];                        /* 1..: PUNTO_SOUND's; 0: none loaded yet */
} pu = {.force = 1, .new_punti = 1};

#include "punto_save.c"
#include "punto_draw.c"
static int punto_ui_melodee(void) { return boot_work.state || ui.uboot; }
static const char *const PU_QUANT[PQ_N] = {"OFF", "1/16", "1/8", "1/16T", "1/8T"};
static const uint8_t PU_LOOK_X[3] = {12, 86, 177};
static const char *const PU_LIGHTS[] = {"OFF", "ACTIVE", "ON"};       /* PL_* */
static const char *const PU_BEAT[] = {"1/4", "1/8", "1/16"};
static int punto_ui_bars_free(void)              /* the selected loop's bars can be chosen now */
{
    return song.sel < NLOOP && punto_alone(song.sel) && (punto.loop[song.sel].state == PT_EMPTY || punto.loop[song.sel].state == PT_PLAY);
}

static void punto_ui_knob(uint32_t role, int32_t s, int16_t *v, const param_desc_t *d)
{
    if (s) *v = (int16_t)punto_turn(role, s, *v, d->min, d->max, d->max - d->min);
}
/* EDIT's and FX's knobs: 0..100, the delay's time apart */
static void punto_ui_byte(uint32_t role, int32_t s, volatile uint8_t *v, int32_t max)
{
    if (!s) return;
    *v = (uint8_t)punto_turn(role, s, *v, 0, max, max);
    pu.kk = (uint8_t)(2u + role - EN_K1);
    pu.kk_ms = fm1_ms;
}
static int punto_ui_character(void) { return punto_own_of(song.sel) != PO_NONE; }      /* (SOUND: all but Klek's kits) */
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
static const char *punto_ui_number(const char *what, uint32_t n)     /* "MASTER 80" */
{
    static char say[16];
    str_cpy(say, what, sizeof say);
    fmt_int(say + str_len(say), (int32_t)n);
    return say;
}
static char *punto_ui_block(const char *what, uint32_t n)     /* "NEXT: E" */
{
    static char say[16];
    uint32_t i = str_len(what);
    str_cpy(say, what, sizeof say);
    say[i] = (char)('A' + n); say[i + 1u] = 0;
    return say;
}
static void punto_ui_tell(const char *say) { pu.say = say; pu.say_ms = fm1_ms; }
static void punto_ui_secs(char *b, uint32_t s);
#include "punto_notes.c"
/* the SONG page's knobs */
static void punto_ui_song_knobs(const int32_t *s)
{
    uint32_t n = pu.frame, k, on = 0;
    if (s[EN_K1]) {
        n = (uint32_t)punto_turn(EN_K1, s[EN_K1], (int32_t)n, 0, (int32_t)(psong.n < NBLOCK ? psong.n : NBLOCK - 1u), 0);
        if (song.playing || n >= psong.n || punto_song_open(n)) pu.frame = (uint8_t)n;
        if (!song.playing) pu.frame_cur = psong.cur;
    }
    n = pu.frame;
    if (s[EN_K2]) {
        volatile uint8_t *v = n < psong.n ? &psong.b[n].punti : &pu.new_punti;
        *v = (uint8_t)punto_turn(EN_K2, s[EN_K2], *v, 1, 99, 98);
        k = n < psong.n ? punto_song_lcm(n) : 0u;
        if (k) {                                 /* "B: 1:30" */
            char *say = punto_ui_block("", n);
            k = (k * *v * 15u + (uint32_t)song.g[G_BPM] / 2u) / (uint32_t)song.g[G_BPM];
            say[1] = ':'; say[2] = ' ';
            punto_ui_secs(say + 3, k < 5999u ? k : 5999u);
            punto_ui_tell(say);
        }
    }
    if (s[EN_K3] && n >= psong.n) pu.new_empty = s[EN_K3] < 0;
    else if (s[EN_K3]) {
        psong.b[n].klek = (uint8_t)punto_turn(EN_K3, s[EN_K3], psong.b[n].klek, 0, 100, 100);
        if (n == psong.cur) punto.klekiness = psong.b[n].klek;
    }
    if (s[EN_K4] && n < psong.n) {
        for (k = 0; k < psong.n; k++) on += !psong.b[k].off;
        if (s[EN_K4] > 0) psong.b[n].off = 0;
        else if (!psong.b[n].off && on < 2u) punto_ui_tell("LAST ACTIVE");
        else psong.b[n].off = 1;
    }
}
/* SAVE tapped on the SONG page */
static void punto_ui_song_tap(void)
{
    static const char *const SAY[] = {0, "MEMORY FULL", "RECORDING"};
    uint32_t n = pu.frame, r;
    if (n >= psong.n) {
        r = punto_song_add(!pu.new_empty, pu.new_punti);
        if (r) { punto_ui_tell(SAY[r]); return; }
        if (!song.playing) (void)punto_song_open(n);
        pu.new_punti = 1; pu.new_empty = 0;
        punto_ui_tell(punto_ui_block("NEW: ", n));
    } else if (!song.playing) punto_ui_tell("HOLD SAVE");
    else if (n == psong.cur || n == psong.next) {
        if (psong.next < psong.n) punto_ui_tell(punto_ui_block("STAY: ", psong.cur));
        psong.next = PB_NONE;
    } else if (!punto_song_lcm(n)) punto_ui_tell("EMPTY BLOCK");
    else { psong.next = (uint8_t)n; punto_ui_tell(punto_ui_block("NEXT: ", n)); }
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
    pu.say = f == NLOOP ? "NEEDS A LOOP" : "TOO SHORT";
    pu.say_ms = fm1_ms;
    if (!n) return;
    turn = punto.storto >= n ? 0u : punto.storto + 1u;
    punto.storto = (uint8_t)turn;
    str_cpy(say, turn ? "STORTO " : "DRITTO ", sizeof say);
    punto_ui_groups(say + 7, turn);
    if (say[7] == 'K') {                         /* (too many to write) */
        say[turn ? 7 : 6] = 0;
        if (turn) { fmt_int(say + 7, (int32_t)turn); str_cpy(say + str_len(say), "/", 2); fmt_int(say + str_len(say), (int32_t)n); }
    }
    if (text_w(TY_LB, say) > PU_SAY_W) {         /* (long: the groups say it, or the word does) */
        if (turn) pu.say = say + 7; else { say[6] = 0; pu.say = say; }
    } else pu.say = say;
}
/* the battery as Melodee measures it: three steps, there is no finer scale to trust. On USB: the cable feeds it */
static const char *punto_ui_battery(void)
{
    static char say[12] = "BATTERY 0/3";
    if (usb.config && !usb.suspended) return "USB POWER";
    if (!song.batt_raw) return "BATTERY ?";
    say[8] = (char)('0' + batt_level());
    return say;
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
    if ((pressed || notes) && pu.intro < 2u) { pu.intro = 2; pu.force = 1; if (pu.page == PU_HOME) pressed &= ~(1u << panel.btn[B_HOME]); }     /* (HOME: that is where it goes) */
    if (scr_input(pressed, notes)) return;
    for (k = 0; k < NE; k++) s[k] = panel_enc(k);
    panel_moved = 0;
    if (midi_master_said) { midi_master_said = 0; punto_ui_tell(punto_ui_number("MASTER ", (midi_master_volume * 100u + 63u) / 127u)); }
    /* the block that will come, ready beforehand; the frame goes with the one that plays, unless it is elsewhere */
    for (k = 0; k < NLOOP; k++) pattern_prepare(k, punto_song_ahead());
    if (pu.frame == pu.frame_cur || (!song.playing && pu.frame < psong.n)) pu.frame = psong.cur;
    pu.frame_cur = psong.cur;
    for (k = 0; k < NPART; k++) if (!pu.sound[k]) punto_ui_sound(k, 0);
    for (k = 0; k < NLOOP; k++) if (punto.loop[k].state == PT_EMPTY && trk[k].p[P_QUANT] != Q_ALL) punto_scale_set(k, PUNTO_SCALE_NEW);
    if (s[EN_PRESET]) {
        uint32_t was = pu.sound[song.sel] - 1u, now = (uint32_t)punto_turn(EN_PRESET, s[EN_PRESET], (int32_t)was, 0, (int32_t)punto_sounds(song.sel) - 1, 0);
        if (now != was) punto_ui_sound(song.sel, now);
        pu.kk = PU_SOUND;
        pu.kk_ms = fm1_ms;
    }
    k = punto_busy();
    if (s[EN_SELECT] && (k == NLOOP || punto.loop[k].state == PT_DUB)) {
        song.sel = (uint8_t)punto_turn(EN_SELECT, s[EN_SELECT], song.sel, 0, KLEK, 0);
        pu.rec_down = 0;                         /* (REC still held was for the other one: it clears nothing here) */
    }
    if (s[EN_ALGO]) {
        punto.klekiness = (uint8_t)punto_turn(EN_ALGO, s[EN_ALGO], punto.klekiness, 0, 100, 100);
        pu.kk = 1;
        pu.kk_ms = fm1_ms;
    }
    if (fm1_ms - pu.kk_ms >= PU_KK_MS) pu.kk = 0;
    page = pu.page;
    if ((pressed >> panel.btn[B_GLO]) & 1u) { pu.glo_down = 1; pu.glo_ms = fm1_ms; pu.glo_page = pu.page; pu.glo_lock = pu.fx_lock; }
    if ((pressed >> panel.btn[B_HOME]) & 1u) page = page == PU_HOME && !pu.fx_lock ? PU_PLAY : PU_HOME;
    if ((pressed >> panel.btn[B_SEQ]) & 1u) { page = page == PU_SEQ && !pu.fx_lock ? PU_NOTES : PU_SEQ; pn.on = 0; }
    if ((pressed >> panel.btn[B_GLO]) & 1u) page = pu.fx_lock ? PU_GLO : page == PU_GLO ? PU_LOOK : page == PU_LOOK ? PU_CRED : PU_GLO;
    if ((pressed >> panel.btn[B_EDIT]) & 1u) page = page == PU_CHAR && punto_ui_character() ? PU_EDIT : page == PU_CHAR || page == PU_EDIT ? PU_EDIT2 : punto_ui_character() ? PU_CHAR : PU_EDIT;
    if (pressed & (1u << panel.btn[B_HOME] | 1u << panel.btn[B_SEQ] | 1u << panel.btn[B_GLO] | 1u << panel.btn[B_EDIT])) {
        pu.page = (uint8_t)page;
        pu.fx_lock = pu.kk = 0;
        pu.cred = 0;
    }
    if (!((fm1_in.buttons >> panel.btn[B_GLO]) & 1u) || (pu.glo_down == 1u && (pressed & ~(1u << panel.btn[B_GLO]) || s[EN_K1] || s[EN_K2] || s[EN_K3] || s[EN_K4])))
        pu.glo_down = 0;                         /* (a knob turned meanwhile: it is the page that is wanted) */
    if (pu.glo_down == 1u && fm1_ms - pu.glo_ms >= PU_BATT_MS) {
        pu.glo_down = 2;
        if (pu.glo_page != PU_CRED) { pu.page = pu.glo_page; pu.fx_lock = pu.glo_lock; }     /* (the credits have no line for it) */
    }
    if (pu.glo_down == 2u) { pu.say = punto_ui_battery(); pu.say_ms = fm1_ms; }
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
            uint8_t v = (uint8_t)punto_own(song.sel, k), was = v;
            if (!s[EN_K1 + k] || !punto_own_works(song.sel, k)) continue;
            punto_ui_byte(EN_K1 + k, s[EN_K1 + k], &v, (int32_t)punto_own_max(song.sel, k));
            if (v != was) punto_own_set(song.sel, k, v);
        }
    } else if (page == PU_HOME || page == PU_PLAY) {
        for (k = 0; k < (page == PU_HOME ? NPART : KLEK); k++) punto_ui_knob(EN_K1 + k, s[EN_K1 + k], &trk[k].p[P_LEVEL], &TP[P_LEVEL]);
    } else if (page == PU_GLO) {
        if (s[EN_K1]) punto.quant = (uint8_t)punto_turn(EN_K1, s[EN_K1], punto.quant, PQ_OFF, PQ_N - 1, 0);
        if (s[EN_K2]) punto.swing = (uint8_t)punto_turn(EN_K2, s[EN_K2], punto.swing, 0, 100, 100);
        if (s[EN_K3]) punto_key = (int8_t)punto_turn(EN_K3, s[EN_K3], punto_key, PK_LOW, PK_HIGH, 0);
        punto_ui_knob(EN_K4, s[EN_K4], &song.g[G_BPM], &GP[G_BPM]);
    } else if (page == PU_LOOK) {
        if (s[EN_K1]) punto.theme = (uint8_t)punto_turn(EN_K1, s[EN_K1], punto.theme, 0, (int32_t)NELEM(PU_THEME) - 1, 0);
        if (s[EN_K2]) punto.toy = (uint8_t)punto_turn(EN_K2, s[EN_K2], punto.toy, 0, (int32_t)NELEM(PU_TOY) - 1, 0);
        if (s[EN_K3]) punto.lights = (uint8_t)punto_turn(EN_K3, s[EN_K3], punto.lights, PL_OFF, PL_ON, 0);
    } else if (page == PU_SONG) punto_ui_song_knobs(s);
    else if (page == PU_NOTES) { for (k = EN_K1; k <= EN_K4; k++) s[k] = punto_clicks(k, s[k]); punto_notes_knobs(s); }
    else if (page == PU_CRED) pu.cred = clamp(pu.cred + punto_clicks(EN_K1, s[EN_K1]) * 26, 0, pu.cred_max);
    else if (song.sel < NLOOP) {
        l = &punto.loop[song.sel];
        if (s[EN_K1]) {
            uint32_t n = punto_scale_at((uint32_t)punto_turn(EN_K1, s[EN_K1], (int32_t)punto_scale_place(punto_scale(song.sel)), 0, (int32_t)PUNTO_SCALES - 1, 0));
            if (l->state == PT_EMPTY) punto_scale_set(song.sel, n);
            pu.say = l->state == PT_EMPTY ? PUNTO_SCALE[n].full : "SCALE LOCKED";
            pu.say_ms = fm1_ms;
        }
        if (s[EN_K2] && (l->state == PT_EMPTY || l->state == PT_PLAY)) {
            /* the bars the player chose stay; the ones that follow follow */
            int32_t most = punto_lead() == NLOOP || punto_lead() == song.sel ? (int32_t)NSTEP / clamp(l->bars, 1, 8) : (int32_t)NSTEP;
            int32_t n = midi_panel_mask & (1u << EN_K2) ? punto_turn(EN_K2, s[EN_K2], l->len, 1, most, 0) : l->len + accel(EN_K2, s[EN_K2], NSTEP - 1);
            if (n > most && most < (int32_t)NSTEP) pu.say = "MAX 64 BEATS", pu.say_ms = fm1_ms;
            l->len = (uint8_t)clamp(n, 1, most);
        }
        if (s[EN_K3] && l->state == PT_EMPTY)
            l->div = (uint8_t)punto_turn(EN_K3, s[EN_K3], l->div, 0, 2, 0);
        if (s[EN_K4]) {
            int32_t n = l->bars, at = 0;
            while (at < 3 && 1 << at < n) at++;
            if (!punto_ui_bars_free()) pu.say = "BARS LOCKED", pu.say_ms = fm1_ms;
            else {
                n = 1 << punto_turn(EN_K4, s[EN_K4], at, 0, 3, 0);
                while (n > 1 && n * l->len > (int32_t)NSTEP) { n /= 2; pu.say = "MAX 64 BEATS"; pu.say_ms = fm1_ms; }
                l->bars = (uint8_t)n;
            }
        }
    }
    if (page == PU_PLAY && s[EN_K4]) punto_toy_turn(punto_clicks(EN_K4, s[EN_K4]));
    rec = (fm1_in.buttons >> panel.btn[B_REC]) & 1u;
    if ((pressed >> panel.btn[B_REC]) & 1u) {
        punto.req = PTQ_REC;                     /* on the press */
        pu.rec_ms = fm1_ms;
        pu.rec_down = 1;
        pu.deny = song.sel == KLEK;
    }
    if ((pressed >> panel.btn[B_PLAY]) & 1u) {
        pu.play_down = 1;
        pu.play_ms = fm1_ms;
        if (!song.playing) {
            if (psong.on && !punto.lcm) (void)punto_song_open(punto_song_after());     /* (SONG never waits on an empty one) */
            punto.req = PTQ_PLAY;
            pu.play_down = 2;
        }
    }
    if (!((fm1_in.buttons >> panel.btn[B_PLAY]) & 1u)) {
        if (pu.play_down == 1u && song.playing) punto.req = PTQ_PLAY;
        pu.play_down = 0;
    } else if (pu.play_down && pu.play_down < 3u && fm1_ms - pu.play_ms >= PU_SONG_MS) {
        pu.play_down = 3;
        psong.round = 0;
        psong.on ^= 1u;
        punto_ui_tell(psong.on ? "SONG ON" : "SONG OFF");
    }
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
    if (pu.save_down == 1u && !((fm1_in.buttons >> panel.btn[B_SAVE]) & 1u)) {       /* (a tap) */
        if (punto_ui_page() == PU_SONG) punto_ui_song_tap();
        else { pu.page = PU_SONG; pu.fx_lock = pu.kk = 0; pu.frame = pu.frame_cur = psong.cur; }
    }
    if (!((fm1_in.buttons >> panel.btn[B_SAVE]) & 1u)) pu.save_down = 0;
    else if (pu.save_down == 1u && fm1_ms - pu.save_ms >= PU_SAVE_MS) {
        static const char *const SAY[] = {"SAVED", "STOP TO SAVE", "NOT SAVED", "MEMORY FULL"};
        pu.save_down = 2;
        pu.say = SAY[punto_save()];
        pu.say_ms = fm1_ms;
    }
    if ((pressed >> panel.btn[B_ENV]) & 1u) {
        punto.mantra ^= 1u;
        pu.say = punto.mantra ? "MANTRA" : "MANTRA OFF";
        pu.say_ms = fm1_ms;
    }
    if ((pressed >> panel.btn[B_SCL]) & 1u && song.sel < NLOOP) { pu.say = "+1/4 TONE"; pu.say_ms = fm1_ms; }
    if ((pressed >> panel.btn[B_LFO]) & 1u) {
        punto_ui_storto();
    }
    if (pu.was_page != punto_ui_page()) {        /* another page: the take ends, as with REC */
        pu.was_page = (uint8_t)punto_ui_page();
        if (!punto.req) punto.req = PTQ_STOP;
    }
    if (recording_full || pattern_full) { recording_full = pattern_full = 0; pu.say = "MEMORY FULL"; pu.say_ms = fm1_ms; }   /* (a note played was not kept) */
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
    static const uint8_t LED[] = {B_HOME, B_SEQ, B_GLO, B_GLO, B_HOME, B_SAVE, B_SEQ, B_EDIT, B_EDIT, B_EDIT, B_FX, B_GLO};
    static uint8_t ready;
    uint8_t nl[FM1_NCOL] = {0}, dark[FM1_NCOL] = {0};       /* lit; blinking, and now dark */
    uint32_t k, st = punto_ui_state(), blink = (fm1_ms / 250u) & 1u;
    int32_t o = *octave_control();
    if (!ready) { led_pos_init(); ready = 1; }
    led_put(nl, panel.btn[B_REC], st == PT_REC || st == PT_DUB || (pu.deny && (fm1_ms / 100u) & 1u) || ((st == PT_COUNT || st == PT_WAIT) && blink));
    led_put(nl, panel.btn[B_ARP], punto_held() || (punto.cut && blink));
    led_put(nl, panel.btn[B_SCL], punto_sel(song.sel));
    led_put(nl, panel.btn[B_ENV], !punto.mantra && song.playing && punto.drift ? (int)blink : punto.mantra);   /* (blinks until all are as recorded) */
    led_put(nl, panel.btn[B_LFO], song.playing && punto.storto != punto.turn ? (int)blink : punto.storto != 0);   /* (blinks up to the bar) */
    if (pu.save_down) led_put(nl, panel.btn[B_SAVE], 1);
    led_put(nl, panel.btn[LED[punto_ui_page()]], 1);
    led_put(nl, panel.btn[B_PLAY], song.playing != 0);
    led_put(nl, panel.btn[B_OCTDN], o < 0);
    led_put(nl, panel.btn[B_OCTUP], o > 0);
    for (k = 0; k < 27u; k++) led_put(nl, 14u + k, 1);
    led_put(dark, panel.btn[B_REC], ((st == PT_COUNT || st == PT_WAIT) && !blink) || (pu.deny && !((fm1_ms / 100u) & 1u)));
    led_put(dark, panel.btn[B_ARP], punto.cut && !punto_held() && !blink);
    led_put(dark, panel.btn[B_ENV], !punto.mantra && song.playing && punto.drift && !blink);
    led_put(dark, panel.btn[B_LFO], song.playing && punto.storto != punto.turn && !blink);
    if (punto.lights == PL_ON) for (k = 0; k < NELEM(USED); k++) led_put(nl, panel.btn[USED[k]], !led_get(dark, panel.btn[USED[k]]));
    for (k = 0; k < FM1_NCOL; k++) {             /* one brightness, all of it */
        fm1_led_dim[0][k] = fm1_led_dim[1][k] = fm1_led_dim[2][k] = 0;
        fm1_led[k] = punto.lights == PL_OFF ? 0u : nl[k];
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

/* the small drawings: is (x, y), in 1/8 px from the middle, inked? */
enum { PG_STORTO, PG_MANTRA, PG_CUT, PG_QUARTER, PG_NOTE, PG_PLAY, PG_STOP, PG_LIVE, PG_EMPTY, PG_WAIT };
static int punto_ui_at(int32_t x, int32_t y, int32_t r) { return x * x + y * y <= r * r; }
static int punto_ui_ink(uint32_t what, uint32_t on, int32_t x, int32_t y)
{
    int32_t i, s;
    switch (what) {
    case PG_STORTO:                              /* three beats in line; on: the one it is at is out of it */
        for (i = 0; i < 3; i++)
            if (punto_ui_at(x + 72 - i * 72, y - (!on ? 0 : i == (int32_t)(on - 1u) % 3 ? -48 : 32), on ? 29 : 21)) return 1;
        return 0;
    case PG_MANTRA:                              /* a circle; on: it repeats */
        return (punto_ui_at(x, y, 70) && !punto_ui_at(x, y, 57)) || (on && (punto_ui_at(x, y, 15) || (punto_ui_at(x, y, 43) && !punto_ui_at(x, y, 30))));
    case PG_CUT:                                 /* a disc with a line through; on: in two */
        if (!on) return punto_ui_at(x, y, 79) && (!punto_ui_at(x, y, 65) || (x + y <= 9 && x + y >= -9));
        s = x + y > 0 ? 12 : -12;
        return (x + y > 32 || x + y < -32) && punto_ui_at(x - s, y - s, 66);
    case PG_QUARTER:                             /* a quarter of a circle, empty or full */
        if (!punto_ui_at(x, y, 82)) return 0;
        return !punto_ui_at(x, y, 68) || (x >= 0 && y <= 0 && (on || x < 14 || y > -14)) ;
    case PG_NOTE:                                /* a quaver: its head, leaning, the stem, the flag */
        i = ((x + 15) * 115 - (y - 35) * 54) / 128; s = ((x + 15) * 54 + (y - 35) * 115) / 128;
        if (i * i * 484 + s * s * 900 < 435600) return 1;
        if (x >= -2 && x < 13) return y > -72 && y < 34;
        return x >= 13 && x < 39 && y > -72 + (x - 13) * 11 / 8 && y < -38 + (x - 13) * 10 / 8;
    case PG_PLAY: return x >= -28 && x <= 36 && 64 * (y < 0 ? -y : y) <= 36 * (36 - x);
    case PG_STOP: return x >= -28 && x <= 28 && y >= -28 && y <= 28;
    case PG_LIVE:                                /* three fingers */
        for (i = -1; i <= 1; i++) if (x >= i * 28 - 8 && x < i * 28 + 8 && y <= 32 && y >= (i ? -16 : -36)) return 1;
        return 0;
    case PG_WAIT: if (on && punto_ui_at(x, y, 16)) return 1; /* fall through */
    default: return punto_ui_at(x, y, 35) && !punto_ui_at(x, y, 24);
    }
}
static void punto_ui_shape(int32_t cx, int32_t cy, int32_t half, uint32_t what, uint32_t on, uint16_t c)
{
    int32_t x, y, i;
    for (y = -half; y < half; y++)
        for (x = -half; x < half; x++) {
            uint32_t n = 0;
            for (i = 0; i < 16; i++) {
                int32_t u = x * 8 + 1 + 2 * (i & 3), v = y * 8 + 1 + 2 * (i >> 2);
                if (what < PG_NOTE) { u = u * 20 / 17; v = v * 20 / 17; }   /* (the top line's: room for five) */
                n += (uint32_t)punto_ui_ink(what, on, u, v);
            }
            if (n && (uint32_t)(cx + x) < cv_w && (uint32_t)(cy + y) < cv_h) {
                uint16_t *px = &cv_px[(uint32_t)(cy + y) * cv_w + (uint32_t)(cx + x)];
                *px = swap16(mix565(swap16(*px), c, n * 2u));
            }
        }
}
static void punto_ui_secs(char *b, uint32_t secs)        /* "35s", "1:17" */
{
    fmt_int(b, (int32_t)(secs < 60u ? secs : secs / 60u));
    str_cpy(b + str_len(b), secs < 60u ? "s" : secs % 60u < 10u ? ":0" : ":", 3);
    if (secs >= 60u) fmt_int(b + str_len(b), (int32_t)(secs % 60u));
}
/* the Punto coming: dots full one after the other, never half; the quarters left; stopped, how often it comes. Its last
 * quarters pulse; it opens as a disc over the line, from its middle right */
#define PU_DOTS 24u                              /* at most */
/* how many dots from Punto to Punto, and the sixteenths each stands for: one, two, or as many whole quarters as it takes.
 * So they light up in time, evenly, and there are always enough to fill the line */
static uint32_t punto_ui_dots(uint32_t *unit)
{
    uint32_t m = punto.lcm;
    *unit = m <= PU_DOTS ? 1u : m <= PU_DOTS * 2u ? 2u : 4u * ((m + PU_DOTS * 4u - 1u) / (PU_DOTS * 4u));
    return m > 1u ? (m + *unit - 1u) / *unit : PU_DOTS;
}
static int32_t punto_ui_dot_x(uint32_t k, uint32_t dots) { return 10 + (int32_t)((k * 344u / (dots - 1u) + 1u) / 2u); }
static void punto_ui_line(uint32_t secs)
{
    uint32_t run = song.playing && punto.lcm && !cin_left, at = punto.at, left = punto_ui_left(), n = 0, k, len, hit = 0, close = 0, bright = 1, sig, unit, dots = punto_ui_dots(&unit);
    char b[12] = "";
    if (run) {
        k = punto.lcm / 8u;
        hit = at < (k > 4u ? 4u : k < 1u ? 1u : k);
        if (hit && !pu.hit) pu.hit_ms = fm1_ms;
        if (hit) { hit = 1u + (fm1_ms - pu.hit_ms) * 3u / 4u; if (hit > 200u) hit = 200; }
        close = punto.lcm > 32u && left <= 4u;
        bright = !close || !(at & 2u);
        n = 1u + at / unit;
    }
    if (!run) {
        if (secs) punto_ui_secs(b, secs);
    } else fmt_int(b, (int32_t)left);
    pu.hit = hit != 0;
    /* (what is shown itself, not a hash of it: two may have the same one, and the line would stay as it was) */
    sig = 1u << 31 | (hit ? hit : n << 26 | bright << 25 | close << 24 | dots << 19 | ((run ? left : secs) & 0x7FFFFu));
    if (sig == pu.line) return;
    pu.line = sig;
    cv_begin(240, 36, PU_BG);
    if (hit) {
        for (k = 0; k < 36u; k++) {
            int32_t y = (int32_t)k - 18, h = punto_root((int32_t)(hit * hit) > y * y ? (int32_t)(hit * hit) - y * y : 0);
            cv_rect(182 - h, (int32_t)k, 2 * h, 1, PU_ACC);
        }
        if (hit > 130u) cv_text_c(120, 3, TY_VL, "PUNTO", PU_BG, PU_ACC);
    } else {
        for (k = 0; k < dots; k++)               /* two rows, the lower one between */
            cv_disc(punto_ui_dot_x(k, dots), k & 1u ? 25 : 11, k < n ? 10 : 3, k < n ? bright ? PU_ACC : PU_MID : PU_OFF, 0);
        len = str_len(b);
        if (run && len < 3u) cv_text_r(235, 4, TY_VL, b, close ? PU_ACC : PU_MID, PU_BG);
        else cv_text_r(235, len < 4u ? 8 : 10, len < 4u ? TY_TX : TY_LB, b, PU_MID, PU_BG);
    }
    cv_blit(0, 64);
}

/* a track's line: its number, what it is doing, its length, its beats, and where it is; under them its bars, if it has
 * more than one. All the large dots at the left, in the first bar: the Punto.
 * Klek's (K) is the first loop's, with his groups */
static void punto_ui_track(uint32_t k)
{
    uint32_t f = k == KLEK ? punto_first() : k, i, sel = k == song.sel, st = k < NLOOP ? punto.loop[k].state : PT_PLAY, blink = (fm1_ms / 250u) & 1u;
    uint8_t group[KG_MAX];
    int on = f < NLOOP && punto.loop[f].state >= PT_REC, cut = ((punto.cut | punto.hand) >> k) & 1u;
    int live = song.playing && ((punto.hand >> k) & 1u || (st == PT_EMPTY && punto_keys(k)));
    uint16_t ink = sel ? PU_INK : PU_MID, run = sel ? PU_ACC : PU_MID;
    char b[12];
    cv_begin(240, 22, PU_BG);
    if (k == KLEK) str_cpy(b, "K", sizeof b); else fmt_int(b, (int32_t)k + 1);
    if (sel) cv_rrect(6, 1, 18, 21, 4, PU_ACC, PU_BG);
    cv_text_c(15, 3, TY_LB, b, sel ? PU_BG : PU_MID, sel ? PU_ACC : PU_BG);
    if ((st == PT_REC || st == PT_DUB) && blink) cv_disc(33, 11, 9, PU_RED, 0);
    else punto_ui_shape(33, 12, 6, st == PT_REC || st == PT_DUB ? PG_EMPTY : st == PT_WAIT || st == PT_COUNT ? PG_WAIT : live ? PG_LIVE : !on ? PG_EMPTY : song.playing ? PG_PLAY : PG_STOP, blink, ink);
    if (!trk[k].p[P_LEVEL] && st == PT_PLAY) { on = 0; str_cpy(b, "muted", sizeof b); }
    else if (on) punto_ui_len(b, &punto.loop[f]);
    else str_cpy(b, k == KLEK ? "waiting" : "empty", sizeof b);
    cv_text(43, 3, TY_LB, b, ink);
    if (on) {
        uint32_t n = (uint32_t)clamp(punto.loop[f].beats, 1, NSTEP), at = trk[f].seq_idx % n, bars = (uint32_t)trk[f].p[P_SLEN] / n, bar = trk[f].seq_idx / n, last = n > 1u ? n - 1u : 1u;
        for (i = 0; bars > 1u && i < bars; i++)
            cv_rect(86 + (int32_t)(i * 150u / bars), 20, (int32_t)(150u / bars) - 3, 2, song.playing && i == bar ? run : PU_LOW);
        if (n > 24u) cv_rect(93, 11, 134, 2, PU_LOW);           /* (too many for dots) */
        else {
            for (i = 0; i < n; i++) cv_disc(93 + (int32_t)(i * 134u / last), 11, 5, PU_MID, 0);
            if (k == KLEK) {
                uint32_t m = klek_groups(n, (uint32_t)trk[f].p[P_SDIV], song.playing ? punto.turn : punto.storto, group), at16 = 0;
                for (i = 0; i < m; at16 += group[i++]) cv_disc(93 + (int32_t)(at16 * 134u / (last * (4u >> trk[f].p[P_SDIV]))), 11, 9, PU_MID, 0);
            }
        }
        if (song.playing && at < n && cut) cv_disc(93 + (int32_t)(at * 134u / last), 11, 13, PU_BG, 0);
        if (song.playing && at < n) cv_disc(93 + (int32_t)(at * 134u / last), 11, 13, run, cut);   /* (cut: a ring) */
    }
    cv_blit(0, 100 + k * 22u);
}
/* knob k of EDIT or FX: its value as text; -1: no such value there. Else 0..100, for the bar */
static int32_t punto_ui_value(uint32_t page, uint32_t k, char *b)
{
    static const char *const TIME[PD_DIVS] = {"1/16", "1/8T", "1/8", "1/4T", "1/8.", "1/4"};
    int32_t v = page == PU_CHAR ? (int32_t)punto_own(song.sel, k) : page == PU_FX ? psnd.m[k] : psnd.v[song.sel][k + (page == PU_EDIT ? 0u : 4u)];
    if (page == PU_CHAR) {
        static const char *const WAVE[PO_WAVES] = {"TRI", "SAW", "PULSE", "NOISE"};
        uint32_t o = punto_own_of(song.sel);
        int32_t zero = o == PO_P5 && k == 3u ? 24 : o == PO_FM && k == 2u ? PO_RATIO0 : 0;      /* (steps up and down) */
        if (o == PO_SID && !k) str_cpy(b, WAVE[(uint32_t)v % PO_WAVES], 8);
        else if (zero && v > zero) { b[0] = '+'; fmt_int(b + 1, v - zero); }
        else fmt_int(b, v - zero);
        return v * 100 / (int32_t)punto_own_max(song.sel, k);
    }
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
#define PU_KEY_H(black) ((black) ? 56u : 67u)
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
    cv_text_on(2, ty_y(7, &AF_SM), &AF_SM, punto_ui_name(fx), ink, face);
    turned = cv_px + h * w;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) turned[y * w + x] = cv_px[x * h + h - 1u - y];
    for (i = 0, j = h * w; i < j; i++) cv_px[i] = turned[i];
    cv_w = w; cv_h = cv_rows = h; cv_cy1 = (int16_t)h;
    cv_blit(x0, black ? 64u : 121u);
}
/* only the keys that changed; the area cleared when the map comes and goes */
static int punto_ui_map(uint32_t page)
{
    int32_t playing = punch.req >= 0 ? punch.req : punch.cur;
    uint32_t k, fresh = !pu.map, full = punch_memory_failed;
    if (page != PU_FX) {
        if (pu.map) { lcd_fill(0, 64, 240, 124, PU_BG); gfx_forget(); pu.line = 0; }
        pu.map = 0;
        return 0;
    }
    if (fresh) { lcd_fill(0, 64, 240, 124, PU_BG); gfx_forget(); }
    for (k = 0; k < PUNCH_NFX; k++) {
        int32_t fx = punch_fx_of_key(k);
        if (fresh || full != pu.map_full || ((fx == playing) != (fx == pu.map_fx))) punto_ui_key(k, playing);
    }
    pu.map = 1;
    pu.map_fx = (int8_t)playing;
    pu.map_full = (uint8_t)full;
    return 1;
}

/* the middles of four names, evenly apart whatever their lengths */
static void punto_ui_apart(const char *const *name, int32_t at[4])
{
    int32_t k, x = 6, gap = 240 - 2 * 6;
    for (k = 0; k < 4; k++) gap -= at[k] = text_w(TY_LB, name[k]);
    for (k = 0; k < 4; k++) {
        int32_t w = at[k];
        at[k] = x + w / 2;
        x += w + gap / 3;
    }
}
/* the four knobs' names, a page each (CHARACTER: the synth's own) */
static const char *const PU_LABEL[11][4] = {{"BASS", "LEAD", "SPEC", "KLEK"}, {"SCALE", "BEATS", "VALUE", "BARS"}, {"QUANT", "SWING", "KEY", "BPM"}, {"THEME", "TOY", "LIGHTS", ""}, {"BASS", "LEAD", "SPEC", "KLEK"}, {"BLOCK", "PUNTI", "KLEK", "ACTIVE"}, {"STEP", "MOVE", "PITCH", "LEN"}, {"", "", "", ""},
    {"CUTOFF", "RESO", "ATK", "REL"}, {"FUZZ", "DELAY", "REVERB", "CHOR"}, {"DELAY", "REPEATS", "ROOM", "TONE"}};
/* what a tap or a hold has to say, instead of anything else; 0: nothing */
static const char *punto_ui_says(char *b)
{
    if (pu.rec_down == 2u && punto_first() < NLOOP) {
        str_cpy(b, "CLEAR ALL: ", 24);
        fmt_int(b + 11, (int32_t)(clamp((int32_t)(PU_ALL_MS + 999u - (fm1_ms - pu.rec_ms)), 0, PU_ALL_MS) / 1000));
        return b;
    }
    if (pu.deny) return "NO REC";
    return pu.say ? pu.say : pu.save_down == 1u ? "SAVING" : 0;
}
static const char *const PU_FULL[3][4] = {{"CUTOFF", "RESO", "ATTACK", "RELEASE"}, {"FUZZ", "DELAY", "REVERB", "CHORUS"},
    {"DELAY", "REPEATS", "ROOM", "TONE"}};
static const char *punto_ui_knob_name(uint32_t page)     /* the one just turned */
{
    return pu.kk == 1u ? "KLEKINESS" : page == PU_CHAR ? punto_own_label(song.sel, pu.kk - 2u) : PU_FULL[page - PU_EDIT][pu.kk - 2u];
}
/* the line over the knobs: the page's name, and, where a button has more than one, a dot each with this one's lit. HOME's
 * second is a secret: no dots, no name of its own. (The credits, GLO's third, have all of the screen) */
static void punto_ui_title(uint32_t page)
{
    static const char *const NAME[] = {"MIXER", "LOOP", "GLOBAL", "LOOK", "MIXER", "SONG", "NOTES", "SOUND", "SHAPE", "EFFECTS", "PERFORM"};
    uint32_t i, n = page == PU_SEQ || page == PU_NOTES ? 2u : page == PU_GLO || page == PU_LOOK ? 3u : page < PU_CHAR || page > PU_EDIT2 ? 0u : punto_ui_character() ? 3u : 2u;
    uint32_t at = page == PU_SEQ || page == PU_NOTES ? page == PU_NOTES : page < PU_CHAR ? page - PU_GLO : n + page - PU_EDIT2 - 1u;
    cv_begin(240, 12, PU_BG);
    cv_rect(0, 6, 240, 1, PU_LOW);
    cv_rect(0, 0, 14 + text_w(&AF_SM, NAME[page]), 12, PU_BG);
    cv_text(8, ty_y(6, &AF_SM), &AF_SM, NAME[page], PU_ACC);
    if (n) cv_rect(240 - (int32_t)n * 9 - 6, 0, (int32_t)n * 9 + 6, 12, PU_BG);
    for (i = 0; i < n; i++) cv_disc(234 - (int32_t)(n - 1u - i) * 9, 6, 7, i == at ? PU_ACC : PU_OFF, 0);
    cv_blit(0, 188);
}
static void punto_ui_round(char *b)              /* "2/4": this block's Punti */
{
    uint32_t p = psong.b[psong.cur].punti, r = psong.round + 1u;
    fmt_int(b, (int32_t)(r < p ? r : p));
    str_cpy(b + str_len(b), "/", 2);
    fmt_int(b + str_len(b), (int32_t)p);
}
/* the SONG page: the blocks, each with its letter and its Punti, the one that plays full, the one launched with a double
 * edge, the one looked at framed; the last is a new one */
static void punto_ui_blocks(void)
{
    uint32_t row, k, all = psong.n < NBLOCK ? psong.n + 1u : NBLOCK, blink = (fm1_ms / 250u) & 1u;
    char b[8];
    for (row = 0; row < 2u; row++) {
        cv_begin(240, 44, PU_BG);
        for (k = row * 5u; k < all && k < row * 5u + 5u; k++) {
            int32_t x = 6 + (int32_t)(k % 5u) * 46, plus = k == psong.n, cur = k == psong.cur, off = !plus && psong.b[k].off;
            uint16_t face = cur ? PU_ACC : PU_BG, ink = cur ? PU_BG : plus || off ? PU_OFF : punto_song_lcm(k) ? PU_INK : PU_MID;
            if (k == pu.frame) { cv_rrect(x - 3, 1, 48, 43, 9, PU_INK, PU_BG); cv_rrect(x - 1, 3, 44, 39, 7, PU_BG, PU_INK); }
            cv_rrect(x, 4, 42, 37, 6, k == psong.next ? (blink ? PU_ACC : PU_OFF) : cur ? PU_ACC : off ? PU_LOW : PU_OFF, PU_BG);
            if (!cur) cv_rrect(x + 1 + (k == psong.next), 5 + (k == psong.next), 40 - 2 * (k == psong.next), 35 - 2 * (k == psong.next), 5, PU_BG, k == psong.next ? (blink ? PU_ACC : PU_OFF) : off ? PU_LOW : PU_OFF);
            if (plus) { cv_rect(x + 15, 21, 12, 2, PU_MID); cv_rect(x + 20, 16, 2, 12, PU_MID); continue; }
            b[0] = (char)('A' + k); b[1] = 0;
            cv_text_c(x + 21, 7, TY_LB, b, ink, face);
            if (off) str_cpy(b, "OFF", sizeof b);
            else if (cur && song.playing && psong.on) punto_ui_round(b);
            else { b[0] = 'x'; fmt_int(b + 1, psong.b[k].punti); }
            cv_text_c(x + 21, ty_y(32, &AF_SM), &AF_SM, b, cur ? PU_BG : off ? PU_OFF : PU_MID, face);
        }
        cv_blit(0, 100 + row * 44u);
    }
}
/* the icons: SONG with the letter of the block that plays, blinking the one launched; the four gestures always, gray while off, blinking on their way in or out. At their right, and nowhere else,
 * the notices: what was just done, turned or chosen, the count to a take, the Taglio. Under them, in SEQ: how
 * often the Punto comes, as the knobs set it */
static void punto_ui_top(uint32_t page, uint32_t count, uint32_t secs)
{
    static const uint8_t X[4] = {82, 60, 105, 40};           /* (in the order of the buttons: SEL ENV LFO ARP) */
    uint32_t blink = (fm1_ms / 250u) & 1u, k, sig, sig_on = 0, sel = song.sel, lit[4], on[4];
    int32_t bar = -1, fx = punch.req >= 0 ? punch.req : punch.cur;
    char b[24], c[12] = "";
    const char *say = punto_ui_says(b);
    on[0] = punto.storto; lit[0] = punto.storto && !(song.playing && punto.storto != punto.turn && blink);
    on[1] = punto.mantra || (song.playing && punto.drift); lit[1] = punto.mantra || (on[1] && blink);
    on[2] = punto_held() || punto.cut; lit[2] = punto_held() || (punto.cut && blink);
    on[3] = lit[3] = (uint32_t)punto_sel(sel);
    if (!on[0] && song.playing && punto.turn) { on[0] = punto.turn; lit[0] = blink; }     /* (straight from the next bar) */
    if (say) count = 0;
    else if (pu.kk == PU_SOUND) {
        count = 0;
        say = PUNTO_SOUND[sel][pu.sound[sel] - 1u].name;
        fmt_int(c, pu.sound[sel]);
        str_cpy(c + str_len(c), "/", 2);
        fmt_int(c + str_len(c), (int32_t)punto_sounds(sel));
    } else if (pu.kk) {
        count = 0;
        str_cpy(b, punto_ui_knob_name(page), sizeof b);
        k = str_len(b);
        str_cpy(b + k, " ", 2);
        if (pu.kk == 1u) fmt_int(b + k + 1u, bar = punto.klekiness); else bar = punto_ui_value(page, pu.kk - 2u, b + k + 1u);
        say = b;
    } else if (page == PU_SONG && !count && pu.frame >= psong.n) say = "SAVE: ADD";
    else if (page == PU_SONG && !count && psong.next < psong.n) say = punto_ui_block("NEXT: ", psong.next);
    else if (page == PU_SONG && !count && song.playing && psong.on) {
        b[0] = (char)('A' + psong.cur); b[1] = ' ';
        punto_ui_round(b + 2);
        say = b;
    } else if (page == PU_FX && !count && fx >= 0) say = punch_needs_ring(fx) && punch_memory_failed ? "NO MEMORY" : PUNCH_NAME[fx];
    else if (!count && on[2]) say = punto_held() ? "TAGLIO" : "RETURN";
    else if (!count && page == PU_SEQ && secs) {
        str_cpy(b, "PUNTO ", sizeof b);
        punto_ui_secs(b + 6, secs);
        say = b;
    } else if (!count && page >= PU_CHAR && page != PU_FX && pu.sound[sel]) say = PUNTO_SOUND[sel][pu.sound[sel] - 1u].name;
    /* drawn again when any of it changes: all of what is shown in one word, the notice's text in the other */
    char t[2] = {(char)('A' + (psong.next < psong.n ? psong.next : psong.cur)), 0};
    uint32_t wait = psong.next < psong.n ? 1u + blink : 0u, text = 0x811C9DC5u;
    for (k = 0; k < 4u; k++) sig_on |= (on[k] != 0) << k | (lit[k] != 0) << (k + 4u);
    sig = 1u << 31 | sig_on | (count < 4u ? count : 4u) << 8 | wait << 11 | (psong.on & 1u) << 13 | (uint32_t)(t[0] - 'A') << 14 | (uint32_t)(bar + 1) << 17 | (say != 0) << 24 | (on[0] & 15u) << 25;
    text = str_hash(str_hash(text, say ? say : "") * 31u, c);
    if (sig == pu.top && text == pu.top_text) return;
    pu.top = sig; pu.top_text = text;
    cv_begin(240, 32, PU_BG);
    for (k = 0; k < 4u; k++) punto_ui_shape(X[k], 17, 13, k, on[k], lit[k] ? PU_ACC : PU_OFF);
    punto_ui_shape(11, 17, 10, PG_NOTE, 0, psong.on ? PU_ACC : PU_OFF);
    cv_text(17, ty_y(17, TY_LB), TY_LB, t, !wait ? PU_INK : blink ? PU_ACC : PU_OFF);
    if (count)
        for (k = 0; k < 4u; k++) cv_disc(160 + (int32_t)k * 22, 16, k < count ? 17 : 15, k < count ? PU_INK : PU_OFF, k >= count);     /* .. going out one by one */
    else if (say) {
        cv_text_r(238, *c ? 0 : bar >= 0 ? 4 : 8, TY_LB, say, PU_INK, PU_BG);
        if (*c) cv_text_r(238, 15, TY_LB, c, PU_MID, PU_BG);
        if (bar >= 0) {
            cv_rect(118, 26, 120, 3, PU_LOW);
            cv_rect(118, 26, bar * 120 / 100, 3, PU_ACC);
        }
    }
    cv_blit(0, 0);
}
/* the selected track's time, or in EDIT its number and name, and what it is doing: always these two, always here */
static void punto_ui_time(uint32_t page, uint32_t st, uint32_t count)
{
    uint32_t sel = song.sel, i, w, rec = st == PT_REC || st == PT_DUB;
    char b[24], c[12];
    const char *right = c;
    if (page >= PU_NOTES && page <= PU_EDIT2) {
        b[0] = sel == KLEK ? 'K' : (char)('1' + sel); b[1] = ' ';
        str_cpy(b + 2, PU_LABEL[PU_HOME][sel], sizeof b - 2u);
    } else if (sel == KLEK) punto_ui_groups(b, song.playing ? punto.turn : punto.storto);
    else {
        const ploop_t *l = &punto.loop[sel];
        i = st == PT_EMPTY ? punto_fit(sel) : l->bars;
        punto_ui_len(b, l);
        if (i > 1u) { str_cpy(b + str_len(b), " x", 3); fmt_int(b + str_len(b), (int32_t)i); }
    }
    if (count) { str_cpy(c, "REC IN ", sizeof c); fmt_int(c + 7, (int32_t)count); }
    else right = st == PT_REC ? "REC" : st == PT_DUB ? "OVERDUB" : !song.playing ? "FERMO" :
        (punto.hand >> sel) & 1u || (st == PT_EMPTY && punto_keys(sel)) ? "LIVE" : "PLAY";
    w = (uint32_t)text_w(TY_TX, right);
    i = text_w(TY_VL, b) + (int32_t)w + (rec ? 22 : 0) <= 216;
    cv_begin(240, 32, PU_BG);
    cv_text(8, i ? 1 : 5, i ? TY_VL : TY_TX, b, PU_INK);
    cv_text_r(232, 5, TY_TX, right, count || rec ? PU_INK : PU_MID, PU_BG);
    if (rec && (fm1_ms / 250u) & 1u) cv_disc(232 - (int32_t)w - 14, 16, 13, PU_RED, 0);
    cv_blit(0, 32);
}
static void punto_ui_frame(void)
{
    uint32_t sel = song.sel, st = punto_ui_state(), k, klek = sel == KLEK, page = punto_ui_page();
    const ploop_t *l = &punto.loop[klek ? 0u : sel];
    char v[4][8] = {"", "", "", ""};
    if (pu.kk > 1u && pu.kk != PU_SOUND && page < PU_CHAR) pu.kk = 0;
    if (page == PU_CRED) {                       /* all of the screen, and only when it moves */
        pu.kk = 0;
        if (pu.cred_at != pu.cred + 1) { pu.cred_max = punto_credits_draw(pu.cred); pu.cred_at = pu.cred + 1; }
        return;
    }
    {
        uint32_t count = st == PT_COUNT ? cin_left : st == PT_WAIT ? (punto.wait + 3u) / 4u : 0u;
        /* an empty loop: with it as it is set, before it is recorded */
        uint32_t secs = punto_first() < NLOOP || (page == PU_SEQ && !klek) ? punto_ui_every(klek ? punto_first() : sel) : 0u;
        punto_ui_top(page, count, secs);
        punto_ui_time(page, st, count);
        if (!punto_ui_map(page)) punto_ui_line(page == PU_SEQ ? 0u : secs);
        if (page == PU_FX) pview.shown = 0;
        else if (page >= PU_CHAR) punto_view(page);
        else if (page == PU_NOTES) punto_notes_view();
        else {
            if (pview.shown) { pview.shown = 0; lcd_fill(0, 100, 240, 88, PU_BG); gfx_forget(); }
            if (page == PU_SONG) punto_ui_blocks();
            else for (k = 0; k <= KLEK; k++) punto_ui_track(k);
        }
    }
    punto_ui_title(page);
    /* the four knobs; gray: not now */
    if (page >= PU_CHAR)
        for (k = 0; k < 4u; k++) punto_ui_value(page, k, v[k]);
    else if (page == PU_HOME || page == PU_PLAY)
        for (k = 0; k <= KLEK; k++) fmt_int(v[k], trk[k].p[P_LEVEL]);
    else if (page == PU_GLO) {
        str_cpy(v[0], PU_QUANT[punto.quant % PQ_N], 8);
        fmt_int(v[1], punto.swing);
        str_cpy(v[2], N_NOTE[(punto_key + 12) % 12], 4);
        fmt_int(v[3], song.g[G_BPM]);
    }
    else if (page == PU_SONG) {
        uint32_t n = pu.frame, fresh = n >= psong.n, p = fresh ? pu.new_punti : psong.b[n].punti;
        v[0][0] = fresh ? '+' : (char)('A' + n);
        fmt_int(v[1], (int32_t)p);
        if (fresh) { str_cpy(v[2], pu.new_empty ? "EMPTY" : "COPY ", 8); if (!pu.new_empty) v[2][5] = (char)('A' + psong.cur); }
        else fmt_int(v[2], psong.b[n].klek);
        if (!fresh) str_cpy(v[3], psong.b[n].off ? "OFF" : "ON", 8);
    }
    else if (page == PU_NOTES) punto_notes_values(v);
    else if (page == PU_SEQ && !klek) {
        str_cpy(v[0], PUNTO_SCALE[punto_scale(sel)].name, 8);
        fmt_int(v[3], (int32_t)(st == PT_EMPTY ? punto_fit(sel) : l->bars));
        fmt_int(v[1], l->len);
        str_cpy(v[2], PU_BEAT[l->div], 8);
    }
    cv_begin(240, 40, PU_BG);
    if (page == PU_PLAY) {                       /* the toy, in Klek's place */
        punto_toy();
        for (k = 0; k < 40u; k++) {
            memcpy(&cv_px[k * 240u + 192u], &cv_px[k * 240u], 43u * sizeof cv_px[0]);
            cv_rect(0, (int32_t)k, 43, 1, PU_BG);
        }
    }
    if (page == PU_LOOK) {
        const char *const now[3] = {PU_THEME[punto.theme].name, PU_TOY[punto.toy], PU_LIGHTS[punto.lights % 3u]};
        for (k = 0; k < 3u; k++) {               /* (names too long to be centred: three columns, from the left) */
            cv_text(PU_LOOK_X[k], 4, TY_LB, PU_LABEL[page][k], PU_MID);
            cv_text(PU_LOOK_X[k], 21, TY_LB, now[k], PU_INK);
        }
    } else if (page == PU_SEQ && klek)
        cv_text_c(120, 12, TY_LB, "follows the first loop", PU_MID, PU_BG);
    else {
        int32_t at[4];
        const char *name[4];
        for (k = 0; k < 4u; k++) name[k] = page == PU_CHAR ? punto_own_brief(sel, k) : PU_LABEL[page][k];
        if (page == PU_SONG && pu.frame >= psong.n) { name[2] = "FROM"; name[3] = ""; }
        punto_ui_apart(name, at);
        if (page == PU_SONG) { at[0] = 32; at[1] = 92; at[2] = 151; at[3] = 209; }
        if (page == PU_NOTES) { at[0] = 28; at[1] = 88; at[2] = 147; at[3] = 208; }
        if (page == PU_SEQ && !punto_ui_bars_free()) { at[0] = 28; at[1] = 84; at[2] = 140; at[3] = 193; }     /* (room for the padlock) */
        for (k = 0; k < 4u; k++) {
            if (page == PU_PLAY && k == KLEK) break;
            int lock = page == PU_SEQ && k == 3u && !punto_ui_bars_free(), dead = page == PU_CHAR && !punto_own_works(sel, k), off = lock || dead || (page == PU_NOTES && (!pn.on || (k && !pn.pick && k != 3u))) || (page == PU_SEQ && ((k == 1u && st != PT_EMPTY && st != PT_PLAY) || (!(k & 1u) && st != PT_EMPTY)));
            if (lock) {                          /* not to be missed: in negative, with a padlock */
                cv_rrect(169, 3, 70, 36, 6, PU_INK, PU_BG);
                cv_rrect(221, 13, 9, 12, 4, PU_BG, PU_INK);
                cv_rect(223, 16, 5, 9, PU_INK);
                cv_rect(218, 21, 15, 11, PU_BG);
            }
            cv_text_c(at[k], 4, TY_LB, name[k], lock ? PU_BG : dead ? PU_OFF : PU_MID, lock ? PU_INK : PU_BG);
            cv_text_c(at[k], 21, TY_LB, v[k], lock ? PU_BG : dead ? PU_OFF : off ? PU_MID : PU_INK, lock ? PU_INK : PU_BG);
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
    ux.mono = 0;
    if (pu.theme != punto.theme + 1u) { punto_theme(punto.theme); pu.theme = (uint8_t)(punto.theme + 1u); pu.force = 1; }
    if (pu.cred_at && punto_ui_page() != PU_CRED) { pu.cred_at = 0; pu.force = 1; }
    if (pu.intro < 2u) {
        if (!pu.intro) { pu.intro = 1; pu.intro_ms = fm1_ms; }
        if (fm1_ms - pu.intro_ms < PU_NAME_MS) { punto_intro(fm1_ms - pu.intro_ms); scr_shown(); return; }
        pu.intro = 2;
        pu.force = 1;
    }
    if (pu.taken || ui.force) { pu.taken = ui.force = 0; pu.force = 1; }
    if (pu.force) {
        lcd_fill(0, 0, 240, 240, PU_BG);
        pu.force = pu.map = 0;
        pu.top = pu.line = 0;
        pu.cred_at = 0;
        pview.shown = 0;
        gfx_forget();
    }
    punto_ui_frame();
    scr_shown();
}
