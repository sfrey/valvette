/* SPDX-License-Identifier: GPL-3.0-only */
/* Valvette screens: the cabinet (a glowing tube, the model, the tune's dial, the tab rockers), the big tab bank,
 * the knob bar.
 *
 *   y   0..21   the top bar: the page, or what the band is playing; the tune code at the right
 *   y  22..199  the cabinet (or the tab bank, the songbook, the code)
 *   y 200..239  the four knobs: name above, value below
 *
 * Colours: walnut brown, cream, brass, one warm amber for "lit" and "this one". High contrast, nothing flashes. */
#pragma once
#include <stdint.h>

#define C_BG    RGB(26, 17, 12)
#define C_BAR   RGB(44, 30, 21)
#define C_CREAM RGB(246, 236, 214)
#define C_BRASS RGB(206, 170, 100)
#define C_SLATE RGB(112, 92, 72)
#define C_MUTED RGB(196, 178, 150)
#define C_AMBER RGB(255, 182, 72)
#define C_GLASS RGB(150, 176, 170)
#define C_INK   RGB(30, 18, 8)

#define VT_FY0 22u
#define VT_FY1 200u

/* text helpers */
static void vt_cat(char *d, const char *s, uint32_t cap)
{
    uint32_t n = 0;
    while (d[n] && n + 1u < cap) n++;
    while (*s && n + 1u < cap) d[n++] = *s++;
    d[n] = 0;
}
static void vt_utoa(char *d, uint32_t v)
{
    char t[12];
    uint32_t n = 0, i = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 11u);
    while (n) d[i++] = t[--n];
    d[i] = 0;
}

static uint16_t vt_mix(uint16_t a, uint16_t b, uint32_t t)   /* a .. b, t 0..255 */
{
    uint32_t ra = a >> 11, ga = (a >> 5) & 63u, ba = a & 31u, rb = b >> 11, gb = (b >> 5) & 63u, bb = b & 31u;
    uint32_t r = (ra * (255u - t) + rb * t) / 255u, g = (ga * (255u - t) + gb * t) / 255u, bl = (ba * (255u - t) + bb * t) / 255u;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}
static void vt_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t y, x;
    for (y = -r; y <= r; y++) {
        for (x = 0; x * x + y * y <= r * r; x++) {}
        cv_rect(cx - x + 1, cy + y, 2 * x - 1, 1, c);
    }
}
static void vt_ring(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t a;
    for (a = 0; a < 64; a++) {                   /* 64 points on the circle, joined */
        int32_t x0 = cx + (VT_SINE[(a * 16 + 256) & 1023] * r) / 32767, y0 = cy + (VT_SINE[(a * 16) & 1023] * r) / 32767;
        int32_t x1 = cx + (VT_SINE[((a + 1) * 16 + 256) & 1023] * r) / 32767, y1 = cy + (VT_SINE[((a + 1) * 16) & 1023] * r) / 32767;
        cv_line(x0, y0, x1, y1, c);
    }
}
static void vt_text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

/* the battery, at the right of the top bar: -1 not read (nothing drawn), 0..3 bars, 4 = on USB power */
#ifndef VT_BATT_INIT
#define VT_BATT_INIT -1
#endif
static int8_t vt_batt = VT_BATT_INIT;
#define VT_BATT_W 22
static void vt_draw_batt(void)
{
    int32_t x = 215, y = 6, k;
    uint16_t c = vt_batt == 4 ? C_BRASS : vt_batt == 0 ? C_AMBER : C_MUTED;
    cv_rect(x, y, 17, 1, c); cv_rect(x, y + 10, 17, 1, c);
    cv_rect(x, y, 1, 11, c); cv_rect(x + 16, y, 1, 11, c);
    cv_rect(x + 17, y + 3, 2, 5, c);
    for (k = 0; k < 3; k++)
        if (vt_batt == 4 || k < vt_batt) cv_rect(x + 2 + k * 5, y + 2, 4, 7, c);
}
static void vt_draw_bar(const char *left, const char *right, uint16_t lc)
{
    int32_t rx = 234 - (vt_batt >= 0 ? VT_BATT_W : 0);
    cv_begin(240, 22, C_BAR);
    cv_text(6, 3, &FONT_S, left, lc);
    cv_text(rx - text_w(&FONT_S, right), 3, &FONT_S, right, C_MUTED);
    if (vt_batt >= 0) vt_draw_batt();
    cv_blit(0, 0);
}
static void vt_draw_knobs(const char *const lbl[4], char val[4][12], int32_t touched)
{
    uint32_t k;
    cv_begin(240, 40, C_BAR);
    for (k = 0; k < 4u; k++) {
        int32_t x = (int32_t)k * 60, w;
        uint16_t c = (int32_t)k == touched ? C_AMBER : C_CREAM;
        w = text_w(&FONT_S, lbl[k]);
        cv_text(x + (60 - w) / 2, 2, &FONT_S, lbl[k], C_MUTED);
        w = text_w(&FONT_S, val[k]);
        cv_text(x + (60 - w) / 2, 21, &FONT_S, val[k], c);
        if (k) cv_rect(x, 6, 1, 28, C_SLATE);
    }
    cv_blit(0, 200);
}

/* the tube: glass, the plates, the filament (glow 0 cold .. 255 bright), the brass base; (x, y) its top left */
static void vt_draw_tube(int32_t x, int32_t y, uint32_t glow)
{
    uint16_t fil = vt_mix(RGB(90, 40, 16), C_AMBER, glow), halo = vt_mix(C_BG, RGB(120, 60, 20), glow);
    int32_t k;
    vt_disc(x + 25, y + 16, 15, C_BAR);          /* the glass's dome */
    cv_rect(x + 10, y + 16, 31, 66, C_BAR);
    vt_disc(x + 25, y + 52, 13 + (int32_t)(glow >> 6), halo);   /* the glow inside */
    vt_ring(x + 25, y + 16, 15, C_GLASS);
    cv_rect(x + 10, y + 16, 1, 66, C_GLASS);
    cv_rect(x + 40, y + 16, 1, 66, C_GLASS);
    cv_rect(x + 17, y + 26, 5, 46, C_SLATE);     /* the plates */
    cv_rect(x + 29, y + 26, 5, 46, C_SLATE);
    for (k = 0; k < 3; k++) cv_rect(x + 24, y + 30 + k * 14, 3, 12, fil);   /* the filament */
    cv_rect(x + 23, y + 28, 5, 1, fil);
    cv_rect(x + 6, y + 82, 39, 12, C_BRASS);     /* the base */
    cv_rect(x + 6, y + 86, 39, 1, C_SLATE);
    for (k = 0; k < 4; k++) cv_rect(x + 12 + k * 8, y + 94, 2, 5, C_MUTED);
}

/* a row of tab rockers: n tabs from first, at (x0, y), each w x h; lit = on */
static uint16_t vt_ui_half;                     /* the tabs pulled only part way (drawn half filled) */
static void vt_draw_tab_row(uint32_t mask, uint32_t first, uint32_t n, int32_t x0, int32_t y, int32_t w, int32_t h, int32_t gap,
                            int32_t key_hint)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        uint32_t t = first + i, on = mask >> t & 1u, half = on && (vt_ui_half >> t & 1u);
        int32_t x = x0 + (int32_t)i * (w + gap);
        const char *ab = VT_TABS[t].abbr;
        if (on && !half) cv_rect(x, y, w, h, C_AMBER);
        else {
            uint16_t c = half ? C_AMBER : C_SLATE;
            cv_rect(x, y, w, 1, c); cv_rect(x, y + h - 1, w, 1, c);
            cv_rect(x, y, 1, h, c); cv_rect(x + w - 1, y, 1, h, c);
            if (half) cv_rect(x, y + h / 2, w, h - h / 2, C_AMBER);   /* half way down */
        }
        vt_text_c(x + w / 2, y + (key_hint ? 4 : (h - 16) / 2), &FONT_S, ab, on && !half ? C_INK : half ? (key_hint ? C_AMBER : C_CREAM) : C_MUTED);
        if (key_hint) {
            static const char *const KEYS[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            vt_text_c(x + w / 2, y + h - 20, &FONT_S, KEYS[t % 12u], on ? C_INK : C_SLATE);
        }
    }
}

typedef struct {
    const char *model, *preset, *line2;          /* line2: "MUSETTE  F MINOR" */
    char chord[12];
    uint32_t glow, tabs;
    int32_t bar, nbars;                          /* where the tune is (-1: stopped) */
    uint8_t sec_of[9];                           /* the dial's segments: intro, 8 phrases (SEC_*) ... */
} vt_view_t;

static void vt_draw_cabinet_strip(const vt_view_t *v)
{
    int32_t x0 = 12, x1 = 228, k;
    vt_draw_tube(12, 26, v->glow);
    cv_text(72, 28, &FONT_L, v->model, C_CREAM);
    cv_text(74, 64, &FONT_S, v->preset, C_BRASS);
    cv_text(74, 84, &FONT_S, v->line2, C_MUTED);
    if (v->chord[0]) {
        cv_text(74, 104, &FONT_S, "CHORD", C_SLATE);
        cv_text(126, 104, &FONT_S, v->chord, C_AMBER);
    }
    /* the dial: intro, A A B A, A A B A, the ending */
    cv_rect(x0, 146, x1 - x0, 1, C_SLATE);
    for (k = 0; k <= 9; k++) {
        int32_t bar = k == 0 ? 0 : (int32_t)VT_INTRO + (k - 1) * 8, x = x0 + bar * (x1 - x0) / 72;
        if (k == 9) x = x0 + (72 - 4) * (x1 - x0) / 72;
        cv_rect(x, 141, 1, 6, C_SLATE);
    }
    cv_rect(x1 - 1, 141, 1, 6, C_SLATE);
    for (k = 0; k < 8; k++) {
        static const char *const L[8] = {"A", "A", "B", "A", "A", "A", "B", "A"};
        int32_t xa = x0 + ((int32_t)VT_INTRO + k * 8) * (x1 - x0) / 72, xb = x0 + ((int32_t)VT_INTRO + k * 8 + 8) * (x1 - x0) / 72;
        int32_t cur = v->bar >= 0 && v->bar >= (int32_t)VT_INTRO + k * 8 && v->bar < (int32_t)VT_INTRO + k * 8 + 8;
        vt_text_c((xa + xb) / 2, 123, &FONT_S, L[k], cur ? C_AMBER : C_MUTED);
    }
    if (v->bar >= 0) {
        int32_t x = x0 + (v->bar * (x1 - x0) * 4 + 2) / (v->nbars * 4);
        cv_rect(x - 1, 138, 3, 14, C_AMBER);
    }
    /* the tab rockers */
    vt_draw_tab_row(v->tabs, 0, 6, 3, 158, 38, 18, 1, 0);
    vt_draw_tab_row(v->tabs, 6, 6, 3, 179, 38, 18, 1, 0);
}

static void vt_strip_begin(uint32_t y0, uint32_t h) { cv_begin(240, h, C_BG); cv_oy = -(int32_t)y0; }
static void vt_strip_end(uint32_t y0) { cv_oy = 0; cv_blit(0, y0); }

static void vt_draw_cabinet(const vt_view_t *v)
{
    uint32_t y0;
    for (y0 = VT_FY0; y0 < VT_FY1; y0 += 60u) {
        vt_strip_begin(y0, VT_FY1 - y0 < 60u ? VT_FY1 - y0 : 60u);
        vt_draw_cabinet_strip(v);
        vt_strip_end(y0);
    }
}

/* the big tab bank (TABS page): three rows of four, each with the key that switches it */
static void vt_draw_tab_bank(uint32_t mask)
{
    uint32_t y0;
    for (y0 = VT_FY0; y0 < VT_FY1; y0 += 60u) {
        vt_strip_begin(y0, VT_FY1 - y0 < 60u ? VT_FY1 - y0 : 60u);
        vt_text_c(120, 26, &FONT_S, "C4-B4: FULL, HALF, OFF", C_MUTED);
        vt_draw_tab_row(mask, 0, 4, 6, 46, 54, 46, 4, 1);
        vt_draw_tab_row(mask, 4, 4, 6, 97, 54, 46, 4, 1);
        vt_draw_tab_row(mask, 8, 4, 6, 148, 54, 46, 4, 1);
        vt_strip_end(y0);
    }
}

/* the boot splash: the tube warms up, the name appears (any key skips it) */
static void vt_draw_splash_frame(uint32_t f)   /* f = 0..15 */
{
    uint32_t y0;
    for (y0 = 0; y0 < 240u; y0 += 60u) {
        cv_begin(240, 60, C_BG);
        cv_oy = -(int32_t)y0;
        vt_draw_tube(95, 30, f * 17u);
        if (f > 5u) {
            uint16_t c = vt_mix(C_BG, C_CREAM, f > 11u ? 255u : (f - 5u) * 42u);
            static const char ver[] = APP_VER " BETA";   /* (no V: it is not right after the name) */
            vt_text_c(120, 150, &FONT_L, "VALVETTE", c);
            vt_text_c(120, 186, &FONT_S, ver, vt_mix(C_BG, C_MUTED, f > 11u ? 255u : (f - 5u) * 42u));
            vt_text_c(120, 206, &FONT_S, "A TUBE KEYBOARD", vt_mix(C_BG, C_SLATE, f > 11u ? 255u : (f - 5u) * 42u));
        }
        cv_oy = 0;
        cv_blit(0, y0);
    }
}
