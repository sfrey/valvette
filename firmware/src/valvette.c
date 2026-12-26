/* SPDX-License-Identifier: GPL-3.0-only */
/* Valvette: a 1950s tube keyboard and its bandstand, for the M-VAVE FM-1. Inspired by the expressive monophonic
 * tube keyboards of the 1940s and 50s (Georges Jenny's Ondioline above all): a single nasal, vocal lead voice that
 * you shape with your hands (a key that swells, a key you rock sideways, a knee lever), a bank of filter tabs, and
 * a small band that plays along. Built on the Dinghy / Felucca / SLOOP platform (Leo Kuroshita, isod89, zvenson)
 * and GAZE-1's FM-1 Live support, from 6snowflake7's code.
 *
 * Rules of the road: integers only, no float, no 64-bit division (docs/RULES.md). */

#define APP_NAME "VALVETTE"
static void app_idle(void);
#define LCD_IDLE app_idle
#define CV_MAX (240u * 60u)
#include "platform.c"
#if BOARD_SMK37
#include "smk_wheel.h"
#endif

#if defined(DINGHY_WASM) || defined(DINGHY_HOST)
#define VT_POOL
#else
#define VT_POOL __attribute__((section(".pool")))
#endif
#include "vt_dsp.h"
#include "vt_band.h"
#include "vt_presets.h"
#include "vt_ui.h"

/* ------------------------------------------------------------------------------------------------ state */

enum { PG_PLAY, PG_TABS, PG_VOICE, PG_TOUCH, PG_VIB, PG_CAB, PG_BAND, PG_MIX, PG_BOOK, PG_CODE, PG_REPEAT, PG_GLOBAL, PG_OCTAVES, PG_COUNT };
static const char *const VT_PAGE_NAMES[PG_COUNT] = {
    "PLAY", "TABS", "VOICE", "TOUCH", "VIBRATO", "CABINET", "BAND", "MIX", "SONGBOOK", "CODE", "MORE", "GLOBAL", "OCTAVES"};

#define VT_NBOOK 8u
typedef struct {
    uint8_t version, preset, midi_ch, start_quiet;
    int8_t oct;
    uint8_t key_over, bpm_over, lead_mode;       /* BAND: key 0 = the tune's (1..24: C, Cm, C#, ...), bpm 0 = the tune's */
    uint8_t style;                               /* the style now (as the tune) */
    uint8_t lvl_lead, lvl_bass, lvl_chords, lvl_drums, volume;
    uint8_t next, feel, book_sel, pad0;
    vt_code_t code;
    vt_code_t book[VT_NBOOK];
    vt_patch_t patch;
    uint16_t tabset[4];                          /* TABS: four combinations kept (bit 15: kept; 0: empty) */
    uint8_t count_in, tune, pad2, pad3;          /* tune: 0..100, 50 = A440 (cents + 50) */
    vt_theme_t theme;                            /* the THEME you played (spb 0: none yet) */
} vt_store_t;
#define VT_STORE_VERSION 4u
#define VT_DICE_BLOB 7u                          /* the start-up dice (blob 7 of NBLOB) */

static vt_store_t g;
static vt_patch_t *const gp = &g.patch;
static uint8_t g_page, g_dirty, g_touched = 255, g_save_pending;
static uint32_t g_toast_ms, g_sel_tap_ms, g_toast_len = 1600u;
static uint8_t g_was_playing;
static vt_code_t g_edit;
static uint8_t g_edit_place, g_empty_n;
static uint32_t g_empty_ms;
static volatile uint32_t vt_cpu_now, vt_cpu_peak, vt_cpu_over;
static char g_toast[40];
static uint32_t g_rng = 0x2545F491u;
static uint32_t g_idle_ok;
static int32_t g_drawn_bar = -2;
static uint32_t g_drawn_glow;
static uint8_t g_moves;
static int32_t g_batt_raw = -1;                 /* the battery input, raw (hold HOME to read it) */
static uint32_t g_home_ms, g_knee_ms;
static uint8_t g_home_held;                          /* the moves held (bits), for the lights */
enum { D_BAR = 1, D_MAIN = 2, D_KNOBS = 4, D_ALL = 7 };

static uint32_t vt_rand_m(void)
{
    uint32_t x = g_rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g_rng = x;
    return x;
}

static void vt_toast(const char *s)
{
    g_toast[0] = 0;
    vt_cat(g_toast, s, sizeof g_toast);
    g_toast_ms = fm1_ms ? fm1_ms : 1u;
    g_toast_len = 1600u;
    g_dirty |= D_BAR;
#ifdef FM1_LIVE_SUPPORT
    fm1_live_sr_say(1u, s);
#endif
}

/* ------------------------------------------------------------------------------------------------ knobs */

enum { K_PCT, K_WAVE, K_STYLE, K_KEY, K_BPM, K_LM, K_ONOFF, K_MIDI, K_RATE, K_SLOT, K_NONE, K_START, K_MODEL, K_THEME, K_TUNE };
typedef struct { const char *lbl; uint8_t kind; uint8_t *p; } vt_knob_t;
static const vt_knob_t VT_KNOBS[PG_COUNT][4] = {
    {{"KNEE", K_PCT, &g.patch.knee}, {"PRESS", K_PCT, &g.patch.press}, {"HAND", K_PCT, &g.patch.hand}, {"VOLUME", K_PCT, &g.volume}},
    {{"BRIGHT", K_PCT, &g.patch.bright}, {"BODY", K_PCT, &g.patch.body}, {"AIR", K_PCT, &g.patch.air}, {"VOWEL", K_PCT, &g.patch.vowel}},
    {{"WAVE", K_WAVE, &g.patch.wave}, {"SUB 1", K_PCT, &g.patch.sub1}, {"SUB 2", K_PCT, &g.patch.sub2}, {"DRIFT", K_PCT, &g.patch.drift}},
    {{"ATTACK", K_PCT, &g.patch.atk}, {"PERC", K_PCT, &g.patch.perc}, {"RELEASE", K_PCT, &g.patch.rel}, {"GLIDE", K_PCT, &g.patch.glide}},
    {{"HAND", K_PCT, &g.patch.hand}, {"RATE", K_PCT, &g.patch.rate}, {"AUTO", K_PCT, &g.patch.autovib}, {"TREMOLO", K_PCT, &g.patch.trem}},
    {{"ROOM", K_PCT, &g.patch.room}, {"ECHO", K_PCT, &g.patch.echo}, {"TUBE", K_PCT, &g.patch.tube}, {"SPEAKER", K_PCT, &g.patch.speaker}},
    {{"STYLE", K_STYLE, &g.style}, {"KEY", K_KEY, &g.key_over}, {"BPM", K_BPM, &g.bpm_over}, {"LEAD", K_LM, &g.lead_mode}},
    {{"LEAD", K_PCT, &g.lvl_lead}, {"BASS", K_PCT, &g.lvl_bass}, {"CHORDS", K_PCT, &g.lvl_chords}, {"DRUMS", K_PCT, &g.lvl_drums}},
    {{"SLOT", K_SLOT, &g.book_sel}, {"", K_NONE, 0}, {"", K_NONE, 0}, {"", K_NONE, 0}},
    {{"PLACE", K_NONE, 0}, {"CHAR", K_NONE, 0}, {"", K_NONE, 0}, {"", K_NONE, 0}},
    {{"REPEAT", K_ONOFF, &g.patch.rep_on}, {"RATE", K_RATE, &g.patch.rep_rate}, {"COUNT-IN", K_ONOFF, &g.count_in}, {"THEME", K_THEME, &g.theme.on}},
    {{"MIDI", K_MIDI, &g.midi_ch}, {"FEEL", K_PCT, &g.feel}, {"START", K_START, &g.start_quiet}, {"NEXT", K_ONOFF, &g.next}},
    {{"TUNE", K_TUNE, &g.tune}, {"SUB 1", K_PCT, &g.patch.sub1}, {"8VA", K_PCT, &g.patch.up1}, {"15MA", K_PCT, &g.patch.up2}},
};

static uint32_t vt_kind_max(uint32_t kind)
{
    switch (kind) {
    case K_WAVE: return VT_NWAVES - 1u;
    case K_STYLE: return ST_COUNT - 1u;
    case K_KEY: return 24u;
    case K_BPM: return 200u;
    case K_LM: return LM_COUNT - 1u;
    case K_ONOFF: case K_START: case K_THEME: return 1u;
    case K_TUNE: return 100u;
    case K_MIDI: return 16u;
    case K_RATE: return 3u;
    case K_SLOT: return VT_NBOOK - 1u;
    case K_MODEL: return MD_COUNT - 1u;
    case K_NONE: return 0u;
    default: return 127u;
    }
}
static void vt_keysc_text(uint32_t ks, char *s, uint32_t cap)   /* key * 2 + minor -> "F#m" */
{
    vt_cat(s, VT_NOTE_NAMES[(ks >> 1) % 12u], cap);
    if (ks & 1u) vt_cat(s, "m", cap);
}
static void vt_knob_text(uint32_t kind, uint32_t v, char *s)
{
    static const char *const RATE[4] = {"1/4", "1/8", "1/16", "1/16T"};
    s[0] = 0;
    switch (kind) {
    case K_WAVE: vt_cat(s, VT_WAVES[v % VT_NWAVES].abbr, 12); break;
    case K_STYLE: vt_cat(s, VT_STYLES[v % ST_COUNT].abbr, 12); break;
    case K_KEY: if (!v) vt_cat(s, "AUTO", 12); else vt_keysc_text(v - 1u, s, 12); break;
    case K_BPM: if (v < 40u) vt_cat(s, "AUTO", 12); else vt_utoa(s, v); break;
    case K_LM: vt_cat(s, VT_LM_NAMES[v % LM_COUNT], 12); break;
    case K_ONOFF: vt_cat(s, v ? "ON" : "OFF", 12); break;
    case K_THEME: vt_cat(s, !g.theme.spb ? "NONE" : v ? "ON" : "OFF", 12); break;
    case K_TUNE: {                                /* "+12 C", "0 C", "-7 C": cents from A440 */
        char n[6];
        if (v > 50u) vt_cat(s, "+", 12); else if (v < 50u) vt_cat(s, "-", 12);
        vt_utoa(n, v > 50u ? v - 50u : 50u - v); vt_cat(s, n, 12); vt_cat(s, " C", 12);
        break;
    }
    case K_START: vt_cat(s, v ? "QUIET" : "PLAY", 12); break;
    case K_MIDI: if (!v) vt_cat(s, "OMNI", 12); else vt_utoa(s, v); break;
    case K_RATE: vt_cat(s, RATE[v & 3u], 12); break;
    case K_SLOT: vt_utoa(s, v + 1u); break;
    case K_MODEL: vt_cat(s, VT_MODEL_ABBR[v % MD_COUNT], 12); break;
    case K_NONE: break;
    default: vt_utoa(s, (v * 100u + 63u) / 127u); break;
    }
}

/* ------------------------------------------------------------------------------------------------ tunes */

static void vt_apply_params(void)
{
    vt_params_t *p = (vt_params_t *)&vt_p;
    p->wave = gp->wave; p->sub1 = gp->sub1; p->sub2 = gp->sub2; p->drift = gp->drift;
    p->atk = gp->atk; p->perc = gp->perc; p->rel = gp->rel; p->glide = gp->glide;
    p->hand = gp->hand; p->rate = gp->rate; p->autovib = gp->autovib; p->trem = gp->trem;
    p->room = gp->room; p->echo = gp->echo; p->tube = gp->tube; p->speaker = gp->speaker;
    p->bright = gp->bright; p->body = gp->body; p->air = gp->air; p->vowel = gp->vowel;
    p->knee = gp->knee; p->press = gp->press;
    p->rep_on = gp->rep_on; p->rep_rate = gp->rep_rate; p->quarter = gp->quarter;
    p->tabs = gp->tabs;
    p->up1 = gp->up1; p->up2 = gp->up2;
    { uint32_t t; for (t = 0; t < 12u; t++) p->tabcut[t] = gp->tabcut[t]; }
    p->lvl_lead = g.lvl_lead; p->lvl_bass = g.lvl_bass; p->lvl_chords = g.lvl_chords; p->lvl_drums = g.lvl_drums;
    p->volume = g.volume;
    p->feel = g.feel;
    vt_bpm_over = g.bpm_over >= 40u ? g.bpm_over : 0u;
    vt_count_in = g.count_in;
    {   /* TUNE: cents, and 2^(c/1200) as Q16 for the band (a quadratic: within 0.01 cent over +-50) */
        int32_t c = (int32_t)(g.tune > 100u ? 100u : g.tune) - 50;
        vt_tune_c = c;
        vt_tune_mul = (uint32_t)(65536 + (c * 37856) / 1000 + (c * c * 11) / 1000);
    }
    vt_lead_mode = g.lead_mode;
}

static void vt_load_preset(uint32_t i)
{
    g.preset = (uint8_t)(i % VT_NPRESETS);
    g.patch = VT_PRESETS[g.preset];
    g_dirty |= D_ALL;
}
/* settings saved with Bagpipe as 0.2 first shipped it (it buzzed: NASAL, BRIGHT) take the new one; your own changes stay */
static void vt_refresh_preset(void)
{
    const vt_patch_t *p = &g.patch;
    if (g.preset != 16u || p->wave != 4u || p->tabs != (T_OBOE | T_BRITE)) return;
    if ((p->sub2 == 36u && p->tube == 50u && p->bright == 110u) || (p->sub2 == 0u && p->tube == 40u && p->bright == 100u)) vt_load_preset(16u);
}

/* compose a code into the other score, and play it (or keep it ready) */
static void vt_take_code(vt_code_t code, uint32_t play)
{
    if (vt_seq_req) return;                      /* (the audio has not taken the last one yet) */
    vt_theme = g.theme;
    vt_compose(&vt_scores[vt_seq_cur ^ 1u], code, g.lead_mode);
    g.code = code;
    g.style = (uint8_t)(VT_CODE_STYLE(code) % ST_COUNT);
    vt_seq_req = play ? 1u : 4u;
    g_dirty |= D_ALL;
}
/* the same tune, another style or key: compose again (it plays on if it was playing) */
static void vt_recode(void)
{
    vt_code_t c = g.code;
    uint32_t ks = g.key_over ? (uint32_t)g.key_over - 1u : VT_CODE_KEYSC(c);
    c = vt_code_make(ks, g.style, VT_CODE_TEMPO(c), VT_CODE_SEED(c));
    vt_take_code(c, vt_seq_playing);
}

/* a new tune: the style, the key (unless KEY is set), the tempo, the seed and the sound are all a surprise */
static void vt_new_tune(uint32_t play)
{
    uint32_t ks = g.key_over ? (uint32_t)g.key_over - 1u : vt_rand_m() % 24u;
    vt_code_t c = vt_code_make(ks, (vt_rand_m() >> 7) % ST_COUNT, (vt_rand_m() >> 9) & 31u, vt_rand_m() & 0x7FFFFu);
    vt_load_preset((vt_rand_m() >> 8) % VT_NPRESETS);
    vt_take_code(c, play);
}

static void vt_theme_clear(vt_theme_t *t)
{
    uint32_t i;
    for (i = 0; i < VT_THEME_N; i++) { t->off[i] = -128; t->len[i] = 0; }
    t->spb = 0; t->on = 0; t->minor = 0; t->pad[0] = t->pad[1] = 0;
}

static void vt_defaults(void)
{
    uint32_t i;
    g.version = VT_STORE_VERSION;
    g.midi_ch = 0;
    g.oct = 0;
    g.key_over = 0; g.bpm_over = 0; g.lead_mode = LM_TUNE;
    g.style = 0;
    g.lvl_lead = 110; g.lvl_bass = 96; g.lvl_chords = 90; g.lvl_drums = 90; g.volume = 127;
    g.next = 1; g.feel = 64; g.book_sel = 0; g.start_quiet = 0;
    g.code = 0;
    for (i = 0; i < VT_NBOOK; i++) g.book[i] = 0;
    for (i = 0; i < 4u; i++) g.tabset[i] = 0;
    g.count_in = 0;
    g.tune = 50;
    vt_theme_clear(&g.theme);
    vt_load_preset(0);
}

static void vt_save_flash(void)
{
    g.version = VT_STORE_VERSION;
    settings_save(&g, sizeof g);
    g_save_pending = 0;
    vt_toast("SAVED TO FLASH");
}

/* ------------------------------------------------------------------------------------------------ drawing */

static const char *const VT_PLACE_NAMES[7] = {"KEY", "STYLE", "TEMPO", "SEED", "SEED", "SEED", "SEED"};
static void vt_code_place_text(vt_code_t c, uint32_t place, char *s, uint32_t cap)
{
    char n[8];
    s[0] = 0;
    switch (place) {
    case 0: {
        uint32_t ks = VT_CODE_KEYSC(c) % 24u;
        vt_cat(s, VT_NOTE_NAMES[(ks >> 1) % 12u], cap); vt_cat(s, ks & 1u ? " MINOR" : " MAJOR", cap);
        break;
    }
    case 1: vt_cat(s, VT_STYLES[VT_CODE_STYLE(c) % ST_COUNT].name, cap); break;
    case 2: vt_utoa(n, vt_style_bpm(VT_CODE_STYLE(c), VT_CODE_TEMPO(c))); vt_cat(s, n, cap); vt_cat(s, " BPM", cap); break;
    default: vt_cat(s, "SEED ", cap); vt_utoa(n, VT_CODE_SEED(c)); vt_cat(s, n, cap); break;
    }
}
static void vt_draw_code_page(void)
{
    char t[12], m[40];
    uint32_t y0, k, cur = g_edit_place < 3u ? g_edit_place : g_edit_place + 1u;
    int32_t x0, w = 0, xs[8];
    vt_code_text(g_edit, t);
    for (k = 0; k < 8u; k++) { char ch[2] = {t[k], 0}; xs[k] = w; w += text_w(&FONT_L, ch) + 2; }
    x0 = 120 - w / 2;
    vt_code_place_text(g_edit, g_edit_place, m, sizeof m);
    for (y0 = VT_FY0; y0 < VT_FY1; y0 += 60u) {
        vt_strip_begin(y0, VT_FY1 - y0 < 60u ? VT_FY1 - y0 : 60u);
        vt_text_c(120, 32, &FONT_S, "TYPE A TUNE CODE", C_MUTED);
        for (k = 0; k < 8u; k++) {
            char ch[2] = {t[k], 0};
            cv_text(x0 + xs[k], 62, &FONT_L, ch, k == cur ? C_AMBER : k == 3u ? C_SLATE : C_CREAM);
        }
        { char ch[2] = {t[cur], 0}; cv_rect(x0 + xs[cur], 98, text_w(&FONT_L, ch), 3, C_AMBER); }
        vt_text_c(120, 118, &FONT_S, VT_PLACE_NAMES[g_edit_place], C_BRASS);
        vt_text_c(120, 140, &FONT_S, m, C_CREAM);
        vt_text_c(120, 174, &FONT_S, "PLAY PLAYS IT", C_SLATE);
        vt_strip_end(y0);
    }
}
static void vt_code_edit(int32_t move, int32_t step)
{
    char m[40];
    if (move) g_edit_place = (uint8_t)((uint32_t)((int32_t)g_edit_place + move + 7 * 8) % 7u);
    if (step) {
        uint32_t n = VT_CODE_PLACES[g_edit_place];
        uint32_t v = (uint32_t)((int32_t)vt_code_digit(g_edit, g_edit_place) + step + (int32_t)n * 8) % n;
        g_edit = vt_code_set_digit(g_edit, g_edit_place, v);
    }
    g_dirty |= D_MAIN | D_KNOBS;
#ifdef FM1_LIVE_SUPPORT
    vt_code_place_text(g_edit, g_edit_place, m, sizeof m);
    fm1_live_sr_say(1u, m);
#else
    (void)m;
#endif
}

static uint32_t vt_glow(void) { uint32_t p = vt_peak_lead; return p > 24000u ? 255u : p * 255u / 24000u; }
static int32_t vt_cur_bar(void)
{
    const vt_score_t *sc = &vt_scores[vt_seq_cur];
    if (!vt_seq_playing || !sc->spb) return -1;
    return (int32_t)(vt_seq_step / sc->spb);
}
static void vt_line2(char *s, uint32_t cap)       /* "MUSETTE  F MINOR" */
{
    const vt_score_t *sc = &vt_scores[vt_seq_cur];
    s[0] = 0;
    vt_cat(s, VT_STYLES[sc->style % ST_COUNT].name, cap);
    vt_cat(s, "  ", cap);
    vt_cat(s, VT_NOTE_NAMES[sc->key % 12u], cap);
    vt_cat(s, sc->minor ? " MINOR" : " MAJOR", cap);
}
static void vt_draw_main(void)
{
    {   uint32_t t; vt_ui_half = 0; for (t = 0; t < 12u; t++) if (gp->tabcut[t] >= 48u) vt_ui_half |= (uint16_t)(1u << t); }
    if (g_page == PG_TABS) { vt_draw_tab_bank(gp->tabs); return; }
    if (g_page == PG_CODE) { vt_draw_code_page(); return; }
    if (g_page == PG_BOOK) {
        uint32_t y0, j;
        for (y0 = VT_FY0; y0 < VT_FY1; y0 += 60u) {
            vt_strip_begin(y0, VT_FY1 - y0 < 60u ? VT_FY1 - y0 : 60u);
            for (j = 0; j < VT_NBOOK; j++) {
                char s[40] = "", t[12];
                uint16_t c = j == g.book_sel ? C_AMBER : C_CREAM;
                vt_utoa(s, j + 1u);
                vt_cat(s, "  ", sizeof s);
                if (g.book[j]) {
                    vt_code_text(g.book[j], t);
                    vt_cat(s, t, sizeof s);
                    vt_cat(s, "  ", sizeof s);
                    vt_cat(s, VT_STYLES[VT_CODE_STYLE(g.book[j]) % ST_COUNT].abbr, sizeof s);
                } else {
                    vt_cat(s, "- empty -", sizeof s);
                    if (j != g.book_sel) c = C_SLATE;
                }
                cv_text(24, 26 + (int32_t)j * 21, &FONT_S, s, c);
            }
            vt_strip_end(y0);
        }
        return;
    }
    {
        vt_view_t v;
        const vt_score_t *sc = &vt_scores[vt_seq_cur];
        static char l2[32];
        int32_t bar = vt_cur_bar();
        v.model = VT_MODEL_NAMES[gp->model % MD_COUNT];
        v.preset = gp->name;
        vt_line2(l2, sizeof l2);
        v.line2 = l2;
        v.chord[0] = 0;
        if (bar >= 0) {
            uint32_t st = vt_seq_step % sc->spb, half = st >= sc->spb / 2u && sc->chord[bar][1] != NO;
            vt_chord_name(sc->chord[bar][half], v.chord, sizeof v.chord);
        }
        v.glow = g_drawn_glow = vt_glow();
        v.tabs = gp->tabs;
        v.bar = bar;
        v.nbars = sc->nbars ? sc->nbars : (int32_t)VT_MAXBARS;
        vt_draw_cabinet(&v);
        g_drawn_bar = bar;
    }
}

static void vt_draw_top(void)
{
    char left[32] = "", right[24] = "";
    if (g.code) vt_code_text(g.code, right);
    if (g_toast_ms) {
        if (text_w(&FONT_S, g_toast) + text_w(&FONT_S, right) + 12 > 228 - (vt_batt >= 0 ? VT_BATT_W : 0)) right[0] = 0;
        vt_draw_bar(g_toast, right, C_AMBER);
        return;
    }
    if (g_page == PG_PLAY && vt_seq_playing) {
        const vt_score_t *sc = &vt_scores[vt_seq_cur];
        int32_t bar = vt_cur_bar();
        if (bar >= 0) {
            uint32_t sec = sc->sec[bar];
            vt_cat(left, VT_SEC_NAMES[sec & 3u], sizeof left);
            if (sec == SEC_A || sec == SEC_B) {
                char n[4];
                vt_cat(left, (uint32_t)bar >= VT_INTRO + 32u ? " (AGAIN)" : "", sizeof left);
                (void)n;
            }
        }
    } else vt_cat(left, VT_PAGE_NAMES[g_page], sizeof left);
    vt_draw_bar(left, right, C_CREAM);
}

static const char *vt_knob_disp(uint32_t pg, uint32_t k, char *val)
{
    const vt_knob_t *kn = &VT_KNOBS[pg % PG_COUNT][k & 3u];
    const char *lbl = kn->lbl;
    val[0] = 0;
    if (kn->p) vt_knob_text(kn->kind, *kn->p, val);
    if (pg == PG_CODE) {
        char t[12];
        if (k == 0u) { vt_utoa(val, g_edit_place + 1u); vt_cat(val, "/7", 12); }
        else if (k == 1u) { vt_code_text(g_edit, t); val[0] = t[g_edit_place < 3u ? g_edit_place : g_edit_place + 1u]; val[1] = 0; }
        else if (k == 2u) { lbl = "PLAY"; vt_cat(val, "PLAYS", 12); }
    } else if (pg == PG_BOOK) {
        if (k == 1u) { lbl = "PLAY"; vt_cat(val, "PLAYS", 12); }
        else if (k == 2u) { lbl = "REC"; vt_cat(val, "KEEPS", 12); }
        else if (k == 3u) {
            lbl = "EMPTY";
            if (!g_empty_n) vt_cat(val, "TURN", 12);
            else { vt_utoa(val, g_empty_n); vt_cat(val, "/4", 12); }
        }
    }
    return lbl;
}
static void vt_draw_bottom(void)
{
    const char *lbl[4];
    char val[4][12];
    uint32_t k;
    for (k = 0; k < 4u; k++) lbl[k] = vt_knob_disp(g_page, k, val[k]);
    vt_draw_knobs(lbl, val, (int32_t)(g_touched < 4u ? g_touched : 255u));
}

/* a sentence for the screen reader and the browser's caption */
static void vt_describe(char *s, uint32_t cap)
{
    const vt_score_t *sc = &vt_scores[vt_seq_cur];
    int32_t bar = vt_cur_bar();
    s[0] = 0;
    vt_cat(s, VT_STYLES[sc->style % ST_COUNT].name, cap);
    vt_cat(s, " in ", cap);
    vt_cat(s, VT_NOTE_NAMES[sc->key % 12u], cap);
    vt_cat(s, sc->minor ? " minor" : " major", cap);
    if (bar >= 0) {
        uint32_t sec = sc->sec[bar];
        vt_cat(s, ", ", cap);
        vt_cat(s, sec == SEC_INTRO ? "the intro" : sec == SEC_END ? "the ending" : sec == SEC_B ? "the middle (B)" : "the tune (A)", cap);
        if (sec == SEC_A || sec == SEC_B) {
            uint32_t lm = vt_lead_mode;
            vt_cat(s, lm == LM_SOLO ? ", the melody is yours" : lm == LM_CALL && (uint32_t)bar >= VT_INTRO + 32u ? ", call and answer" : ", the Valvette plays the tune", cap);
        }
    } else vt_cat(s, ", stopped", cap);
    vt_cat(s, ". Sound: ", cap);
    vt_cat(s, gp->name, cap);
}

/* ------------------------------------------------------------------------------------------------ MIDI */

static void vt_midi_in(void)
{
    uint8_t st, d1, d2;
    while (midi_get(&st, &d1, &d2)) {
        uint32_t ty = st & 0xF0u;
        if (st >= 0xF8u) continue;
        if (g.midi_ch && (st & 15u) != (uint32_t)g.midi_ch - 1u) continue;
        if (ty == 0x90u && d2) vt_live_note(1, (uint32_t)d1 * 2u);
        else if (ty == 0x80u || ty == 0x90u) vt_live_note(0, (uint32_t)d1 * 2u);
        else if (ty == 0xD0u) ((vt_params_t *)&vt_p)->live_press = d1;   /* channel pressure: PRESS */
        else if (ty == 0xA0u) ((vt_params_t *)&vt_p)->live_press = d2;   /* poly pressure: PRESS */
        else if (ty == 0xE0u) vt_wobble_hold = ((int32_t)(((uint32_t)d2 << 7) | d1) - 8192) / 64;   /* +-2 semitones */
        else if (ty == 0xB0u) {
            if (d1 == 1u || d1 == 11u) { gp->knee = d2; g_dirty |= D_KNOBS; }
            else if (d1 == 76u) { gp->hand = d2; g_dirty |= D_KNOBS; }
            else if (d1 == 80u) { gp->perc = d2; g_dirty |= D_KNOBS; }
            else if (d1 == 5u) { gp->glide = d2; g_dirty |= D_KNOBS; }
            else if (d1 == 123u) vt_all_off_req = 1;
        }
    }
}
static void app_idle(void)
{
    if (g_idle_ok) vt_midi_in();
}

/* ------------------------------------------------------------------------------------------------ the loop */

static uint8_t g_held[27];
static uint32_t g_prev_keys, g_sel_used, g_oct_up_ms;
static uint8_t g_oct_up_held, g_oct_up_fired;

static void vt_app_init(void)
{
    uint32_t i;
    vt_fx_init();
    vt_ld.stage = LS_OFF;
    for (i = 0; i < VT_NB; i++) vt_bv[i].stage = LS_OFF;
    ((vt_params_t *)&vt_p)->live_press = 255;
    if (settings_load(&g, sizeof g) != 0 || g.version != VT_STORE_VERSION || g.preset >= VT_NPRESETS)
        vt_defaults();
    vt_refresh_preset();
    if (g.oct < -3 || g.oct > 3) g.oct = 0;
    g.start_quiet &= 1u; g.style %= ST_COUNT; g.lead_mode %= LM_COUNT;
    g.count_in &= 1u; if (g.tune > 100u) g.tune = 50; g.theme.on &= 1u; if (g.theme.spb != 12u && g.theme.spb != 16u) vt_theme_clear(&g.theme);
    vt_apply_params();
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    g_rng ^= fm1_ticks();
#endif
#if BOARD_SMK37
    smk_pad_events = 1;
#endif
#if !defined(DINGHY_WASM)
    {   /* the splash: the tube warms up (any key or button skips it) */
        uint32_t f;
        for (f = 0; f < 16u; f++) {
            uint32_t t0 = fm1_ms;
            vt_draw_splash_frame(f);
            while (fm1_ms - t0 < 70u) {
                platform_poll();
                if (fm1_in.notes || fm1_in.buttons) break;
            }
            if (fm1_in.notes || fm1_in.buttons) break;
        }
        if (f == 16u) {                          /* then it rests, so the version can be read */
            uint32_t t0 = fm1_ms;
            while (fm1_ms - t0 < 1600u) {
                platform_poll();
                if (fm1_in.notes || fm1_in.buttons) break;
            }
        }
    }
#endif
    lcd_fill(0, 0, 240, 240, C_BG);
    g_rng ^= (uint32_t)g.code * 2654435761u + (uint32_t)g.book[0] + (uint32_t)(g.code >> 32);
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    {   /* the FM-1 boots the same way every time, so the dice keep a memory of the last start */
        uint32_t last = 0;
        if (blob_load(VT_DICE_BLOB, &last, sizeof last) == 0) g_rng ^= last * 0x9E3779B9u + 0x7F4A7C15u;
        g_rng ^= fm1_ticks() + fm1_ms * 2654435761u;
    }
#endif
    if (!g_rng) g_rng = 0x2545F491u;
    /* every start, a new tune (and its sound); the ones worth keeping are in the songbook */
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    vt_new_tune(g.start_quiet ? 0u : 1u);
#else
    vt_new_tune(0);
#endif
    vt_apply_params();
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    {   uint32_t next = vt_rand_m(); blob_save(VT_DICE_BLOB, &next, sizeof next); }
#endif
    g_dirty = D_ALL;
}

/* the knee lever by a knob: turned slowly, one fine step a click (for even swells); turned fast, it covers the range quickly */
static int32_t vt_knee_steps(int32_t e, uint32_t now)
{
    uint32_t gap = now - g_knee_ms;
    int32_t per = gap < 30u ? 8 : gap < 70u ? 4 : gap < 150u ? 2 : 1;
    g_knee_ms = now;
    return e * per;
}

static void vt_turn_knob(uint32_t k, int32_t d)
{
    const vt_knob_t *kn = &VT_KNOBS[g_page][k];
    int32_t v, mx;
    if (!kn->p) return;
    mx = (int32_t)vt_kind_max(kn->kind);
    v = (int32_t)*kn->p;
    if (kn->kind == K_BPM && v < 40) v = 39;
    if (kn->p == &g.patch.knee) v += vt_knee_steps(d, fm1_ms);   /* (the knee: the faster, the further) */
    else v += d * (mx == 127 ? 3 : 1);
    if (kn->kind == K_BPM) { if (v < 40) v = 0; else if (v > 200) v = 200; }
    else v = vt_clamp(v, 0, mx);
    if ((uint8_t)v == *kn->p) return;
    *kn->p = (uint8_t)v;
    g_touched = (uint8_t)k;
    g_dirty |= D_KNOBS;
    if (g_page == PG_BOOK) g_dirty |= D_MAIN;
    if (kn->kind == K_STYLE || kn->kind == K_KEY) vt_recode();
    if (kn->kind == K_THEME) {
        if (!g.theme.spb) { g.theme.on = 0; vt_toast("NO THEME YET: SEL + REC"); }
        else { vt_toast(g.theme.on ? "THEME ON" : "THEME OFF"); vt_recode(); }
    }
#ifdef FM1_LIVE_SUPPORT
    {
        char val[12];
        vt_knob_text(kn->kind, *kn->p, val);
        fm1_live_sr_knob(kn->lbl, val, fm1_ms);
    }
#endif
}

static void vt_toggle_tab(uint32_t t)
{
    char s[32] = "";
    uint32_t n = 0, k;
    for (k = 0; k < VT_NTABS; k++) n += gp->tabs >> k & 1u;
    if (!(gp->tabs >> t & 1u) && n >= VT_MAXTABS) { vt_toast("6 TABS AT MOST"); return; }
    gp->tabs ^= (uint16_t)(1u << t);
    vt_cat(s, VT_TABS[t].name, sizeof s);
    vt_cat(s, gp->tabs >> t & 1u ? " ON" : " OFF", sizeof s);
    vt_toast(s);
    g_dirty |= D_MAIN;
}

/* the TABS page: a key pulls its tab all the way, then half way, then puts it back */
static void vt_cycle_tab(uint32_t t)
{
    char s[32] = "";
    if (!(gp->tabs >> t & 1u)) { gp->tabcut[t] = 0; vt_toggle_tab(t); return; }
    if (gp->tabcut[t] < 48u) {
        gp->tabcut[t] = 64;
        vt_cat(s, VT_TABS[t].name, sizeof s);
        vt_cat(s, " HALF", sizeof s);
        vt_toast(s);
        g_dirty |= D_MAIN;
        return;
    }
    gp->tabcut[t] = 0;
    vt_toggle_tab(t);
}

/* the four tab combinations: a key recalls one, SEL + the key keeps the tabs now */
static void vt_tabset_use(uint32_t i)
{
    char s[32] = "TABS ", n[4];
    vt_utoa(n, i + 1u);
    vt_cat(s, n, sizeof s);
    if (!g.tabset[i & 3u]) { vt_cat(s, ": EMPTY (SEL KEEPS)", sizeof s); vt_toast(s); return; }
    gp->tabs = (uint16_t)(g.tabset[i & 3u] & 0x0FFFu);
    vt_toast(s);
    g_dirty |= D_MAIN;
}
static void vt_tabset_keep(uint32_t i)
{
    char s[32] = "KEPT AS TABS ", n[4];
    g.tabset[i & 3u] = (uint16_t)(0x8000u | (gp->tabs & 0x0FFFu));
    vt_utoa(n, i + 1u);
    vt_cat(s, n, sizeof s);
    vt_toast(s);
}

/* HOLD: a note you let go of keeps sounding until the next one */
static void vt_set_hold(uint32_t on)
{
    vt_hold = (uint8_t)(on ? 1u : 0u);
    if (!on) vt_hold_off_req = 1;
    vt_toast(on ? "HOLD: ON" : "HOLD: OFF");
}

/* TAP: the tempo from your taps (the last four gaps, two seconds at most apart) */
static uint32_t g_tap_last, g_tap_sum, g_tap_n;
static void vt_tap(uint32_t now)
{
    char s[24] = "TEMPO ", n[8];
    if (!g_tap_last || now - g_tap_last > 2000u) { g_tap_last = now | 1u; g_tap_sum = 0; g_tap_n = 0; vt_toast("TAP"); return; }
    if (g_tap_n >= 4u) { g_tap_sum -= g_tap_sum / g_tap_n; g_tap_n--; }
    g_tap_sum += now - g_tap_last;
    g_tap_n++;
    g_tap_last = now | 1u;
    {
        uint32_t bpm = (60000u * g_tap_n + g_tap_sum / 2u) / (g_tap_sum ? g_tap_sum : 1u);
        if (bpm < 40u) bpm = 40u;
        if (bpm > 200u) bpm = 200u;
        g.bpm_over = (uint8_t)bpm;
        vt_utoa(n, bpm);
        vt_cat(s, n, sizeof s);
        vt_toast(s);
        g_dirty |= D_KNOBS;
    }
}

/* THEME: SEL + REC; two bars from the next bar line (the band starts if it was stopped) */
static void vt_theme_rec(void)
{
    if (vt_rec_state == 1u || vt_rec_state == 2u) { vt_rec_state = 0; vt_toast("THEME: NOT KEPT"); return; }
    vt_rec_state = 1;
    if (!vt_seq_playing && !vt_seq_req) vt_seq_req = 3;
    vt_toast("THEME: PLAY 2 BARS");
}
static void vt_theme_take(void)                  /* the audio has two bars: they become the theme */
{
    const vt_score_t *sc = &vt_scores[vt_seq_cur];
    uint32_t i, n = 0, tonic = 60u + sc->key;
    vt_theme_t t;
    if (tonic > 66u) tonic -= 12u;
    vt_theme_clear(&t);
    for (i = 0; i < 2u * vt_rec_spb && i < VT_THEME_N; i++)
        if (vt_rec_len[i]) {
            int32_t o = (int32_t)vt_rec_note[i] - (int32_t)tonic;
            t.off[i] = (int8_t)vt_clamp(o, -60, 60);
            t.len[i] = vt_rec_len[i];
            n++;
        }
    if (!n) { vt_toast("NO THEME HEARD"); return; }
    t.spb = vt_rec_spb;
    t.minor = sc->minor;
    t.on = 1;
    g.theme = t;
    vt_take_code(g.code, vt_seq_playing);
    vt_toast("THEME KEPT");
    g_dirty |= D_KNOBS;
}

static void vt_perf_key(uint32_t k, uint32_t down)
{
    vt_params_t *p = (vt_params_t *)&vt_p;
    if (down) g_moves |= (uint8_t)(1u << k); else g_moves &= (uint8_t)~(1u << k);
    switch (k) {
    case 0: p->swell = (uint8_t)down; if (down) vt_toast("SWELL"); break;
    case 1: p->shake = (uint8_t)down; if (down) vt_toast("SHAKE"); break;
    case 2: p->fall = (uint8_t)down; if (down) vt_toast("FALL"); break;
    case 3: if (down) { p->scoop ^= 1u; vt_toast(p->scoop ? "SCOOP: ON" : "SCOOP: OFF"); } break;
    case 4: p->echoes = (uint8_t)down; if (down) vt_toast("ECHOES"); break;
    case 5: p->hush = (uint8_t)down; if (down) vt_toast("HUSH: THE BAND STEPS BACK"); break;
    case 6: p->strike = (uint8_t)down; if (down) vt_toast("STRIKE: ON THE WIRE"); break;
    default: break;
    }
}

/* a key's pitch in quarter tones (MIDI note x 2): the quarter-tone model plays quarter steps up the keys */
static uint32_t vt_key_q(uint32_t k)
{
    uint32_t base = (uint32_t)(53 + 12 * (int32_t)g.oct);
    if (gp->quarter) return (base + 7u) * 2u + k - 14u;   /* (C4 stays C4) */
    return (base + k) * 2u;
}

static void vt_app_step(void)
{
    uint32_t keys, down, up, b, rel, k, now = fm1_ms;
    uint32_t out_ch = g.midi_ch ? (uint32_t)g.midi_ch - 1u : 0u;
    uint32_t sel = 0;
    int32_t e;

#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    {   /* 0) the battery, once a second (as 6snowflake7) */
        static uint32_t last_ms;
        static int32_t avg;
        if (now - last_ms >= 1000u || !last_ms) {
            static const int16_t AT[3] = {531, 561, 591};
            int32_t a = fm1_adc_read(FM1_ADC_BATT), lvl, r;
            int8_t was = vt_batt;
            last_ms = now | 1u;
            if (a > 0) avg = avg ? avg + (a * 16 - avg) / 32 : a * 16;
            r = avg / 16;
            g_batt_raw = r;
            if (usb.config && !usb.suspended) lvl = 4;
            else if (!avg) lvl = -1;
            else {
                lvl = vt_batt >= 0 && vt_batt <= 3 ? vt_batt : (r >= AT[2] ? 3 : r >= AT[1] ? 2 : r >= AT[0] ? 1 : 0);
                while (lvl < 3 && r >= AT[lvl] + 4) lvl++;
                while (lvl > 0 && r < AT[lvl - 1] - 4) lvl--;
            }
            vt_batt = (int8_t)lvl;
            if (vt_batt != was) g_dirty |= D_BAR;
        }
    }
#endif

    /* 1) the keys: notes, or with SEL held the moves, the tabs and the models */
    keys = fm1_in.notes;
#ifdef FM1_LIVE_SUPPORT
    keys |= g_live.rem_keys;
    sel = ((fm1_in.buttons | g_live.rem_btns) >> BTN_SEL) & 1u;
#else
    sel = (fm1_in.buttons >> BTN_SEL) & 1u;
#endif
    down = (keys & ~g_prev_keys) | fm1_input_note_edges();
    up = (g_prev_keys & ~keys) | (down & ~keys);
    g_prev_keys = keys;
    for (k = 0; k < 27u; k++) {
        if (down >> k & 1u) {
            if (sel) {
                g_sel_used = 1;
                if (g_page == PG_TABS && k >= 19u && k < 23u) vt_tabset_keep(k - 19u);
                else if (k < 6u) vt_perf_key(k, 1);
                else if (k == 6u) { gp->rep_on ^= 1u; vt_toast(gp->rep_on ? "REPEAT: ON" : "REPEAT: OFF"); g_dirty |= D_KNOBS; }
                else if (k < 19u) vt_toggle_tab(k - 7u);
                else if (k < 25u) {
                    uint32_t m = k - 19u, i;
                    for (i = 0; i < VT_NPRESETS && VT_PRESETS[i].model != m; i++) {}
                    vt_load_preset(i);
                    vt_toast(VT_MODEL_NAMES[m]);
                } else if (k == 25u) vt_set_hold(!vt_hold);
                else vt_tap(now);
                g_held[k] = 0;
            } else if (g_page == PG_TABS && k >= 7u && k < 19u) {
                vt_cycle_tab(k - 7u);
                g_held[k] = 0;
            } else if (g_page == PG_TABS && k >= 19u && k < 23u) {
                vt_tabset_use(k - 19u);
                g_held[k] = 0;
            } else if (g_page == PG_CODE) {      /* the CODE page: a key types the key place (as a major key) */
                uint32_t pc = (53u + k) % 12u;
                g_edit = vt_code_set_digit(g_edit, 0u, pc * 2u + (vt_code_digit(g_edit, 0u) & 1u));
                g_edit_place = 0;
                vt_code_edit(0, 0);
                g_held[k] = 0;
            } else {
                uint32_t q = vt_key_q(k);
                g_held[k] = (uint8_t)(q ? q : 1u);
                vt_live_note(1, q);
                if (!gp->quarter || !(q & 1u)) midi_send(0x90u | out_ch, q >> 1, 100);
            }
        }
        if (up >> k & 1u) {
            if (k < 6u) vt_perf_key(k, 0);
            if (g_held[k]) {
                uint32_t q = g_held[k];
                vt_live_note(0, q);
                if (!gp->quarter || !(q & 1u)) midi_send(0x80u | out_ch, q >> 1, 0);
                g_held[k] = 0;
            }
        }
    }

    /* 2) the buttons */
    b = fm1_input_edges(&rel);
#ifdef FM1_LIVE_SUPPORT
    {
        uint16_t rr = 0;
        b |= fm1_live_take_btn_edges(&rr);
        rel |= rr;
    }
#endif
    if (b & (1u << BTN_SEL)) g_sel_used = 0;
    if ((rel & (1u << BTN_SEL)) && !g_sel_used && g_toast_ms && now - g_sel_tap_ms < 2500u) {
        char s[40] = "CPU ", n[8];
        vt_utoa(n, vt_cpu_now); vt_cat(s, n, sizeof s); vt_cat(s, "% PK ", sizeof s);
        vt_utoa(n, vt_cpu_peak); vt_cat(s, n, sizeof s); vt_cat(s, "%", sizeof s);
        if (vt_cpu_over) { vt_cat(s, " X", sizeof s); vt_utoa(n, vt_cpu_over > 999u ? 999u : vt_cpu_over); vt_cat(s, n, sizeof s); }
        vt_cat(s, " V", sizeof s); vt_utoa(n, vt_band_cap); vt_cat(s, n, sizeof s);
        vt_cpu_peak = 0;
        g_sel_tap_ms = 0;
        vt_toast(s);
    } else if ((rel & (1u << BTN_SEL)) && !g_sel_used) {   /* SEL tapped: what is playing */
        char s[40] = "", n[8];
        const vt_score_t *sc = &vt_scores[vt_seq_cur];
        g_sel_tap_ms = now | 1u;
        vt_cat(s, VT_STYLES[sc->style % ST_COUNT].abbr, sizeof s);
        vt_cat(s, " ", sizeof s);
        vt_keysc_text((uint32_t)sc->key * 2u + sc->minor, s + 0, sizeof s);
        vt_cat(s, " ", sizeof s);
        vt_utoa(n, vt_bpm_over ? vt_bpm_over : sc->bpm);
        vt_cat(s, n, sizeof s);
        vt_cat(s, " BPM", sizeof s);
        vt_toast(s);
    }
    if ((b & (1u << BTN_OCT_DOWN)) && sel) { g_sel_used = 1; vt_perf_key(6, 1); }   /* SEL + OCT-: STRIKE while held */
    else if (b & (1u << BTN_OCT_DOWN)) { if (g.oct > -3) g.oct--; vt_toast(g.oct < 0 ? "OCTAVE DOWN" : "OCTAVE"); }
    if ((rel & (1u << BTN_OCT_DOWN)) && (g_moves >> 6 & 1u)) vt_perf_key(6, 0);
    if (b & (1u << BTN_OCT_UP)) { g_oct_up_ms = now; g_oct_up_held = 1; g_oct_up_fired = 0; }
    if (g_oct_up_held && ((fm1_in.buttons >> BTN_OCT_UP) & 1u) && !g_oct_up_fired && now - g_oct_up_ms >= 450u) {
        g_oct_up_fired = 1;
        vt_new_tune(1);
        vt_toast("A NEW TUNE");
    }
    if (rel & (1u << BTN_OCT_UP)) {
        if (!g_oct_up_fired && g.oct < 3) { g.oct++; vt_toast(g.oct > 0 ? "OCTAVE UP" : "OCTAVE"); }
        g_oct_up_held = 0;
    }
    {
        uint32_t pg = g_page;
        if (b & (1u << BTN_HOME)) { pg = g_page == PG_PLAY ? PG_TABS : PG_PLAY; g_home_ms = now; g_home_held = 1; }
        if (b & (1u << BTN_FX)) pg = PG_CAB;
        if (b & (1u << BTN_EDIT)) pg = g_page == PG_VOICE ? PG_OCTAVES : PG_VOICE;
        if (b & (1u << BTN_ENV)) pg = PG_TOUCH;
        if (b & (1u << BTN_LFO)) pg = PG_VIB;
        if (b & (1u << BTN_SEQ)) pg = g_page == PG_BAND ? PG_MIX : g_page == PG_MIX ? PG_BOOK : g_page == PG_BOOK ? PG_CODE : PG_BAND;
        if (b & (1u << BTN_ARP)) pg = PG_REPEAT;
        if (b & (1u << BTN_GLO)) pg = PG_GLOBAL;
        if (pg != g_page) {
            if (pg == PG_CODE) { g_edit = g.code ? g.code : vt_code_make(0, 0, 16, 0); g_edit_place = 0; }
            g_page = (uint8_t)pg;
            g_touched = 255;
            g_dirty |= D_ALL;
#ifdef FM1_LIVE_SUPPORT
            fm1_live_sr_say(1u, VT_PAGE_NAMES[g_page]);
#endif
        }
    }
    if (g_home_held && !((fm1_in.buttons >> BTN_HOME) & 1u)) g_home_held = 0;
    if (g_home_held && now - g_home_ms >= 1000u) {   /* HOME held a second: the battery, as the FM-1 reads it */
        char s[40] = "BATTERY ", n[8];
        g_home_held = 0;
        if (g_batt_raw < 0) vt_cat(s, "NOT READ HERE", sizeof s);
        else {
            vt_utoa(n, (uint32_t)g_batt_raw); vt_cat(s, n, sizeof s);
            if (vt_batt == 4) vt_cat(s, " (USB)", sizeof s);
            else if (vt_batt >= 0) { vt_cat(s, " LEVEL ", sizeof s); vt_utoa(n, (uint32_t)vt_batt); vt_cat(s, n, sizeof s); vt_cat(s, "/3", sizeof s); }
        }
        vt_toast(s);
        g_toast_len = 4000u;
    }
    if (b & (1u << BTN_PLAY)) {
        if (g_page == PG_CODE) {
            char s[32] = "PLAYING ", t[12];
            vt_take_code(g_edit, 1);
            vt_code_text(g_edit, t);
            vt_cat(s, t, sizeof s);
            g_page = PG_PLAY;
            g_touched = 255;
            vt_toast(s);
        } else if (g_page == PG_BOOK && g.book[g.book_sel]) {
            vt_take_code(g.book[g.book_sel], 1);
            vt_toast("FROM THE SONGBOOK");
        } else if (vt_seq_playing) {
            vt_seq_req = 2;
        } else if (!vt_seq_req) {
            vt_seq_req = 3;
        }
        g_dirty |= D_ALL;
    }
    if ((b & (1u << BTN_REC)) && sel) {
        g_sel_used = 1;
        vt_theme_rec();
    } else if (b & (1u << BTN_REC)) {
        uint32_t slot = g.book_sel;
        if (g_page != PG_BOOK) {
            for (slot = 0; slot < VT_NBOOK && g.book[slot]; slot++) {}
            if (slot == VT_NBOOK) slot = g.book_sel;
        }
        if (g.code) {
            char s[32] = "KEPT AS TUNE ", n[4];
            g.book[slot] = g.code;
            g.book_sel = (uint8_t)slot;
            vt_utoa(n, slot + 1u);
            vt_cat(s, n, sizeof s);
            vt_toast(s);
            if (g_page == PG_BOOK) g_dirty |= D_MAIN;
        }
    }
    if (b & (1u << BTN_SAVE)) {
        if (vt_seq_playing) { g_save_pending = 1; vt_toast("WILL SAVE ON STOP"); }
        else vt_save_flash();
    }

    /* 3) the encoders */
    if ((e = fm1_enc_take(ENC_PRESETS)
#ifdef FM1_LIVE_SUPPORT
                + fm1_live_take_enc(6u)
#endif
         ) != 0) {
        if (sel) {                               /* SEL + PRESETS: the knee lever */
            g_sel_used = 1;
            gp->knee = (uint8_t)vt_clamp((int32_t)gp->knee + vt_knee_steps(e, now), 0, 127);
            g_dirty |= D_KNOBS;
        } else {
            vt_load_preset((uint32_t)((int32_t)g.preset + e + (int32_t)VT_NPRESETS * 4) % VT_NPRESETS);
            vt_toast(gp->name);
        }
    }
    if ((e = fm1_enc_take(ENC_SELECT)
#ifdef FM1_LIVE_SUPPORT
                + fm1_live_take_enc(0u)
#endif
         ) != 0 && g_page == PG_CODE) {
        vt_code_edit(e, 0);
    } else if (e != 0 && g_page == PG_BOOK) {
        g_empty_n = 0;
        vt_turn_knob(0u, e);
    } else if (e != 0) {                         /* SELECT: the model (its first preset) */
        uint32_t m = (uint32_t)((int32_t)gp->model + e + MD_COUNT * 4) % MD_COUNT, i;
        for (i = 0; i < VT_NPRESETS && VT_PRESETS[i].model != m; i++) {}
        vt_load_preset(i);
        vt_toast(VT_MODEL_NAMES[m]);
    }
    if ((e = fm1_enc_take(ENC_ALGORITHM)
#ifdef FM1_LIVE_SUPPORT
                + fm1_live_take_enc(1u)
#endif
         ) != 0 && g_page == PG_CODE) {
        vt_code_edit(0, e);
    } else if (e != 0) {
        vt_wobble_kick += e;                     /* WOBBLE: the sprung key, rocked */
        if (vt_ld.stage == LS_OFF || vt_ld.stage == LS_REL) vt_toast("WOBBLE: PLAY A NOTE");
    }
    for (k = 0; k < 4u; k++)
        if ((e = fm1_enc_take(ENC_KNOB1 + k)
#ifdef FM1_LIVE_SUPPORT
                    + fm1_live_take_enc((uint8_t)(2u + k))
#endif
             ) != 0) {
            if (g_page == PG_CODE) { if (k < 2u) vt_code_edit(k == 0u ? e : 0, k == 1u ? e : 0); }
            else if (g_page == PG_BOOK && k == 3u) {   /* EMPTY: four clicks clockwise, on purpose */
                g_empty_n = e < 0 ? 0u : (uint8_t)(g_empty_n + (uint32_t)e);
                g_empty_ms = now;
                g_touched = 3;
                if (g_empty_n >= 4u) {
                    char t[32] = "TUNE ", n[4];
                    g_empty_n = 0;
                    vt_utoa(n, g.book_sel + 1u);
                    vt_cat(t, n, sizeof t);
                    if (g.book[g.book_sel]) { g.book[g.book_sel] = 0; vt_cat(t, " EMPTIED", sizeof t); g_dirty |= D_MAIN; }
                    else vt_cat(t, " IS EMPTY", sizeof t);
                    vt_toast(t);
                }
                g_dirty |= D_KNOBS;
            } else {
                if (g_page == PG_BOOK && g_empty_n) { g_empty_n = 0; g_dirty |= D_KNOBS; }
                vt_turn_knob(k, e);
            }
        }
    if (g_empty_n && (now - g_empty_ms > 2000u || g_page != PG_BOOK)) { g_empty_n = 0; g_dirty |= D_KNOBS; }

    vt_midi_in();
    vt_apply_params();

    /* 4) the song's end: the next tune (NEXT on), or quiet */
    if (vt_seq_ended) {
        vt_seq_ended = 0;
        if (g.next) {                            /* the same style and key, the next seed */
            vt_code_t c = g.code;
            vt_take_code(vt_code_make(VT_CODE_KEYSC(c), VT_CODE_STYLE(c), VT_CODE_TEMPO(c), VT_CODE_SEED(c) + 1u), 1);
        }
        g_dirty |= D_ALL;
    }
    if (g_save_pending && !vt_seq_playing) vt_save_flash();
    {   /* the THEME recorder: say when it starts; take the two bars when it ends */
        static uint8_t last_rec;
        uint32_t rs = vt_rec_state;
        if (rs == 2u && last_rec != 2u) vt_toast("THEME: RECORDING");
        if (rs == 3u) { vt_rec_state = 0; vt_theme_take(); rs = 0; }
        last_rec = (uint8_t)rs;
    }

    /* 5) the screen: only what changed */
    if (vt_seq_playing && !g_was_playing) {
        char s[40] = "";
        vt_line2(s, sizeof s);
        vt_toast(s);
        g_toast_len = 2600u;
    }
    g_was_playing = vt_seq_playing;
    if (g_toast_ms && now - g_toast_ms > g_toast_len) { g_toast_ms = 0; g_dirty |= D_BAR; }
    if (g_page != PG_TABS && g_page != PG_BOOK && g_page != PG_CODE) {
        static uint32_t last_glow_ms;
        int32_t bar = vt_cur_bar();
        if (bar != g_drawn_bar) g_dirty |= D_MAIN | D_BAR;
        else if (now - last_glow_ms > 90u) {   /* the tube's glow, ~11 times a second when it changes */
            uint32_t gl = vt_glow();
            if (gl + 24u < g_drawn_glow || gl > g_drawn_glow + 24u || (gl == 0u && g_drawn_glow)) { g_dirty |= D_MAIN; last_glow_ms = now; }
        }
        if (vt_seq_playing) {                    /* the chord changes on the half bar */
            static uint32_t last_half;
            const vt_score_t *sc = &vt_scores[vt_seq_cur];
            uint32_t h = sc->spb ? vt_seq_step / (sc->spb / 2u) : 0u;
            if (h != last_half) { last_half = h; g_dirty |= D_MAIN; }
        }
    }
    vt_peak_lead -= vt_peak_lead >> 3;
    g_idle_ok = 1;
    if (g_dirty & D_BAR) { g_dirty &= (uint8_t)~D_BAR; vt_draw_top(); }
    if (g_dirty & D_KNOBS) { g_dirty &= (uint8_t)~D_KNOBS; vt_draw_bottom(); }
    if (g_dirty & D_MAIN) { g_dirty &= (uint8_t)~D_MAIN; vt_draw_main(); }
    g_idle_ok = 0;

    /* 6) the lights: what you play lit, the tune's note dim; on TABS the tabs; the page's button; PLAY on the beat */
    {
        uint32_t lit = 0, glow = 0, base = (uint32_t)(53 + 12 * (int32_t)g.oct);
        for (k = 0; k < 27u; k++) if (g_held[k]) lit |= 1u << k;
        if (vt_ld.stage != LS_OFF && vt_ld.stage != LS_REL && vt_ld.src == 1u) {
            uint32_t n = vt_lead_q_now >> 1;
            if (n >= base && n < base + 27u) glow |= 1u << (n - base);
        }
        if (g_page == PG_TABS) { lit = 0; glow = (uint32_t)gp->tabs << 7; }
        for (k = 0; k < 27u; k++) {
            fm1_led_key(KEY_LED(k), lit >> k & 1u);
            fm1_led_key_glow(KEY_LED(k), glow >> k & 1u);
        }
        {
            const vt_score_t *sc = &vt_scores[vt_seq_cur];
            uint32_t on_beat = vt_seq_playing && (vt_seq_step & 3u) < 2u;
            (void)sc;
            fm1_led_key(BTN_PLAY, on_beat);
            fm1_led_key_glow(BTN_PLAY, vt_seq_playing);
        }
        fm1_led_key(BTN_HOME, g_page == PG_PLAY || g_page == PG_TABS);
        fm1_led_key(BTN_FX, g_page == PG_CAB);
        fm1_led_key(BTN_EDIT, g_page == PG_VOICE || g_page == PG_OCTAVES);
        fm1_led_key(BTN_ENV, g_page == PG_TOUCH);
        fm1_led_key(BTN_LFO, g_page == PG_VIB);
        fm1_led_key(BTN_SEQ, g_page == PG_BAND || g_page == PG_MIX || g_page == PG_BOOK || g_page == PG_CODE);
        fm1_led_key(BTN_ARP, g_page == PG_REPEAT || gp->rep_on || g.count_in);
        fm1_led_key(BTN_GLO, g_page == PG_GLOBAL);
        fm1_led_key(BTN_REC, g_page == PG_BOOK || (vt_rec_state == 2u && (vt_seq_step & 3u) < 2u) || vt_rec_state == 1u);
        fm1_led_key(BTN_SEL, vt_p.scoop || g_moves || vt_hold);
        fm1_led_key(BTN_OCT_DOWN, g.oct < 0);
        fm1_led_key(BTN_OCT_UP, g.oct > 0);
        fm1_led_key(BTN_SAVE, g_save_pending);
#if !BOARD_SMK37 && defined(FM1_LIVE_SUPPORT)
        {
            uint8_t want_full = 0, want_where = 0;
            uint16_t bl = 0, bg = 0;
            if (g_page == PG_PLAY || g_page == PG_TABS) bl |= 1u << BTN_HOME;
            if (vt_seq_playing) bg |= 1u << BTN_PLAY;
            fm1_live_tick(now, (uint16_t)fm1_in.buttons, fm1_in.notes, g.oct, g_master_7bit, lit, glow, bl, bg,
                          &want_full, &want_where);
            if (want_full) g_dirty = D_ALL;
            if (want_where) {
                char s[120];
                vt_describe(s, sizeof s);
                fm1_live_sr_say(1u, s);
            }
        }
#endif
    }
}

/* ------------------------------------------------------------------------------------------------ audio */

/* the rest: after 100 ms with nothing sounding and nothing to do, the engine stops working until a key, a note or the
 * band wakes it (less battery, and the processor's time for the rest) */
static uint32_t vt_quiet_blocks;
static volatile uint8_t vt_resting;
static uint32_t vt_busy(void)
{
    uint32_t i;
    if (vt_seq_playing || vt_seq_req || vt_evq_r != vt_evq_w || vt_all_off_req || vt_hold_off_req || vt_ribbon >= 0) return 1u;
    if (vt_ld.stage != LS_OFF) return 1u;
    for (i = 0; i < VT_NB; i++) if (vt_bv[i].stage != LS_OFF) return 1u;
    for (i = 0; i < VT_ND; i++) if (vt_dv[i].stage) return 1u;
    return 0u;
}
static uint32_t vt_rest_check(int32_t *out)
{
    uint32_t i;
    if (!vt_resting) return 0u;
    if (vt_busy()) { vt_resting = 0; vt_quiet_blocks = 0; return 0u; }
    for (i = 0; i < 2u * VT_BLK; i++) out[i] = 0;
    return 1u;
}
static void vt_rest_note(const int32_t *out)
{
    uint32_t i;
    int32_t pk = 0;
    for (i = 0; i < 2u * VT_BLK; i++) { int32_t a = out[i] < 0 ? -out[i] : out[i]; if (a > pk) pk = a; }
    if (pk > 2 || vt_busy()) { vt_quiet_blocks = 0; return; }
    if (++vt_quiet_blocks >= 276u) vt_resting = 1;   /* 100 ms */
}

static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t b, i;
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    uint32_t t0 = fm1_ticks();
#endif
    for (b = 0; b + VT_BLK <= n; b += VT_BLK) {
        if (vt_rest_check(out + 2u * b)) continue;
        for (i = 0; i < VT_BLK; i++) { vt_bus[0][i] = 0; vt_bus[1][i] = 0; vt_send[i] = 0; }
        vt_live_block();
        vt_seq_block();
        vt_lead_render();
        vt_band_render();
        vt_drums_render();
        vt_fx_render(out + 2u * b);
        vt_master_render(out + 2u * b);
        vt_rest_note(out + 2u * b);
    }
#if !defined(DINGHY_WASM) && !defined(DINGHY_HOST)
    {   /* the audio interrupt's load (SEL tapped twice shows it) */
        uint32_t budget = n * (FM1_TICKS_PER_US * 1000000u / 44100u), pct = (fm1_ticks() - t0) * 100u / (budget ? budget : 1u);
        vt_cpu_now = pct;
        if (pct > vt_cpu_peak) vt_cpu_peak = pct;
        if (pct >= 100u) vt_cpu_over++;
        {   /* short of time: the band gives up a voice (6 at least); with time to spare for a while, it takes one back */
            static uint32_t calm;
            if (pct >= 85u && vt_band_cap > 6u) { vt_band_cap--; calm = 0; }
            else if (pct < 60u) { if (++calm > 3000u && vt_band_cap < VT_NB) { vt_band_cap++; calm = 0; } }
            else calm = 0;
        }
    }
#endif
}

static void app_main(void)
{
    vt_app_init();
    for (;;) {
        platform_poll();
        vt_app_step();
    }
}

/* ------------------------------------------------------------------------------------------------ the browser */
#ifdef DINGHY_WASM
WASM_EXPORT uint32_t wasm_get(uint32_t id)
{
    const vt_score_t *sc = &vt_scores[vt_seq_cur];
    switch (id) {
    case 0: return vt_seq_playing;
    case 1: return vt_seq_step;
    case 2: return sc->nsteps;
    case 3: return sc->spb;
    case 4: return vt_bpm_over ? vt_bpm_over : sc->bpm;
    case 5: return g.code != 0;
    case 6: return (uint32_t)(vt_cur_bar() + 1);   /* 0: stopped */
    case 7: return sc->nbars;
    case 8: return gp->tabs;
    case 9: return g_page;
    case 10: return gp->model;
    case 11: return g.preset;
    case 12: return sc->key;
    case 13: return sc->minor;
    case 14: return sc->style;
    case 15: return vt_glow();
    case 16: return g.lead_mode;
    case 17: { int32_t bar = vt_cur_bar(); return bar >= 0 ? sc->sec[bar] : 255u; }
    case 18: return vt_peak_meter;
    case 19: { uint32_t p = vt_peak_meter; vt_peak_meter = 0; return p; }
    case 20: return vt_p.scoop;
    case 21: return (uint32_t)(int32_t)g.oct;
    case 22: return g.next;
    case 23: return gp->quarter;
    case 24: return vt_ld.stage != LS_OFF && vt_ld.stage != LS_REL ? vt_lead_q_now : 0u;
    case 25: return vt_ld.src;
    case 26: return VT_NBOOK;
    case 27: return VT_NPRESETS;
    case 28: return gp->rep_on;
    case 29: return g.start_quiet;
    case 30: return VT_NTABS;
    case 31: return VT_NWAVES;
    case 33: return vt_hold;
    case 34: return vt_rec_state;
    case 35: return g.count_in;
    case 36: return g.theme.spb != 0;
    case 37: return g.theme.on;
    case 38: case 39: case 40: case 41: return g.tabset[id - 38u];
    case 42: return vt_seq_count;
    case 44: return vt_p.strike;
    case 45: return vt_resting;
    case 43: return (uint32_t)((vt_ld.wob_x >> 16) + 128);   /* the sprung key now: 0..256, 128 at rest */
    case 32: { int32_t bar = vt_cur_bar(); if (bar < 0) return 255u; { uint32_t st = vt_seq_step % sc->spb, half = st >= sc->spb / 2u && sc->chord[bar][1] != NO; return sc->chord[bar][half]; } }
    default: return 0;
    }
}
WASM_EXPORT uint32_t wasm_knob_get(uint32_t page, uint32_t k)
{
    const vt_knob_t *kn = &VT_KNOBS[page % PG_COUNT][k & 3u];
    return kn->p ? *kn->p : 0u;
}
WASM_EXPORT void wasm_knob_set(uint32_t page, uint32_t k, uint32_t v)
{
    const vt_knob_t *kn = &VT_KNOBS[page % PG_COUNT][k & 3u];
    int32_t now;
    if (!kn->p) return;
    now = (int32_t)*kn->p;
    if (kn->kind == K_BPM && now < 40) now = 39;
    if ((int32_t)v == now) return;
    {
        uint32_t pg = g_page;
        g_page = (uint8_t)(page % PG_COUNT);
        if (kn->kind == K_BPM) { *kn->p = (uint8_t)(v < 40u ? 0u : v > 200u ? 200u : v); g_dirty |= D_KNOBS; }
        else if (kn->kind == K_STYLE || kn->kind == K_KEY || kn->kind == K_THEME) { *kn->p = (uint8_t)(v + 1u); vt_turn_knob(k & 3u, -1); }
        else { *kn->p = (uint8_t)(v > vt_kind_max(kn->kind) ? vt_kind_max(kn->kind) : v); g_dirty |= D_KNOBS | D_MAIN; }
        g_page = (uint8_t)pg;
    }
}
WASM_EXPORT const char *wasm_knob_label(uint32_t page, uint32_t k) { char v[12]; return vt_knob_disp(page, k, v); }
WASM_EXPORT uint32_t wasm_knob_kind(uint32_t page, uint32_t k) { return VT_KNOBS[page % PG_COUNT][k & 3u].kind; }
WASM_EXPORT uint32_t wasm_knob_max(uint32_t page, uint32_t k) { return vt_kind_max(VT_KNOBS[page % PG_COUNT][k & 3u].kind); }
static char g_wtxt[160];
WASM_EXPORT const char *wasm_knob_text(uint32_t page, uint32_t k)
{
    char v[12];
    g_wtxt[0] = 0;
    vt_knob_disp(page, k, v);
    vt_cat(g_wtxt, v, sizeof g_wtxt);
    return g_wtxt;
}
WASM_EXPORT const char *wasm_text(uint32_t id, uint32_t arg)
{
    g_wtxt[0] = 0;
    switch (id) {
    case 0: vt_code_text(g.code, g_wtxt); break;
    case 1: vt_cat(g_wtxt, VT_STYLES[arg % ST_COUNT].name, sizeof g_wtxt); break;
    case 2: vt_cat(g_wtxt, VT_SEC_NAMES[arg & 3u], sizeof g_wtxt); break;
    case 3: vt_cat(g_wtxt, VT_TABS[arg % VT_NTABS].name, sizeof g_wtxt); break;
    case 4: vt_cat(g_wtxt, VT_MODEL_NAMES[arg % MD_COUNT], sizeof g_wtxt); break;
    case 5: vt_cat(g_wtxt, VT_NOTE_NAMES[arg % 12u], sizeof g_wtxt); break;
    case 6: vt_cat(g_wtxt, VT_WAVES[arg % VT_NWAVES].name, sizeof g_wtxt); break;
    case 7: vt_chord_name(arg, g_wtxt, sizeof g_wtxt); break;
    case 8: vt_cat(g_wtxt, VT_PRESETS[arg % VT_NPRESETS].name, sizeof g_wtxt); break;
    case 9: vt_cat(g_wtxt, VT_PAGE_NAMES[arg % PG_COUNT], sizeof g_wtxt); break;
    case 10: vt_describe(g_wtxt, sizeof g_wtxt); break;
    case 11: vt_cat(g_wtxt, g_toast_ms ? g_toast : "", sizeof g_wtxt); break;
    case 12: vt_cat(g_wtxt, VT_LM_NAMES[arg % LM_COUNT], sizeof g_wtxt); break;
    case 13: vt_cat(g_wtxt, VT_TABS[arg % VT_NTABS].abbr, sizeof g_wtxt); break;
    case 14: { uint32_t i = arg % VT_NPRESETS; vt_cat(g_wtxt, VT_MODEL_NAMES[VT_PRESETS[i].model % MD_COUNT], sizeof g_wtxt); break; }
    default: break;
    }
    return g_wtxt;
}
/* codes cross to JavaScript as doubles (35 bits: exact in a double) */
WASM_EXPORT double wasm_parse_code(const char *s)
{
    vt_code_t c = 0;
    return vt_code_parse(s, &c) == 0 ? (double)c : 0.0;
}
WASM_EXPORT double wasm_code(uint32_t which) { return (double)(which ? g.book[(which - 1u) % VT_NBOOK] : g.code); }
WASM_EXPORT const char *wasm_code_text(double c) { g_wtxt[0] = 0; if (c > 0) vt_code_text((vt_code_t)c, g_wtxt); return g_wtxt; }
WASM_EXPORT uint32_t wasm_code_style(double c) { return c > 0 ? VT_CODE_STYLE((vt_code_t)c) % ST_COUNT : 0u; }
static char g_wbuf[32];
WASM_EXPORT char *wasm_buf(void) { return g_wbuf; }
WASM_EXPORT void wasm_load_code(double cd, uint32_t play)
{
    vt_code_t code = cd > 0 ? (vt_code_t)cd : 0u;
    if (!code) return;
    vt_take_code(code, play);
}
WASM_EXPORT void wasm_new_tune(uint32_t seed, uint32_t play)
{
    g_rng ^= seed * 2654435761u;
    if (!g_rng) g_rng = 1u;
    vt_new_tune(play);
}
WASM_EXPORT void wasm_play(uint32_t on)
{
    if (on && !vt_seq_playing && !vt_seq_req) vt_seq_req = 3;
    if (!on && vt_seq_playing) vt_seq_req = 2;
    g_dirty |= D_ALL;
}
WASM_EXPORT uint32_t wasm_seq_busy(void) { return vt_seq_req != 0; }
WASM_EXPORT void wasm_perf(uint32_t move, uint32_t down) { vt_perf_key(move, down); }
WASM_EXPORT void wasm_select_preset(uint32_t i) { vt_load_preset(i); vt_toast(gp->name); }
WASM_EXPORT void wasm_toggle_tab(uint32_t t) { vt_toggle_tab(t % VT_NTABS); }
WASM_EXPORT void wasm_set_page(uint32_t p) { g_page = (uint8_t)(p % PG_COUNT); g_dirty = D_ALL; }
WASM_EXPORT void wasm_book_keep(uint32_t slot) { if (g.code) { g.book[slot % VT_NBOOK] = g.code; g.book_sel = (uint8_t)(slot % VT_NBOOK); g_dirty |= D_MAIN; } }
WASM_EXPORT void wasm_book_set(uint32_t slot, double code) { g.book[slot % VT_NBOOK] = code > 0 ? (vt_code_t)code : 0u; g_dirty |= D_MAIN; }
WASM_EXPORT void wasm_note(uint32_t on, uint32_t note) { vt_live_note(on, note * 2u); }
WASM_EXPORT void wasm_note_q(uint32_t on, uint32_t q) { if (q >= 24u && q <= 240u) vt_live_note(on, q); }   /* quarter tones: MIDI note x 2 */
/* the studio's hands: press 0..127 (255: let the swell play), the sideways hold in cents, an encoder flick */
WASM_EXPORT void wasm_press(uint32_t v) { ((vt_params_t *)&vt_p)->live_press = (uint8_t)(v > 127u && v != 255u ? 127u : v); }
WASM_EXPORT void wasm_wobble_hold(int32_t cents) { vt_wobble_hold = vt_clamp(cents, -200, 200) * 64 / 100; }
WASM_EXPORT void wasm_wobble_kick(int32_t n) { vt_wobble_kick += n; }
WASM_EXPORT uint32_t wasm_tabcut(uint32_t t) { return gp->tabcut[t % 12u]; }
WASM_EXPORT void wasm_tabcut_set(uint32_t t, uint32_t v) { gp->tabcut[t % 12u] = (uint8_t)(v > 127u ? 127u : v); g_dirty |= D_MAIN; }
WASM_EXPORT void wasm_hold(uint32_t on) { vt_set_hold(on); }
WASM_EXPORT void wasm_tap(void) { vt_tap(fm1_ms); }
WASM_EXPORT void wasm_theme_rec(void) { vt_theme_rec(); }
WASM_EXPORT void wasm_theme_forget(void) { vt_theme_clear(&g.theme); vt_recode(); g_dirty |= D_KNOBS; }
WASM_EXPORT void wasm_tabset_use(uint32_t i) { vt_tabset_use(i & 3u); }
WASM_EXPORT void wasm_tabset_keep(uint32_t i) { vt_tabset_keep(i & 3u); }
/* the ribbon: a finger's pitch in 1/1024 semitone (MIDI note x 1024); on 0 lets go */
static uint32_t g_ribbon_q;
WASM_EXPORT void wasm_ribbon(uint32_t on, int32_t p)
{
    p = vt_clamp(p, 24 * 1024, 108 * 1024);
    if (!on) { if (vt_ribbon >= 0) { vt_ribbon = -1; vt_live_note(0, g_ribbon_q); } return; }
    if (vt_ribbon < 0) { g_ribbon_q = (uint32_t)(p + 256) / 512u; vt_ribbon = p; vt_live_note(1, g_ribbon_q); }
    else vt_ribbon = p;
}
WASM_EXPORT void wasm_knee(uint32_t v) { gp->knee = (uint8_t)(v > 127u ? 127u : v); g_dirty |= D_KNOBS; }
WASM_EXPORT uint8_t *wasm_store_ptr(void) { return (uint8_t *)&g; }
WASM_EXPORT uint32_t wasm_store_size(void) { return sizeof g; }
WASM_EXPORT void wasm_store_loaded(void)
{
    if (g.version != VT_STORE_VERSION || g.preset >= VT_NPRESETS) vt_defaults();
    vt_refresh_preset();
    if (g.oct < -3 || g.oct > 3) g.oct = 0;
    g.start_quiet &= 1u; g.style %= ST_COUNT; g.lead_mode %= LM_COUNT;
    g.count_in &= 1u; if (g.tune > 100u) g.tune = 50; g.theme.on &= 1u; if (g.theme.spb != 12u && g.theme.spb != 16u) vt_theme_clear(&g.theme);
    g_dirty = D_ALL;
    g_rng ^= (uint32_t)g.code * 2654435761u + fm1_ms;
    if (!g_rng) g_rng = 0x2545F491u;
    vt_apply_params();
}
#endif
