/* SPDX-License-Identifier: GPL-3.0-only
 * PUNTO-1: the look (included by punto_ui.c): the themes, and what is drawn with dots: the power-on, the credits. */
/* a theme: background, light, accent; the grays are between the first two */
typedef struct { const char *name; uint16_t bg, ink, acc; } punto_theme_t;
static const punto_theme_t PU_THEME[] = {
    {"GOLD", RGB(0x00, 0x00, 0x00), RGB(0xFF, 0xFF, 0xFF), RGB(0xF4, 0xB7, 0x1E)},
    {"VAPOR", RGB(0x1A, 0x0B, 0x3A), RGB(0x9F, 0xF3, 0xFF), RGB(0xFF, 0x62, 0xC8)},
    {"LAVA", RGB(0x19, 0x06, 0x03), RGB(0xFF, 0xE6, 0xD2), RGB(0xFF, 0x7A, 0x1A)},
    {"ABYSS", RGB(0x03, 0x18, 0x2B), RGB(0xDF, 0xF4, 0xFF), RGB(0x2F, 0xD9, 0xC0)},
    {"POCKET", RGB(0x0D, 0x24, 0x12), RGB(0xC9, 0xE3, 0x6B), RGB(0xF4, 0xFF, 0xD0)},
    {"PAPER", RGB(0xF1, 0xEB, 0xDC), RGB(0x1C, 0x1A, 0x17), RGB(0xD9, 0x54, 0x1E)},
};
_Static_assert(NELEM(PU_THEME) == PUNTO_THEMES, "every theme can be saved");
static void punto_theme(uint32_t i)
{
    const punto_theme_t *t = &PU_THEME[i < NELEM(PU_THEME) ? i : 0u];
    ux.mono = 0;                                 /* (Melodee's black and white palette makes every colour gray) */
    pc.bg = t->bg; pc.ink = t->ink; pc.acc = t->acc;
    pc.mid = ux_mix(t->bg, t->ink, 54);
    pc.off = ux_mix(t->bg, t->ink, 31);
    pc.low = ux_mix(t->bg, t->ink, 22);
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
