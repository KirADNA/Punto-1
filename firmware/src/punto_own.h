/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: a sound's own four knobs (EDIT's first page, SOUND), whatever plays it. The h1 sounds have theirs in the
 * engine (eng_h1.c). The others:
 *   CZ-1     BRIGHT, MOTION, DETUNE, LENGTH: in its voice (cz_native.c), Casio's tone stays as it is
 *   SID      WAVE, WIDTH, RESO, DRIVE: the chip's registers
 *   PROPHET  WIDTH A, WIDTH B, MIX, TUNE B: Melodee's offsets on the patch
 *   FM6      FEEDBACK, DEPTH, RATIO, DETUNE: Melodee's macros on the patch
 * A sound begins with them where it is; nothing changes until one is turned. psnd.own: where they are, the CZ-1's from
 * their middle (all 0: Casio's). */
typedef struct { const char *label, *brief; uint8_t max, mid; } punto_own_t;     /* brief: over the knob, side by side with the others; mid: what a stored 0 is */
enum { PO_NONE, PO_H1, PO_CZ, PO_SID, PO_P5, PO_FM };
#define PO_WAVES 4u
static const punto_own_t PUNTO_OWN[4][4] = {
    {{"BRIGHT", "BRIGHT", 100, 50}, {"MOTION", "MOVE", 100, 0}, {"DETUNE", "DETUNE", 100, 0}, {"LENGTH", "LEN", 100, 50}},
    {{"WAVE", "WAVE", PO_WAVES - 1u, 0}, {"WIDTH", "WIDTH", 100, 0}, {"RESO", "RESO", 100, 0}, {"DRIVE", "DRIVE", 100, 0}},
    {{"WIDTH A", "WIDTH A", 100, 0}, {"WIDTH B", "WIDTH B", 100, 0}, {"MIX", "MIX", 100, 0}, {"TUNE B", "TUNE", 48, 0}},
    {{"FEEDBACK", "FEED", 7, 0}, {"DEPTH", "DEPTH", 100, 0}, {"RATIO", "RATIO", 18, 0}, {"DETUNE", "DETUNE", 100, 0}},
};
#define PO_RATIO0 2                              /* RATIO: where the patch's own is */
static uint32_t punto_own_of(uint32_t p)
{
    uint32_t e = trk[p].eng_req;
    return e == ENGI_H1 ? PO_H1 : e == ENGI_CZ ? PO_CZ : e == 3u ? PO_SID : e == ENGI_PROPHET ? PO_P5 : e == ENGI_FM6 ? PO_FM : PO_NONE;
}
static const char *punto_own_label(uint32_t p, uint32_t k)
{
    uint32_t o = punto_own_of(p);
    return o == PO_H1 ? h1_desc(&trk[p], k + 1u)->label : o ? PUNTO_OWN[o - PO_CZ][k].label : "";
}
static const char *punto_own_brief(uint32_t p, uint32_t k)
{
    uint32_t o = punto_own_of(p);
    return o < PO_CZ ? punto_own_label(p, k) : PUNTO_OWN[o - PO_CZ][k].brief;
}
static uint32_t punto_own_max(uint32_t p, uint32_t k) { uint32_t o = punto_own_of(p); return o < PO_CZ ? 100u : PUNTO_OWN[o - PO_CZ][k].max; }
static uint32_t punto_own(uint32_t p, uint32_t k)
{
    uint32_t o = punto_own_of(p);
    return o < PO_CZ ? (uint32_t)trk[p].p[P_E1 + k] : (uint32_t)clamp(psnd.own[p][k] + PUNTO_OWN[o - PO_CZ][k].mid, 0, PUNTO_OWN[o - PO_CZ][k].max);
}
/* whether the knob does something to this sound: else it does not turn, and its name is dim */
static int punto_own_works(uint32_t p, uint32_t k)
{
    uint32_t o = punto_own_of(p);
    if (o == PO_SID) return k != 1u || (SID_WAVE_BITS[trk[p].p[P_E1] & 7] & 4u);
    if (o == PO_P5) {
        const uint8_t *q = p5_patch_of(&trk[p])->raw;
        int b = q[P5_SAW_B] || q[P5_TRI_B] || q[P5_PULSE_B];
        return k == 0u ? q[P5_PULSE_A] : k == 1u ? q[P5_PULSE_B] : k == 2u ? b : b || q[P5_SYNC];
    }
    return 1;
}
/* where a knob is, and no more: the sound has it already (a save) */
static void punto_own_keep(uint32_t p, uint32_t k, uint32_t v)
{
    uint32_t o = punto_own_of(p);
    if (o >= PO_CZ) psnd.own[p][k] = (int8_t)((int32_t)(v < PUNTO_OWN[o - PO_CZ][k].max ? v : PUNTO_OWN[o - PO_CZ][k].max) - PUNTO_OWN[o - PO_CZ][k].mid);
}
/* the knob to v (0..its max), and the sound with it */
static void punto_own_set(uint32_t p, uint32_t k, uint32_t v)
{
    uint32_t o = punto_own_of(p);
    int16_t *e = &trk[p].p[P_E0];
    if (o < PO_CZ) { if (o) e[1u + k] = (int16_t)v; return; }
    punto_own_keep(p, k, v);
    if (o == PO_SID) {
        if (!k) e[1] = (int16_t)v;
        else if (k == 1u) e[3] = (int16_t)(6u + v * 115u / 100u);
        else {
            if (k == 2u) e[5] = (int16_t)((v * 15u + 50u) / 100u); else e[7] = (int16_t)((v * 127u + 50u) / 100u);
            if (SID_PRESETS[trk[p].preset].e[6] == 7) {      /* (its filter is off: open it while there is something for it) */
                uint32_t on = e[5] || e[7];
                e[6] = on ? 0 : 7; e[4] = on ? 84 : SID_PRESETS[trk[p].preset].e[4];
            }
        }
    } else if (o == PO_P5) {
        const uint8_t *q = p5_patch_of(&trk[p])->raw;
        if (k < 2u) e[4u + k] = (int16_t)(((int32_t)(5u + v * 117u / 100u) - q[P5_PW_A + k]) / P5_WAY);
        else if (k == 3u) e[3] = (int16_t)((int32_t)v - 24);
        else {                                   /* the middle: as the sound has them; to a side the other goes */
            e[6] = (int16_t)(v > 50u ? -(int32_t)(q[P5_LEVEL_A] * (v - 50u) / 50u) / P5_WAY : 0);
            e[7] = (int16_t)(v < 50u ? -(int32_t)(q[P5_LEVEL_B] * (50u - v) / 50u) / P5_WAY : 0);
        }
    } else if (o == PO_FM) {
        if (!k) e[1] = (int16_t)v;
        else if (k == 1u) e[2] = (int16_t)clamp(((int32_t)v - 50) * 128 / 100, -64, 63);
        else if (k == 2u) e[3] = (int16_t)((int32_t)v - PO_RATIO0);
        else e[6] = (int16_t)(v * 127u / 100u);
    }
}
/* a sound just loaded: its knobs where it is */
static void punto_own_reset(uint32_t p)
{
    uint32_t o = punto_own_of(p), k, v[4] = {0, 0, 0, 0};
    const int16_t *e = &trk[p].p[P_E0];
    if (o == PO_SID) {
        v[0] = (uint32_t)clamp(e[1], 0, PO_WAVES - 1); v[1] = (uint32_t)clamp((e[3] - 6) * 100 / 115, 0, 100);
        v[2] = (uint32_t)(e[5] * 100 / 15); v[3] = (uint32_t)(e[7] * 100 / 127);
    } else if (o == PO_P5) {
        const uint8_t *q = p5_patch_of(&trk[p])->raw;
        for (k = 0; k < 2u; k++) v[k] = (uint32_t)clamp((q[P5_PW_A + k] - 5) * 100 / 117, 0, 100);
        v[2] = 50; v[3] = 24;
    } else if (o == PO_FM) { v[1] = 50; v[2] = PO_RATIO0; }
    for (k = 0; k < 4u; k++) psnd.own[p][k] = (int8_t)v[k];
}
