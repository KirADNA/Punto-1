/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio) */
/* Foreground only. Absolute parameter values cover their full range. Absolute
 * navigation is a jog: the first value establishes position without jumping.
 * Histories are separate for each USB/TRS channel, including after overflow. */
#if MELODEE_PUNTO
/* PUNTO-1 (midi_knobs.c): the first is MASTER, below the panel's own; the others are SELECT, PRESETS, ALGORITHM and
 * KNOB 1-4. Such a knob has two ends, and it is rarely where the value is. So it never puts the value where it is
 * itself: what is left of its way covers what is left of the value's (midi_turn), and both get to the end together.
 * One that says the same place again, at an end, is still being turned: a step each time */
#define MK_CLICK 3                               /* .. and where there is no end (NOTES), so many of its steps are a click */
typedef struct { int32_t q; int16_t v; int8_t part; uint8_t from, to, last; int16_t more; } midi_knob_t;
static midi_knob_t midi_knob_at[8];              /* q: the value in 256ths, v: as it was given; from, to: since the last look; last: one more than its place, 0 not known */
static uint8_t midi_knob_who[8], midi_knob_epoch;     /* whose knob it is: channel and input */
static uint8_t midi_master_said;                 /* MASTER was turned from there */
static int32_t midi_knob_turn(midi_knob_t *m, int32_t v, int32_t lo, int32_t hi)
{
    int32_t most = clamp(((hi - lo) << 8) / 10, 256, 1 << 20), at = m->from, step;
    int32_t q = m->v == v && ((m->q + 128) >> 8) == v ? m->q : v << 8;     /* (near an end a step is never a leap) */
    for (; at < m->to; at++) { step = ((hi << 8) - q) / (127 - at); q += step > most ? most : step; }
    for (; at > m->to; at--) { step = (q - (lo << 8)) / at; q -= step > most ? most : step; }
    m->q = clamp(q + ((int32_t)m->more << 8), lo << 8, hi << 8);
    m->v = (int16_t)((m->q + 128) >> 8);
    return m->v;
}
static const uint8_t MK_ROLE[7] = {EN_SELECT,EN_PRESET,EN_ALGO,EN_K1,EN_K2,EN_K3,EN_K4};
static midi_knob_t *midi_knob_of(uint32_t role)
{
    uint32_t k = 0;
    while (k < 6u && MK_ROLE[k] != role) k++;
    return &midi_knob_at[k + 1u];
}
/* v turned by s, from the panel or from a controller; range: how it speeds up on the panel (accel; 0 not at all) */
static int32_t punto_turn(uint32_t role, int32_t s, int32_t v, int32_t lo, int32_t hi, int32_t range)
{
    if (midi_panel_mask & (1u << role)) return midi_knob_turn(midi_knob_of(role), v, lo, hi);
    return clamp(v + accel(role, s, range), lo, hi);
}
static int32_t punto_clicks(uint32_t role, int32_t s)     /* clicks, where only the way counts */
{
    if (!s || !(midi_panel_mask & (1u << role))) return s;
    midi_knob_t *m = midi_knob_of(role);
    s += (m->part > 0) == (s > 0) ? m->part : 0;          /* (the other way: from here) */
    m->part = (int8_t)(s % MK_CLICK);
    return s / MK_CLICK;
}
static void midi_knobs_poll(void)
{
    uint32_t k, moved = 0;
    memset(midi_panel_delta, 0, sizeof midi_panel_delta);
    midi_panel_mask = 0;
    if (midi_knob_overflow || midi_knob_epoch != midi_knob_usb_epoch) {     /* some are lost, or it was unplugged */
        midi_knob_overflow = 0;
        midi_knob_epoch = midi_knob_usb_epoch;
        memset(midi_knob_at, 0, sizeof midi_knob_at);
    }
    for (uint32_t end = midi_knob_w; midi_knob_r != end;) {
        uint32_t pkt = midi_knob_q[midi_knob_r % MIDI_KNOB_Q], v = pkt & 127u, who = (pkt >> 10) & 63u;
        midi_knob_t *m = &midi_knob_at[k = (pkt >> 7) & 7u];
        RING_PUBLISH();
        midi_knob_r++;
        if (!((moved >> k) & 1u)) { m->from = m->to = (uint8_t)(m->last ? m->last - 1u : v); m->more = 0; }
        if (!m->last || midi_knob_who[k] != who) m->from = m->to = (uint8_t)v;     /* (the first time: only where it is) */
        else if (v == m->to && (v == 127u || !v)) m->more = (int16_t)(m->more + (v ? 1 : -1));
        m->to = (uint8_t)v; m->last = (uint8_t)(v + 1u); midi_knob_who[k] = (uint8_t)who;
        moved |= 1u << k;
    }
    for (k = 0; k < 8u; k++) {
        midi_knob_t *m = &midi_knob_at[k];
        int32_t s = (int32_t)m->to - m->from + m->more;
        if (!((moved >> k) & 1u) || !s) continue;
        panel_moved = 1;
        if (k) { midi_panel_delta[MK_ROLE[k - 1u]] = s; midi_panel_mask |= (uint8_t)(1u << MK_ROLE[k - 1u]); }
        else { midi_master_volume = (uint8_t)midi_knob_turn(m, midi_master_volume, 0, 127); midi_master_apply(); midi_master_said = 1; }
    }
}
#else
#ifndef MIDI_KNOB_SOURCES
#if MELODEE_BLE
#define MIDI_KNOB_SOURCES 3u
#else
#define MIDI_KNOB_SOURCES 2u
#endif
#endif
static uint8_t midi_knob_last[MIDI_KNOB_SOURCES][16][8] __attribute__((section(".pool")));
static uint8_t midi_knob_seen[MIDI_KNOB_SOURCES][16], midi_knob_ui_usb_epoch;
static uint32_t midi_knob_ui_config;
#if MELODEE_BLE
static uint8_t midi_knob_ui_ble_epoch;
#endif
static int32_t midi_knob_relative(uint32_t value, uint32_t mode)
{
    if (mode == MK_REL1) return (int32_t)value - 64;
    if (mode == MK_REL2) return value < 64u ? (int32_t)value : (int32_t)value - 128;
    return (int32_t)value - 16;                 /* Arturia Relative 3: 15 down, 17 up */
}
static void midi_knobs_poll(void)
{
    static const uint8_t roles[7] = {EN_SELECT,EN_PRESET,EN_ALGO,EN_K1,EN_K2,EN_K3,EN_K4};
    uint32_t config = midi_knob_config();
    memset(midi_panel_delta, 0, sizeof midi_panel_delta);
    midi_panel_mask = 0;
    for (uint32_t k = 0; k < NE; k++) midi_panel_absolute[k] = -1;
    if (midi_knob_ui_usb_epoch != midi_knob_usb_epoch) {
        memset(midi_knob_seen[0], 0, sizeof midi_knob_seen[0]);
        midi_knob_ui_usb_epoch = midi_knob_usb_epoch;
    }
#if MELODEE_BLE
    if (midi_knob_ui_ble_epoch != midi_knob_ble_epoch) {
        memset(midi_knob_seen[2], 0, sizeof midi_knob_seen[2]);
        midi_knob_ui_ble_epoch = midi_knob_ble_epoch;
    }
#endif
    if (config != midi_knob_ui_config || midi_knob_overflow) {
        memset(midi_knob_seen, 0, sizeof midi_knob_seen);
        midi_knob_ui_config = config;
        if (midi_knob_overflow) {
            fm1_irq_off();
            midi_knob_r = midi_knob_w;
            midi_knob_overflow = 0;
            fm1_irq_on();
        }
        if (!settings_midi_knobs) { midi_master_volume = 127; midi_master_apply(); }
    }
    /* Bound each pass even if a controller keeps sending while we drain. */
    uint32_t end = midi_knob_w;
    while (midi_knob_r != end) {
        uint32_t pkt = midi_knob_q[midi_knob_r % MIDI_KNOB_Q];
        RING_PUBLISH();
        midi_knob_r++;
        if (((pkt >> 16) & 15u) != config) continue;
        uint32_t v = pkt & 127u, k = (pkt >> 7) & 7u, ch = (pkt >> 10) & 15u, src = (pkt >> 14) & 3u;
        if (src >= MIDI_KNOB_SOURCES) continue;
        if (!src && ((pkt >> 20) & 255u) != midi_knob_ui_usb_epoch) continue;
#if MELODEE_BLE
        if (src == 2u && ((pkt >> 20) & 255u) != midi_knob_ui_ble_epoch) continue;
#endif
        uint32_t mode = settings_midi_knob_mode, seen = midi_knob_seen[src][ch] & (1u << k);
        int32_t delta = mode == MK_ABSOLUTE ? seen ? (int32_t)v - midi_knob_last[src][ch][k] : 0 :
                        midi_knob_relative(v, mode);
        midi_knob_last[src][ch][k] = (uint8_t)v;
        midi_knob_seen[src][ch] |= (uint8_t)(1u << k);
        panel_moved = 1;
        if (!k) {
            midi_master_volume = (uint8_t)(mode == MK_ABSOLUTE ? v : clamp((int32_t)midi_master_volume + delta, 0, 127));
            midi_master_apply();
        } else {
            uint32_t role = roles[k - 1u];
            midi_panel_delta[role] = clamp(midi_panel_delta[role] + delta, -1024, 1024);
            if (delta) midi_panel_mask |= (uint8_t)(1u << role);
            if (mode == MK_ABSOLUTE && delta && k >= 4u) midi_panel_absolute[role] = (int16_t)v;
        }
    }
}
#endif
