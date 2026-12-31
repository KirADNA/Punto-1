/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the look (included by punto_ui.c): the themes, and what is drawn with dots: the power-on, the credits. */
/* a theme: background, light, accent; the grays are between the first two */
typedef struct { const char *name; uint16_t bg, ink, acc; } punto_theme_t;
static const punto_theme_t PU_THEME[] = {
    {"GOLD", RGB(0x00, 0x00, 0x00), RGB(0xFF, 0xFF, 0xFF), RGB(0xF4, 0xB7, 0x1E)},
    {"VAPOR", RGB(0x0C, 0x02, 0x20), RGB(0xC4, 0xFA, 0xFF), RGB(0xFF, 0x3D, 0xBE)},
    {"LAVA", RGB(0x14, 0x02, 0x00), RGB(0xFF, 0xE8, 0xCC), RGB(0xFF, 0x5A, 0x00)},
    {"ABYSS", RGB(0x00, 0x0A, 0x22), RGB(0xD6, 0xF4, 0xFF), RGB(0x00, 0xE8, 0xC6)},
    {"POCKET", RGB(0x00, 0x12, 0x06), RGB(0xB4, 0xF0, 0x3C), RGB(0xFF, 0xFF, 0xF0)},
    {"PAPER", RGB(0xFF, 0xFC, 0xF2), RGB(0x00, 0x00, 0x00), RGB(0xE0, 0x38, 0x00)},
};
_Static_assert(NELEM(PU_THEME) == PUNTO_THEMES, "every theme can be saved");
static void punto_theme(uint32_t i)
{
    const punto_theme_t *t = &PU_THEME[i < NELEM(PU_THEME) ? i : 0u];
    ux.mono = 0;                                 /* (Melodee's black and white palette makes every colour gray) */
    pc.bg = t->bg; pc.ink = t->ink; pc.acc = t->acc;
    i = i && i < NELEM(PU_THEME);                /* (colours look fainter than black and white on the synth's screen: their grays are further from the background) */
    pc.mid = ux_mix(t->bg, t->ink, i ? 66 : 54);
    pc.off = ux_mix(t->bg, t->ink, i ? 40 : 31);
    pc.low = ux_mix(t->bg, t->ink, i ? 28 : 22);
}

static int32_t punto_root(int32_t v)             /* the whole part of the square root */
{
    int32_t r = 0, b = 1 << 14;
    for (; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b;
    return r;
}
/* a box of half sides hx, hy turned by (c, s), with r of round edge around it: a disc (0, 0), a stroke (hx, 0) or a tile.
 * Any place, not whole pixels: what moves, moves smoothly. In a band too (cv_begin_band) */
static void punto_box(float cx, float cy, float hx, float hy, float r, float c, float s, uint16_t col)
{
    float e = r + 1.0f, ac = c < 0 ? -c : c, as = s < 0 ? -s : s, w = hx * ac + hy * as + e, h = hx * as + hy * ac + e, k = 0.5f / r;
    int32_t x0 = (int32_t)(cx - w), x1 = (int32_t)(cx + w) + 1, y0 = (int32_t)(cy - h), y1 = (int32_t)(cy + h) + 1, x, y;
    if (x0 < 0) x0 = 0;
    if (x1 > (int32_t)cv_w) x1 = (int32_t)cv_w;
    if (y0 < (int32_t)cv_top) y0 = (int32_t)cv_top;
    if (y1 > (int32_t)(cv_top + cv_rows)) y1 = (int32_t)(cv_top + cv_rows);
    for (y = y0; y < y1; y++) {
        uint16_t *p = &cv_px[((uint32_t)y - cv_top) * cv_w];
        float dy = (float)y + 0.5f - cy;
        for (x = x0; x < x1; x++) {
            float dx = (float)x + 0.5f - cx, u = dx * c + dy * s, v = dy * c - dx * s, a;
            u = (u < 0 ? -u : u) - hx; v = (v < 0 ? -v : v) - hy;
            if (u < 0) u = 0;
            if (v < 0) v = 0;
            a = (r * r - u * u - v * v) * k + 0.5f;      /* (near the edge: how much of the pixel is inside) */
            if (a >= 1.0f) p[x] = swap16(col);
            else if (a > 0) p[x] = swap16(mix565(swap16(p[x]), col, (uint32_t)(a * 32.0f)));
        }
    }
}
static void punto_dot(float x, float y, float r, uint16_t c) { if (r > 0.3f) punto_box(x, y, 0, 0, r, 1.0f, 0, c); }

/* the name, as it stays: canvas rows as the screen's */
static void punto_title(void)
{
    int32_t x = 14, w = text_w(TY_HR, "PUNTO");
    cv_text(x, 88, TY_HR, "PUNTO", PU_INK);
    punto_dot((float)(x + w + 15), 115, 7, PU_ACC);
    cv_text(x + w + 30, 88, TY_HR, "1", PU_INK);
    cv_text(16, 142, TY_TX, PUNTO_VERSION, PU_MID);
    cv_text(16, 211, TY_LB, "by Kir", PU_MID);
}
/* .. on the screen before anything else is ready (main.c) */
static PU_APART void punto_name(void)
{
    uint32_t top;
    punto_theme(0);
    for (top = 0; top < 240u; top += cv_rows) { cv_begin_band(240, 240, PU_BG, top); punto_title(); cv_blit_band(0, 0); }
}
/* power-on: a wall of dots opens on the name, from its own dot. ms: since it began */
#define PU_INTRO_MS 2200u
#define PU_NAME_MS 3000u                         /* .. and the name stays till here */
static PU_APART void punto_intro(uint32_t ms)
{
    int32_t i, j, q = ms < PU_INTRO_MS ? (int32_t)(ms * 1024u / PU_INTRO_MS) : 1024;
    uint32_t top;
    for (top = 0; top < 240u; top += cv_rows) {
        cv_begin_band(240, 240, PU_BG, top);
        punto_title();
        for (j = 0; j < 13; j++)
            for (i = 0; i < 13; i++) {
                int32_t x = i * 20 + (j & 1 ? 10 : 0), y = j * 20, d;
                if (y + 17 < (int32_t)top || y - 17 > (int32_t)(top + cv_rows)) continue;
                d = punto_root((x - 181) * (x - 181) + (y - 115) * (y - 115)) * 1024 / 260 + 1075 - q * 21 / 10;
                if (d > 0) punto_dot((float)x, (float)y, (float)(d > 640 ? 640 : d) * (15.5f / 640.0f), (i + j * 2) % 5 ? PU_INK : PU_ACC);
            }
        cv_blit_band(0, 0);
    }
}

/* whose work this is: PUNTO-1's, and all of Melodee's own list (ui_menu.c). Returns its height */
static int32_t punto_credits(int32_t y)
{
    static const menu_credit_t OWN[] = {
        {"PUNTO-1 " PUNTO_VERSION, MC_TITLE}, {"by Kir / GPL-3.0-only, no warranty", MC_TEXT}, {"", MC_TEXT},
        {"MELODEE " MELODEE_VERSION, MC_TITLE}, {"PUNTO-1 is a modified Melodee", MC_TEXT},
        {"\xA9 2026 Kerem Kilic, Ellic Studio / GPL-3.0", MC_TEXT}, {"https://github.com/keremimo/melodee", MC_URL}, {"", MC_TEXT},
        {"H1 / MOLTEN, THEREMIN, VOID ..", MC_TITLE}, {"Jake Handy / MIT", MC_TEXT}, {"https://github.com/jakehandy/h1", MC_URL}, {"", MC_TEXT}};
    uint32_t i;
    for (i = 0; i < NELEM(OWN) + NELEM(MENU_CREDITS); i++) {
        const menu_credit_t *c = i < NELEM(OWN) ? &OWN[i] : &MENU_CREDITS[i - NELEM(OWN)];
        const char *s = c->text;
        if (c->kind == MC_URL) s += 8;           /* (without the https://) */
        if (!*s) y += 10;
        else y = menu_text(s, y, c->kind == MC_TITLE ? PU_ACC : c->kind == MC_URL ? PU_MID : PU_INK, 1);
    }
    return menu_text("The licences travel with the source.", y + 10, PU_INK, 1);
}
/* at: the first row shown; how far it can go comes back */
static PU_APART int32_t punto_credits_draw(int32_t at)
{
    uint32_t top;
    int32_t h = 0;
    cv_begin(240, MENU_HEAD, PU_BG);
    cv_text(6, 5, TY_TX, "CREDITS", PU_INK);
    cv_text_r(234, 8, TY_LB, "KNOB 1", PU_MID, PU_BG);
    cv_rect(0, MENU_HEAD - 1, 240, 1, PU_LOW);
    cv_blit(0, 0);
    for (top = 0; top < MENU_DOC_H; top += cv_rows) {
        cv_begin_band(240, MENU_DOC_H, PU_BG, top);
        h = punto_credits(4 - at) + at - MENU_DOC_H;
        cv_blit_band(0, MENU_HEAD);
    }
    return h;
}

/* SEQ's first knob: a toy that turns with it, and does nothing at all. In the knobs' line, x 3 to 41 */
static const char *const PU_TOY[] = {"TOP", "PINWHEEL", "DICE", "CRADLE"};
_Static_assert(NELEM(PU_TOY) == PUNTO_TOYS, "every toy can be saved");
static struct { float turn, speed, swing, wide; uint32_t ms, rng; uint8_t face; } ptoy = {.rng = 1, .face = 5};    /* turns, turns a second; the cradle's */
static void punto_toy_turn(int32_t n)
{
    ptoy.speed += (float)n * 0.6f;
    if (ptoy.speed > 3.5f) ptoy.speed = 3.5f;
    if (ptoy.speed < -3.5f) ptoy.speed = -3.5f;
    if (ptoy.wide < 0.02f) ptoy.swing = 0;
    ptoy.wide += 0.05f * (float)(n < 0 ? -n : n);
    if (ptoy.wide > 0.16f) ptoy.wide = 0.16f;
}
/* an ellipse with middle (0, v) in the frame turned by (c, s) about (px, py) */
static void punto_oval(float px, float py, float v, float a, float b, float c, float s, uint16_t col)
{
    float cx = px - v * s, cy = py + v * c;
    int32_t x, y, r = (int32_t)a + 2;
    for (y = (int32_t)cy - r; y <= (int32_t)cy + r; y++)
        for (x = (int32_t)cx - r; x <= (int32_t)cx + r; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, u = (dx * c + dy * s) / a, w = (dy * c - dx * s) / b, n = (1.0f - u * u - w * w) * b * 0.5f + 0.5f;
            uint16_t *p;
            if (n <= 0 || (uint32_t)x >= cv_w || (uint32_t)y >= cv_h) continue;
            p = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
            *p = n >= 1.0f ? swap16(col) : swap16(mix565(swap16(*p), col, (uint32_t)(n * 32.0f)));
        }
}
static PU_APART void punto_toy(void)
{
    static const uint8_t PIP[6] = {0x10, 0x01, 0x11, 0x03, 0x13, 0x07};     /* a die's dots: the middle, and pairs */
    uint32_t i, ms = fm1_ms - ptoy.ms;
    float dt = (float)(ms > 100u ? 100u : ms) * 0.001f, was = ptoy.turn, sp, c, s;
    int still;
    ptoy.ms = fm1_ms;
    ptoy.turn += ptoy.speed * dt;
    ptoy.speed *= h1_exp2(-0.8f * dt);
    still = ptoy.speed < 0.19f && ptoy.speed > -0.19f;
    if (still) ptoy.speed *= h1_exp2(-9.0f * dt);
    ptoy.swing += 1.2f * dt;
    ptoy.wide *= h1_exp2(-0.4f * dt);
    if (ptoy.wide < 0.004f) ptoy.wide = 0;
    if (h1_floor(ptoy.turn * 4.0f) != h1_floor(was * 4.0f)) ptoy.face = (uint8_t)(1u + h1_rng(&ptoy.rng) % 6u);
    ptoy.turn -= h1_floor(ptoy.turn);
    ptoy.swing -= h1_floor(ptoy.swing);
    sp = ptoy.speed < 0 ? -ptoy.speed : ptoy.speed;
    if (punto.toy == 0u) {                       /* it wobbles as it slows down, and falls: crooked */
        float w = still ? 0.183f : (1.0f - h1_sat(sp * 0.7f)) * 0.08f * h1_sin((float)(fm1_ms % 565u) * (1.0f / 565.0f)), px, py;
        s = h1_sin(w); c = h1_sin(w + 0.25f);
        px = 20.0f - 8.0f * s; py = 36.0f - 9.0f * (s < 0 ? -s : s);
        punto_box(px + 16.0f * s, py - 16.0f * c, 0, 13.5f, 1.5f, c, s, PU_INK);
        punto_oval(px, py, -13.0f, 14, 5, c, s, PU_MID);
        punto_oval(px, py, -15.5f, 14, 5, c, s, PU_INK);
        punto_oval(px, py, -15.5f, 9, 3, c, s, PU_BG);
        punto_oval(px, py, -15.5f, 5.5f, 1.9f, c, s, PU_INK);
        sp = 11.5f * h1_sin(ptoy.turn + 0.25f); dt = -15.5f + 4.0f * h1_sin(ptoy.turn);
        punto_dot(px + sp * c - dt * s, py + sp * s + dt * c, 2.3f, PU_ACC);
    } else if (punto.toy == 1u) {
        for (i = 0; i < 8u; i++) {
            float a = ptoy.turn + (float)i * 0.125f;
            punto_dot(21.0f + 13.0f * h1_sin(a + 0.25f), 20.0f + 13.0f * h1_sin(a), 1.4f + 0.5f * (float)i, i == 7u ? PU_ACC : PU_INK);
        }
        punto_dot(21, 20, 2.5f, PU_MID);
    } else if (punto.toy == 2u) {                /* it hops from side to side, and lies flat in the end */
        float a = still ? 0 : ptoy.turn, h = h1_sin(a * 2.0f), y = 23.0f - (still ? 0 : (h < 0 ? -h : h) * 5.0f);
        s = h1_sin(a); c = h1_sin(a + 0.25f);
        punto_box(21, y, 6, 6, 5, c, s, PU_INK);
        for (i = 0; i < 7u; i++) {
            float u = i == 6u ? 0 : i & 1u ? 5.5f : -5.5f, v = i == 6u ? 0 : i < 2u ? u : i < 4u ? -u : 0;
            if (!((uint32_t)PIP[ptoy.face - 1u] & (i == 6u ? 0x10u : 1u << (i / 2u)))) continue;
            punto_dot(21.0f + u * c - v * s, y + u * s + v * c, 2.2f, ptoy.face == 1u ? PU_ACC : PU_BG);
        }
    } else {                                     /* one goes out, then the one at the other end */
        float q = ptoy.wide * h1_sin(ptoy.swing);
        cv_rect(6, 4, 30, 2, PU_MID);
        for (i = 0; i < 4u; i++) {
            float a = (i == 0u && q < 0) || (i == 3u && q > 0) ? q : 0, x = 10.5f + 7.0f * (float)i, bx, by;
            s = h1_sin(a); c = h1_sin(a + 0.25f);
            bx = x + 22.0f * s; by = 6.0f + 22.0f * c;
            if (bx < 5.0f) bx = 5.0f;
            if (bx > 37.0f) bx = 37.0f;
            cv_line((int32_t)x, 6, (int32_t)bx, (int32_t)by, PU_LOW);
            punto_dot(bx, by, 3.6f, i == 3u ? PU_ACC : PU_INK);
        }
    }
}

/* EDIT: in place of the tracks, what its four knobs do to the selected sound, moving with the notes it plays.
 * All worked out as it is drawn: nothing is kept but when the last note began and ended */
/* the small capitals: the page's name, the effects on their keys. In the application: Melodee's fonts are elsewhere */
#pragma push_macro("MELODEE_RES")
#undef MELODEE_RES
#define MELODEE_RES
#include "punto_font.h"
#pragma pop_macro("MELODEE_RES")
#define PU_VIEW_Y 101u
#define PU_VIEW_H 87u
#define PU_VIEW_MS 50u                           /* a drawing this often: most of it is sent anew, 32 ms of SPI */
static struct { uint32_t age, on_ms, off_ms, ms; uint8_t gate, shown, part; float lava; } pview;     /* shown: 1 + the page */
static float punto_turns(uint32_t period) { return (float)(fm1_ms % period) / (float)period; }     /* 0..1, round and round */
static float punto_dice(uint32_t i) { i = (i + 1u) * 2654435761u; i ^= i >> 15; return (float)((i * 2246822519u) >> 16) * (1.0f / 65536.0f); }    /* 0..1, the same for the same i */
static void punto_view_note(void)
{
    const track_t *t = &trk[song.sel];
    uint32_t i, age = 0, gate = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active) { if (t->v[i].age > age) age = t->v[i].age; gate |= t->v[i].gate; }
    if (pview.part != song.sel) { pview.part = song.sel; pview.age = age; pview.gate = 0; pview.on_ms = pview.off_ms = fm1_ms - 60000u; }
    if (age && age != pview.age) { pview.age = age; pview.on_ms = fm1_ms; }
    if (pview.gate && !gate) pview.off_ms = fm1_ms;
    pview.gate = gate != 0;
}
static float punto_fade(float a_second)          /* 1 as a note begins, then less: by 2^-a_second in one */
{
    uint32_t ms = fm1_ms - pview.on_ms;
    return ms > 8000u ? 0 : h1_exp2(-a_second * (float)ms * 0.001f);
}
static void punto_view_grid(int32_t i, int32_t j, float r, uint16_t c)     /* a dot of 24 x 8; small: only the place of one */
{
    punto_dot(6.0f + (float)i * 9.9f, 4.5f + (float)j * 11.0f, r < 1.1f ? 1.1f : r, r <= 1.1f ? PU_OFF : c);
}
/* LAVA: blobs. FOLD into how many, HEAT how fast, LEAN aslant, SUB the pool */
static void punto_view_lava(const float *k)
{
    float b[8][3], beat = 1.0f + 0.22f * punto_fade(6.0f), x, y;
    uint32_t n = 2u + (uint32_t)(k[0] * 6.0f + 0.5f), q;
    int32_t i, j;
    for (q = 0; q < n; q++) {
        float a = pview.lava * (0.056f + 0.08f * punto_dice(q)) + 0.334f * (float)q, h = 0.5f + 0.46f * h1_sin(a);
        b[q][0] = 120.0f + 90.0f * h1_sin(a * 0.63f + 0.27f * (float)q) * (0.4f + 0.6f * k[0]) - (h - 0.5f) * k[2] * 150.0f;
        b[q][1] = 8.0f + h * 71.0f;
        b[q][2] = (24.0f - 11.0f * k[0]) * beat;
        b[q][2] *= b[q][2] * 1.25f;
    }
    for (j = 0; j < 8; j++) {
        y = 4.5f + (float)j * 11.0f;
        if (y + 6.0f < (float)cv_top || y - 6.0f > (float)(cv_top + cv_rows)) continue;
        for (i = 0; i < 24; i++) {
            float v = k[3] * 1.5f * h1_exp2(-1.4427f * (83.0f - y) / (10.0f + k[3] * 26.0f)), r;
            x = 6.0f + (float)i * 9.9f;
            for (q = 0; q < n; q++) v += b[q][2] / ((x - b[q][0]) * (x - b[q][0]) + (y - b[q][1]) * (y - b[q][1]) + 60.0f);
            r = (v - 0.45f) * 5.2f;
            punto_view_grid(i, j, r > 4.8f ? 4.8f : r, v > 1.75f - 0.55f * k[1] ? PU_ACC : PU_INK);
        }
    }
}
/* INK: a brush over five notes. SLIDE from one to the next, SHAKE, PRESS its width, DRY gaps */
static float punto_view_ink_y(float x, const float *k)
{
    static const uint8_t N[6] = {25, 80, 45, 100, 10, 10};
    float p = x * 4.0f, u, s, y;
    int32_t i = (int32_t)p;
    if (i > 3) i = 3;
    u = p - (float)i;
    s = h1_sat(u / (0.04f + 0.9f * k[0]));
    s = 1.0f - (1.0f - s) * (1.0f - s);
    y = (float)N[i] + ((float)N[i + 1] - (float)N[i]) * s;
    y = 76.0f - y * 0.60f + h1_sin(x * 7.32f - punto_turns(691)) * k[1] * k[1] * 12.0f * h1_sat(u * 3.0f);
    return y > 77.0f ? 77.0f : y < 9.0f ? 9.0f : y;
}
static void punto_view_ink(const float *k)
{
    uint32_t i, j;
    float w, x, y;
    for (i = 0; i < 48u; i++) {
        x = (float)i * (1.0f / 47.0f); y = punto_view_ink_y(x, k);
        w = 2.0f + 7.0f * k[2] * (0.7f + 0.3f * h1_sin(0.11f * (float)i));
        if (punto_dice(i + 3u) >= k[3] * 0.75f) punto_dot(6.0f + x * 228.0f, y, w, PU_INK);
        else for (j = 0; j < 4u; j++)
            punto_dot(6.0f + x * 228.0f + (punto_dice(i * 9u + j) - 0.5f) * 8.0f, y + (punto_dice(i * 5u + j + 700u) - 0.5f) * w * 2.6f, 1.2f, PU_MID);
    }
    x = punto_turns(4000);
    punto_dot(6.0f + x * 228.0f, punto_view_ink_y(x, k), 5.0f + 4.0f * k[2] + 2.0f * punto_fade(6.0f), PU_ACC);
}
/* URCHIN: spines. RATIO how many, DEPTH how long, FUZZ in disorder, TAIL how long they stay out after a note */
static void punto_view_urchin(const float *k)
{
    float e = punto_fade(7.9f - 7.2f * k[3]), a, s, c, len, d, j, y;
    uint32_t n = 5u + (uint32_t)(k[0] * 19.0f + 0.5f), i, q, m;
    for (i = 0; i < n; i++) {
        a = (float)i / (float)n + punto_turns(120000);
        s = h1_sin(a); c = h1_sin(a + 0.25f);
        len = (8.0f + 62.0f * k[1]) * (0.45f + 0.55f * e) * (0.8f + 0.2f * h1_sin(0.382f * (float)i + 0.25f));
        m = (uint32_t)(len * (1.0f / 7.0f) + 0.5f);
        if (m < 2u) m = 2;
        for (q = 1; q <= m; q++) {
            float u = (float)q / (float)m;
            d = 13.0f + u * len;
            j = k[2] * k[2] * 9.0f * u;
            y = 43.0f + s * (d > 40.0f ? 40.0f : d) + j * (punto_dice(i * 31u + q * 7u + fm1_ms / 70u) - 0.5f);
            punto_dot(120.0f + c * d * 1.1f + j * (punto_dice(i * 31u + q * 7u + fm1_ms / 70u + 900u) - 0.5f), y, 3.6f * (1.0f - 0.62f * u), q == m ? PU_ACC : PU_INK);
        }
    }
    e = 1.0f + 0.16f * e;
    punto_dot(120, 43, 3.2f, PU_INK);
    for (i = 0; i < 6u; i++) punto_dot(120.0f + 7.0f * e * h1_sin((float)i / 6.0f + 0.25f), 43.0f + 7.0f * e * h1_sin((float)i / 6.0f), 3.2f, PU_INK);
}
/* PIP: its square wave. SHAPE narrower, WOBBLE, ZAP the bend it begins with, CRUSH into blocks */
static void punto_view_pip(const float *k)
{
    float ph = 0, z = (k[2] - 0.5f) * 2.0f, duty = 0.5f - 0.2f * k[0];
    int32_t x, st = 4 + 4 * (int32_t)(k[3] * k[3] * 2.0f + 0.5f), was = 1, at = (int32_t)(punto_turns(2000) * 240.0f) / st * st, y, yy, mark = 13;
    for (x = 0; x < 240; x++) {
        float u = (float)x * (1.0f / 240.0f), up = k[1] * k[1] * 0.75f * h1_sin(u * 3.5f - punto_turns(1005)) * h1_sat(u * 4.0f);
        int32_t on;
        uint16_t c;
        if (z > 0.06f) up += z * 2.1f * h1_exp2(-13.0f * u); else if (z < -0.06f) up += z * 1.5f * h1_exp2(-10.0f * u);
        ph += h1_exp2(up) * (1.0f / 44.0f);
        ph -= h1_floor(ph);
        if (x % st) continue;
        on = ph < duty;
        c = x < 60 && (z > 0.06f || z < -0.06f) ? PU_ACC : PU_INK;
        y = on ? 13 : 73;
        if (on != was) for (yy = 13; yy <= 73; yy += st) cv_rect(x, yy, st - 1, st - 1, c);
        cv_rect(x, y, st - 1, st - 1, c);
        if (on) for (yy = 13 + st; yy < 73; yy += 8) punto_dot((float)(x + st / 2), (float)yy, 1.1f, PU_OFF);
        if (x == at) mark = y;
        was = on;
    }
    cv_rrect(at - 1, mark - 2, st + 4, st + 4, 2, PU_ACC, PU_BG);
}
/* HAUNT: FOG, DREAD its shadow comes away, SHIVER, DEPTH it sinks and darkens */
static void punto_view_haunt(const float *k)
{
    float q = punto_turns(60000), tr = k[2] * (h1_sin(punto_turns(295)) + h1_sin(punto_turns(195))) * 2.6f, o = 3.0f + 22.0f * k[1], cy = 33.0f + 26.0f * k[3], big = 1.0f + 0.15f * punto_fade(3.0f);
    int32_t i, j;
    for (j = 0; j < 8; j++)
        for (i = 0; i < 24; i++) {
            float x = 6.0f + (float)i * 9.9f, y = 4.5f + (float)j * 11.0f, u = (float)i, w = (float)j, v, r, d1, d2;
            uint16_t c = PU_MID;
            if (y + 6.0f < (float)cv_top || y - 6.0f > (float)(cv_top + cv_rows)) continue;
            v = (h1_sin(u * 0.067f + q * 5.0f + w * 0.08f) + h1_sin(u * 0.03f - q * 3.0f + w * 0.143f) + h1_sin(w * 0.127f + q * 2.0f + u * 0.011f)) * (1.0f / 6.0f) + 0.5f;
            r = (v * k[0] * 1.5f - 0.12f) * 4.4f;
            if (r > 4.2f) r = 4.2f;
            d1 = 22.0f * big - (float)punto_root((int32_t)((x - 120.0f + o - tr) * (x - 120.0f + o - tr) + (y - cy) * (y - cy)));
            d2 = 20.0f - (float)punto_root((int32_t)((x - 120.0f - o + tr) * (x - 120.0f - o + tr) + (y - cy - 8.0f * k[1]) * (y - cy - 8.0f * k[1])));
            if (d2 > 0 && k[1] > 0.05f) r = h1_min(4.4f, 1.6f + 0.22f * d2);
            if (d1 > 0) { r = h1_min(4.8f, 2.0f + 0.3f * d1); c = d1 > 9.0f ? PU_ACC : PU_INK; }
            else if (d2 <= 0 && y > 87.0f - 40.0f * k[3]) { r *= 1.0f - 0.75f * k[3]; c = PU_OFF; }
            punto_view_grid(i, j, r, c);
        }
}
/* the filter as it lets through, low to high; and a note: up for ATK, on while it is held, down for REL */
static void punto_view_filter(const uint8_t *v)
{
    float k0 = (float)v[PS_CUT] * 0.01f, k1 = (float)v[PS_RES] * 0.01f, fc = 0.08f + 0.95f * k0, q = 1.0f / (0.8f + 3.6f * k1), wa, wr, x1, x2, x3, x, y;
    uint32_t own = !v[PS_REL] || song.sel == KLEK, hot = pu.kk, rise = 20u + (uint32_t)v[PS_ATK] * v[PS_ATK] / 5u, fall = own ? 200u : 100u + (uint32_t)v[PS_REL] * v[PS_REL] / 5u, on = fm1_ms - pview.on_ms, off = fm1_ms - pview.off_ms;
    int32_t i, j, h;
    for (i = 0; i < 14; i++) {
        float a = ((float)i + 0.5f) * (1.0f / 14.0f), w = h1_exp2((a - fc) * 7.0f), g = (1.0f - w * w) * (1.0f - w * w) + w * w * q * q;
        h = 8;                                   /* 3.5 / the root of g, whole, at most 8 */
        while (h > 0 && ((float)h - 0.5f) * ((float)h - 0.5f) * g > 12.3f) h--;
        for (j = 0; j < 8; j++)
            punto_view_grid(i, 7 - j, j < h ? 4.2f : 0, (a > fc - 0.06f && a < fc + 0.06f) || hot == 2u || hot == 3u ? PU_ACC : PU_INK);
    }
    wa = 2.0f + 0.34f * (float)v[PS_ATK]; wr = own ? 12.0f : 2.0f + 0.38f * (float)v[PS_REL];
    x1 = 152.0f + wa; x2 = x1 + 8.0f; x3 = x2 + wr;
#define PU_LIFE(X) ((X) < x1 ? ((X) - 152.0f) / wa : (X) < x2 ? 1.0f : (X) < x3 ? (x3 - (X)) / wr * ((x3 - (X)) / wr * 0.6f + 0.4f) : 0)
    for (i = 0; i < 15; i++) {
        x = 152.0f + 5.8f * (float)i;
        y = PU_LIFE(x) * 68.0f;
        for (h = 0; h == 0 || (float)h < y; h += 9) punto_dot(x, (h ? 81.0f : 84.0f) - (float)h, 1.2f, PU_OFF);
    }
    for (x = 152.0f; x < x3; ) {
        float n = x + (x < x1 ? wa * 0.125f : x < x2 ? 4.0f : wr * 0.125f), y0, y1, dx, dy, l;
        uint16_t c = x < x1 - 0.01f ? hot == 4u ? PU_ACC : PU_INK : x < x2 - 0.01f ? PU_INK : own ? PU_OFF : hot == 5u ? PU_ACC : PU_INK;
        if (x < x1 && n > x1 - 0.01f) n = x1;
        if (n > x3 - 0.01f) n = x3;
        y0 = 81.0f - PU_LIFE(x) * 68.0f; y1 = 81.0f - PU_LIFE(n) * 68.0f;
        dx = n - x; dy = y1 - y0;
        l = (float)punto_root((int32_t)((dx * dx + dy * dy) * 256.0f)) * (1.0f / 16.0f);
        if (l > 0.1f) punto_box((x + n) * 0.5f, (y0 + y1) * 0.5f, l * 0.5f, 0, 1.9f, dx / l, dy / l, c);
        x = n + 0.001f;
    }
    /* where the last note is */
    if (pview.gate) x = on < rise ? 152.0f + wa * (float)on / (float)rise : x1 + 4.0f;
    else if (off < fall) x = x2 + wr * (float)off / (float)fall;
    else return;
    punto_dot(x, 81.0f - PU_LIFE(x) * 68.0f, 6.0f, PU_ACC);
#undef PU_LIFE
}
/* a note and what follows it: FUZZ its edge, DELAY how many come after, in time, REVERB the dust, CHORUS its doubles */
static void punto_view_fx(const uint8_t *v)
{
    static const uint8_t T[PD_DIVS] = {3, 4, 6, 8, 9, 12};       /* the delay's times, in twelfths of a quarter */
    float fu = (float)v[PS_FUZZ] * 0.01f, de = (float)v[PS_DELAY] * 0.01f, re = (float)v[PS_REVERB] * 0.01f, ch = (float)v[PS_CHORUS] * 0.01f, r, e = 0.45f + 0.55f * punto_fade(4.3f - 2.9f * re);
    uint32_t i, on = fm1_ms - pview.on_ms, step = 60000u / (uint32_t)song.g[G_BPM] * T[psnd.m[PM_TIME]] / 12u;
    int32_t n = 1 + (int32_t)(de * 5.0f + 0.5f), q, x, y;
    for (i = 0; i < 150u; i++) {
        float px = punto_dice(i) * 240.0f, py = punto_dice(i + 500u) * 86.0f, dx = px - 46.0f, dy = (py - 43.0f) * 1.4f;
        r = (re * 1.25f - (float)punto_root((int32_t)(dx * dx + dy * dy)) * (1.0f / 210.0f)) * 5.0f * e;
        punto_dot(px, py, r < 0.9f ? 0.9f : r > 3.0f ? 3.0f : r, r > 0.9f ? PU_MID : PU_LOW);
    }
    for (q = n - 1, r = 22.0f; q > 0; q--) r *= 0.74f;
    for (q = n - 1; q >= 0; q--, r *= 1.0f / 0.74f) {
        uint32_t late = (uint32_t)q * step;
        float cx = 46.0f + 36.0f * (float)q, big = r * (1.0f + (on >= late && on - late < 2000u ? 0.18f * h1_exp2(-10.0f * (float)(on - late) * 0.001f) : 0)), o = ch * 7.0f * h1_sin(punto_turns(1634) + 0.16f * (float)q);
        int32_t m = (int32_t)(big * 1.45f) + 9;
        for (y = 43 - m; y <= 43 + m; y++) {
            if (y < (int32_t)cv_top || y >= (int32_t)(cv_top + cv_rows)) continue;
            for (x = (int32_t)cx - m; x <= (int32_t)cx + m; x++) {
                uint32_t p;
                uint16_t *at;
                if ((uint32_t)x >= 240u) continue;
                at = &cv_px[((uint32_t)y - cv_top) * cv_w + (uint32_t)x];
                for (p = ch > 0.03f ? 0u : 2u; p < 3u; p++) {    /* the doubles, then itself */
                    float dx = (float)x + 0.5f - cx - (p == 0u ? o : p == 1u ? -o : 0), dy = (float)y + 0.5f - 43.0f, d2 = dx * dx + dy * dy, w = big, a;
                    if (fu > 0.02f && d2 > 9.0f) {       /* nine teeth: the side of a chord turned nine times */
                        float ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, t = ax > ay ? ay / ax : ax / ay, g;
                        t = t * (0.1577f - 0.0327f * t * t);     /* its angle, in turns */
                        if (ay > ax) t = 0.25f - t;
                        if (dx < 0) t = 0.5f - t;
                        if (dy < 0) t = -t;
                        g = t * 9.0f + punto_turns(3960) * 9.0f;
                        g -= h1_floor(g);
                        g = (g < 0.5f ? g : 1.0f - g) * 4.0f - 1.0f;     /* -1..1 */
                        w = big * (1.0f + 0.40f * fu * g);
                    }
                    a = (w * w - d2) * 0.5f / w + 0.5f;
                    if (a <= 0) continue;
                    *at = swap16(mix565(swap16(*at), p == 0u ? PU_OFF : p == 1u ? PU_MID : q ? PU_INK : PU_ACC, a >= 1.0f ? 32u : (uint32_t)(a * 32.0f)));
                }
            }
        }
    }
}
/* The other engines' SOUND: a scene each, in which every knob changes something else, as it changes the sound. k: the
 * knobs, 0..1; hot: the one being turned (4: none) */
/* CZ-1: a wave of dots. BRIGHT bends it, MOTION bends and unbends it, DETUNE a second one parts from it, LENGTH how far it gets */
static void punto_view_cz(const float *k)
{
    float bend = h1_sat(k[0] * (1.0f - k[1] * 0.6f) + k[1] * 0.6f * (0.5f + 0.5f * h1_sin(punto_turns(2222))) + 0.25f * k[1] * punto_fade(3.0f));
    float piv = 0.5f - 0.46f * bend, high = 33.0f * (1.0f + 0.05f * punto_fade(5.0f)), x, p, o, env;
    uint32_t i, q;
    for (q = k[2] < 0.02f ? 1u : 0u; q < 2u; q++) for (i = 0; i < 48u; i++) {
        x = (float)i * (1.0f / 47.0f);
        env = h1_exp2(-x * (5.2f - 5.0f * k[3]));
        o = q ? 0 : k[2] * (0.32f + 0.1f * h1_sin(punto_turns(3400)));
        p = x * 2.5f + o; p -= h1_floor(p);
        p = p < piv ? p / piv * 0.5f : 0.5f + (p - piv) / (1.0f - piv) * 0.5f;
        punto_dot(6.0f + x * 228.0f, 43.0f + h1_sin(p + 0.25f) * env * high, (q ? 3.6f : 2.0f) * (0.45f + 0.55f * env), !q ? PU_MID : p < 0.5f ? PU_ACC : PU_INK);
    }
}
/* SID: three shapes of pixels. WAVE what they are: hills, teeth, towers, sand; WIDTH the towers', RESO rings that leave
 * their tips (it whistles), DRIVE pushes them against the ceiling, where they are squashed and glow */
static void punto_view_px(int32_t x, int32_t y, uint16_t c) { cv_rect(x * 5, y * 5, 4, 4, c); }
static void punto_view_sid(const float *k, uint32_t wave, uint32_t hot)
{
    static const uint8_t AT[3] = {8, 24, 40};
    float push = 1.0f + 0.12f * punto_fade(5.0f), tall = (8.0f + 9.0f * k[3]) * push, u, r, a, h;
    int32_t half = wave == 2u ? 1 + (int32_t)(6.0f * k[1] + 0.5f) : 2, squash = k[3] > 0.02f ? 3 + (int32_t)(4.0f * k[3]) : 0, tip = tall > 15.0f ? 2 : 17 - (int32_t)tall, q, i, j, x, y, m;
    if (wave == 3u) tip = 8 - (int32_t)(6.0f * k[3]);
    for (x = 0; x < 48; x += 2) punto_view_px(x, 0, k[3] > 0.35f || hot == 3u ? PU_ACC : PU_OFF);
    for (q = 0; q < 3; q++) {                    /* the rings, behind */
        m = k[2] < 0.03f || (wave == 3u && q != 1) ? 0 : 1 + (int32_t)(2.0f * k[2] + 0.5f);
        for (j = 0; j < m; j++) {
            u = punto_turns(1500) + (float)j / (float)m + 0.13f * (float)q; u -= h1_floor(u);
            r = (wave == 2u ? (float)half + 0.5f : 2.0f) + u * (2.0f + 6.0f * k[2]);
            a = (1.0f - u) * (0.35f + 0.65f * k[2]);
            if (a < 0.1f) continue;
            for (i = 0; i <= 40; i++) {
                h = (float)i * (1.0f / 80.0f);   /* half a turn, over the tip */
                x = (int32_t)((float)AT[q] - (wave == 1u ? 6.0f : 0) - r * h1_sin(h + 0.25f) * (wave == 3u ? 2.6f : 1.0f) + 0.5f);
                y = (int32_t)((float)tip - 0.5f - (r - (float)half + 0.5f) * h1_sin(h));
                if (x >= 0 && x < 48 && y > 0 && y < 17) punto_view_px(x, y, hot == 2u ? PU_ACC : a > 0.4f ? PU_MID : PU_OFF);
            }
        }
    }
    if (wave == 3u) {
        uint32_t now = fm1_ms / 110u;
        for (x = 0; x < 48; x++) {
            m = (int32_t)((3.0f + 9.0f * punto_dice((uint32_t)x + now * 131u)) * (1.0f + 1.1f * k[3]) * push);
            for (j = 0; j < m && j < 15; j++) if (punto_dice((uint32_t)(x * 31 + j) + now * 977u) < 0.55f)
                punto_view_px(x, 16 - j, hot == 0u || 16 - j < squash ? PU_ACC : PU_INK);
        }
        return;
    }
    for (q = 0; q < 3; q++) for (i = -7; i <= 7; i++) {
        h = wave == 0 ? tall * 0.92f * h1_sin(0.25f + (float)i * (1.0f / 30.4f)) : wave == 1u ? i < -6 ? 0 : tall * (1.0f - (float)(i + 6) * (1.0f / 13.0f)) : i > -half && i < half ? tall * 0.92f : 0;
        for (j = 0; (float)j < h && j < 15; j++) {
            y = 16 - j;
            m = (float)(j + 1) >= h || j == 14 || (wave == 2u && (i == half - 1 || i == 1 - half));       /* (its edge) */
            punto_view_px(AT[q] + i, y, (h > 15.0f && y < squash) || (hot == 0u && m) || (hot == 1u && wave == 2u && (i == half - 1 || i == 1 - half)) || (hot == 3u && (float)j > h - 3.0f) ? PU_ACC : PU_INK);
        }
    }
    if (k[3] > 0.55f)                            /* squashed: it spreads under the ceiling */
        for (q = 0; q < 3; q++) for (y = 2; y < 4; y++) for (i = 1; i <= (int32_t)((k[3] - 0.55f) * 5.0f + 0.5f) - (y - 2); i++) {
            m = wave == 2u ? half - 1 : 2;
            if (wave != 1u) punto_view_px(AT[q] - m - i, y, PU_ACC);
            punto_view_px(AT[q] + (wave == 1u ? -4 : m) + i, y, PU_ACC);
        }
}
/* PROPHET: two rows, an oscillator each. WIDTH A, B how wide their blocks are, MIX one grows and the other goes, TUNE B
 * more of them (higher) or fewer */
static void punto_view_p5(const float *k)
{
    uint32_t q, i;
    int32_t j;
    int both = punto_own_works(song.sel, 2);
    float rate = h1_exp2((k[3] * 48.0f - 24.0f) * (1.0f / 24.0f)), n, w, lev, t, x, p;
    for (q = 0; q < 2u; q++) {
        n = q ? 4.0f * rate : 4.0f; w = 0.06f + 0.88f * k[q];
        lev = !both ? q ? 0.4f : 1.0f : h1_sat(q ? k[2] * 2.0f : 2.0f - k[2] * 2.0f);     /* (B not heard, only what it does to A: small and gray) */
        t = punto_turns(5200);
        for (i = 0; i < 40u; i++) {
            x = (float)i * (1.0f / 39.0f);
            p = x * n - t + 1.0f; p -= h1_floor(p);
            for (j = -1; j < 2; j++)
                punto_dot(6.0f + x * 228.0f, (q ? 64.0f : 21.0f) + 13.0f * (float)j, p < w ? 1.2f + 3.6f * lev * (1.0f + 0.2f * punto_fade(5.0f)) : 1.1f, p < w && lev > 0.03f ? !q ? PU_INK : both ? PU_ACC : PU_MID : PU_OFF);
        }
    }
}
/* FM: a point goes round another, that bends its way. FEEDBACK the middle one grows and the way gets rough, DEPTH how far
 * it is bent, RATIO how many times, DETUNE a second way beside it */
static void punto_view_fm(const float *k)
{
    float n = h1_floor(2.0f + 7.0f * k[2] + 0.5f), dep = k[1] * (0.6f + 0.4f * punto_fade(1.5f)), turn = punto_turns(40000), a, o, e, r;
    uint32_t q, i;
    for (q = k[3] < 0.02f ? 1u : 0u; q < 2u; q++) for (i = 0; i < 64u; i++) {
        a = (float)i * (1.0f / 64.0f);
        o = q ? 0 : k[3] * (0.09f + 0.02f * h1_sin(punto_turns(1900)));
        e = h1_sin(n * (a + o) + turn);
        e = h1_sin(n * (a + o) + turn + k[0] * 0.3f * e);
        r = 1.0f + dep * 0.55f * e;
        punto_dot(120.0f + 72.0f * r * h1_sin(a + o), 43.5f + 24.0f * r * h1_sin(a + o + 0.25f), q ? 2.2f + 0.8f * dep * (e + 1.0f) : 1.5f, !q ? PU_MID : e > 0.55f ? PU_ACC : PU_INK);
    }
    a = punto_turns(2400);
    punto_dot(120.0f + 110.0f * h1_sin(a), 43.5f + 37.0f * h1_sin(a + 0.25f), 4.0f + 2.0f * punto_fade(5.0f), PU_ACC);
    punto_dot(120.0f, 43.5f, 3.0f + 7.0f * k[0] * (1.0f + 0.2f * punto_fade(5.0f)), PU_INK);
}
static PU_APART void punto_view(uint32_t page)
{
    float k[4];
    uint32_t i, top, ms = fm1_ms - pview.ms, own = punto_own_of(song.sel);
    punto_view_note();
    if (pview.shown == page + 1u && ms < PU_VIEW_MS) return;
    pview.ms = fm1_ms;
    pview.shown = (uint8_t)(page + 1u);
    for (i = 0; i < 4u; i++) k[i] = (float)punto_own(song.sel, i) / (float)punto_own_max(song.sel, i);
    if (ms > 100u) ms = 100;
    if (page == PU_CHAR) pview.lava += (float)ms * 0.001f * (0.4f + 3.4f * k[1]);
    if (pview.lava > 10000.0f) pview.lava = 0;
    for (top = 0; top < PU_VIEW_H; top += cv_rows) {
        cv_begin_band(240, PU_VIEW_H, PU_BG, top);
        if (page == PU_EDIT) punto_view_filter(psnd.v[song.sel]);
        else if (page == PU_EDIT2) punto_view_fx(psnd.v[song.sel]);
        else if (own != PO_H1) {
            if (own == PO_CZ) punto_view_cz(k);
            else if (own == PO_SID) punto_view_sid(k, punto_own(song.sel, 0), pu.kk >= 2u && pu.kk < 6u ? pu.kk - 2u : 4u);
            else if (own == PO_P5) punto_view_p5(k);
            else punto_view_fm(k);
        } else switch (h1_synth((uint32_t)trk[song.sel].p[P_E0])) {
        case H1_LAVA: punto_view_lava(k); break;
        case H1_INK: punto_view_ink(k); break;
        case H1_URCHIN: punto_view_urchin(k); break;
        case H1_PIP: punto_view_pip(k); break;
        default: punto_view_haunt(k);
        }
        cv_blit_band(0, PU_VIEW_Y);
    }
}
