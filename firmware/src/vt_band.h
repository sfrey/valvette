/* SPDX-License-Identifier: GPL-3.0-only */
/* Valvette's bandstand: six styles of the 1950s and early 60s, a tune maker, tune codes, and the sequencer.
 *
 * A tune is AABA: four 8-bar phrases (the second A ends differently, the last A is the second again). A song is a
 * 4-bar intro, the tune twice (the second time varied, or as call and answer), and a 4-bar ending. The band plays
 * the chords in its style; the lead plays the tune (TUNE), leaves it to you (SOLO), or plays a phrase and waits for
 * your answer (CALL). The same tune code always makes the same tune.
 *
 * A tune code is 7 characters, shown as ABC-DEFG: the key and scale (1st: C, Cm, C#, ... Bm), the style (2nd), the
 * tempo within the style's range (3rd), and a 20-bit seed (the last four). */
#pragma once
#include <stdint.h>

typedef uint64_t vt_code_t;
#define VT_CODE_VALID ((vt_code_t)1 << 34)
enum { ST_MUSETTE, ST_CHANSON, ST_CHACHA, ST_EXOTICA, ST_BEAT, ST_SPACE, ST_COUNT };
enum { CQ_MAJ, CQ_MIN, CQ_DOM7, CQ_MAJ7, CQ_MIN7, CQ_DIM7, CQ_MIN6, CQ_MAJ6, CQ_COUNT };
static const int8_t VT_CQ_IV[CQ_COUNT][4] = {
    {0, 4, 7, 12}, {0, 3, 7, 12}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 3, 6, 9}, {0, 3, 7, 9}, {0, 4, 7, 9}};
static const char *const VT_CQ_NAME[CQ_COUNT] = {"", "m", "7", "maj7", "m7", "dim", "m6", "6"};
static const char *const VT_NOTE_NAMES[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};

typedef struct {
    const char *name, *abbr;
    uint8_t meter;                               /* beats per bar (3 or 4); a beat is 4 steps */
    uint8_t bpm_lo, bpm_hi, swing;               /* swing: % of a step the off-sixteenths come late */
    uint8_t comp, bass;                          /* the band's sounds */
} vt_style_t;
static const vt_style_t VT_STYLES[ST_COUNT] = {
    {"MUSETTE", "MUSET", 3, 150, 190, 0, BV_REEDS, BV_BASS},
    {"CHANSON", "CHANS", 4, 70, 96, 14, BV_PIANO, BV_BASS},
    {"CHA-CHA", "CHA", 4, 108, 126, 0, BV_PIANO, BV_BASS},
    {"EXOTICA", "EXOT", 4, 78, 100, 8, BV_VIBES, BV_BASS},
    {"BEAT POP", "BEAT", 4, 118, 140, 4, BV_ORGAN, BV_BASS},
    {"SPACE AGE", "SPACE", 4, 60, 88, 0, BV_STRINGS, BV_BASS},
};

/* chord progressions: 8 bars, two chords a bar (the second 0xFF: the bar keeps the first); a chord is
 * (semitones above the key) << 4 | quality */
#define C_(r, q) (uint8_t)(((r) << 4) | (q))
#define NO 0xFFu
typedef struct { uint8_t c[8][2]; } vt_prog_t;
/* [style][major 0 / minor 1][A1, A2, B] */
static const vt_prog_t VT_PROGS[ST_COUNT][2][3] = {
    {   /* MUSETTE */
        {{{{C_(0, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}}},
         {{{C_(0, CQ_MAJ), NO}, {C_(0, CQ_DOM7), NO}, {C_(5, CQ_MAJ), NO}, {C_(5, CQ_MIN6), NO}, {C_(0, CQ_MAJ), NO}, {C_(9, CQ_DOM7), NO}, {C_(2, CQ_MIN7), C_(7, CQ_DOM7)}, {C_(0, CQ_MAJ), NO}}},
         {{{C_(5, CQ_MAJ), NO}, {C_(5, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(2, CQ_DOM7), NO}, {C_(2, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}}}},
        {{{{C_(0, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}}},
         {{{C_(0, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}, {C_(5, CQ_MIN), NO}, {C_(5, CQ_MIN), NO}, {C_(8, CQ_MAJ), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}}},
         {{{C_(5, CQ_MIN), NO}, {C_(5, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}, {C_(8, CQ_MAJ), NO}, {C_(8, CQ_MAJ), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}}}},
    },
    {   /* CHANSON */
        {{{{C_(0, CQ_MAJ7), NO}, {C_(9, CQ_MIN7), NO}, {C_(2, CQ_MIN7), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(9, CQ_DOM7), NO}, {C_(2, CQ_MIN7), C_(7, CQ_DOM7)}, {C_(0, CQ_MAJ6), NO}}},
         {{{C_(0, CQ_MAJ7), NO}, {C_(0, CQ_DOM7), NO}, {C_(5, CQ_MAJ7), NO}, {C_(5, CQ_MIN6), NO}, {C_(4, CQ_MIN7), C_(9, CQ_DOM7)}, {C_(2, CQ_MIN7), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MAJ6), NO}}},
         {{{C_(4, CQ_MIN7), NO}, {C_(9, CQ_DOM7), NO}, {C_(2, CQ_MIN7), NO}, {C_(7, CQ_DOM7), NO}, {C_(4, CQ_MIN7), NO}, {C_(9, CQ_DOM7), NO}, {C_(2, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}}}},
        {{{{C_(0, CQ_MIN), NO}, {C_(5, CQ_MIN6), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN), NO}, {C_(8, CQ_MAJ7), NO}, {C_(2, CQ_DIM7), C_(7, CQ_DOM7)}, {C_(0, CQ_MIN), NO}, {C_(7, CQ_DOM7), NO}}},
         {{{C_(0, CQ_MIN), NO}, {C_(5, CQ_MIN6), NO}, {C_(10, CQ_DOM7), NO}, {C_(3, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(2, CQ_DIM7), C_(7, CQ_DOM7)}, {C_(0, CQ_MIN6), NO}, {C_(0, CQ_MIN6), NO}}},
         {{{C_(5, CQ_MIN7), NO}, {C_(10, CQ_DOM7), NO}, {C_(3, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(2, CQ_DIM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN), NO}, {C_(7, CQ_DOM7), NO}}}},
    },
    {   /* CHA-CHA */
        {{{{C_(0, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(2, CQ_MIN7), C_(7, CQ_DOM7)}, {C_(0, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(2, CQ_MIN7), C_(7, CQ_DOM7)}, {C_(0, CQ_MAJ), NO}, {C_(7, CQ_DOM7), NO}}},
         {{{C_(0, CQ_MAJ), NO}, {C_(9, CQ_MIN7), NO}, {C_(2, CQ_MIN7), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MAJ), NO}, {C_(9, CQ_MIN7), NO}, {C_(2, CQ_MIN7), C_(7, CQ_DOM7)}, {C_(0, CQ_MAJ), NO}}},
         {{{C_(5, CQ_MAJ), NO}, {C_(5, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(2, CQ_DOM7), NO}, {C_(2, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}}}},
        {{{{C_(0, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}, {C_(5, CQ_MIN), C_(7, CQ_DOM7)}, {C_(0, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}, {C_(5, CQ_MIN), C_(7, CQ_DOM7)}, {C_(0, CQ_MIN), NO}, {C_(7, CQ_DOM7), NO}}},
         {{{C_(0, CQ_MIN), NO}, {C_(5, CQ_MIN), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN), NO}, {C_(8, CQ_MAJ), NO}, {C_(5, CQ_MIN), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN), NO}}},
         {{{C_(8, CQ_MAJ), NO}, {C_(8, CQ_MAJ), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN), NO}, {C_(5, CQ_MIN), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}}}},
    },
    {   /* EXOTICA */
        {{{{C_(0, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(10, CQ_MAJ7), NO}, {C_(10, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(5, CQ_MIN6), NO}, {C_(0, CQ_MAJ7), NO}, {C_(7, CQ_DOM7), NO}}},
         {{{C_(0, CQ_MAJ7), NO}, {C_(1, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(1, CQ_MAJ7), NO}, {C_(5, CQ_MAJ7), NO}, {C_(5, CQ_MIN6), NO}, {C_(0, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}}},
         {{{C_(3, CQ_MAJ7), NO}, {C_(3, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(2, CQ_MIN7), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(7, CQ_DOM7), NO}}}},
        {{{{C_(0, CQ_MIN6), NO}, {C_(0, CQ_MIN6), NO}, {C_(8, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(0, CQ_MIN6), NO}, {C_(5, CQ_MIN6), NO}, {C_(1, CQ_MAJ7), NO}, {C_(7, CQ_DOM7), NO}}},
         {{{C_(0, CQ_MIN6), NO}, {C_(1, CQ_MAJ7), NO}, {C_(0, CQ_MIN6), NO}, {C_(1, CQ_MAJ7), NO}, {C_(5, CQ_MIN6), NO}, {C_(8, CQ_MAJ7), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN6), NO}}},
         {{{C_(8, CQ_MAJ7), NO}, {C_(10, CQ_DOM7), NO}, {C_(0, CQ_MIN6), NO}, {C_(0, CQ_MIN6), NO}, {C_(5, CQ_MIN6), NO}, {C_(8, CQ_MAJ7), NO}, {C_(7, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}}}},
    },
    {   /* BEAT POP */
        {{{{C_(0, CQ_MAJ), NO}, {C_(9, CQ_MIN), NO}, {C_(5, CQ_MAJ), NO}, {C_(7, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(9, CQ_MIN), NO}, {C_(5, CQ_MAJ), C_(7, CQ_DOM7)}, {C_(0, CQ_MAJ), NO}}},
         {{{C_(0, CQ_MAJ), NO}, {C_(5, CQ_MAJ), NO}, {C_(7, CQ_MAJ), NO}, {C_(5, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(5, CQ_MAJ), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MAJ), NO}}},
         {{{C_(5, CQ_MAJ), NO}, {C_(7, CQ_MAJ), NO}, {C_(0, CQ_MAJ), NO}, {C_(9, CQ_MIN), NO}, {C_(5, CQ_MAJ), NO}, {C_(7, CQ_MAJ), NO}, {C_(2, CQ_DOM7), NO}, {C_(7, CQ_DOM7), NO}}}},
        {{{{C_(0, CQ_MIN), NO}, {C_(10, CQ_MAJ), NO}, {C_(8, CQ_MAJ), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN), NO}, {C_(10, CQ_MAJ), NO}, {C_(8, CQ_MAJ), C_(7, CQ_DOM7)}, {C_(0, CQ_MIN), NO}}},
         {{{C_(0, CQ_MIN), NO}, {C_(5, CQ_MIN), NO}, {C_(10, CQ_MAJ), NO}, {C_(3, CQ_MAJ), NO}, {C_(8, CQ_MAJ), NO}, {C_(5, CQ_MIN), NO}, {C_(7, CQ_DOM7), NO}, {C_(0, CQ_MIN), NO}}},
         {{{C_(5, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}, {C_(8, CQ_MAJ), NO}, {C_(10, CQ_MAJ), NO}, {C_(5, CQ_MIN), NO}, {C_(0, CQ_MIN), NO}, {C_(8, CQ_MAJ), NO}, {C_(7, CQ_DOM7), NO}}}},
    },
    {   /* SPACE AGE */
        {{{{C_(0, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(1, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}}},
         {{{C_(0, CQ_MAJ7), NO}, {C_(4, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(4, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(1, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}}},
         {{{C_(3, CQ_MAJ7), NO}, {C_(10, CQ_MAJ7), NO}, {C_(5, CQ_MAJ7), NO}, {C_(5, CQ_MAJ7), NO}, {C_(2, CQ_MIN7), NO}, {C_(1, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}, {C_(0, CQ_MAJ7), NO}}}},
        {{{{C_(0, CQ_MIN7), NO}, {C_(0, CQ_MIN7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(0, CQ_MIN7), NO}, {C_(1, CQ_MAJ7), NO}, {C_(0, CQ_MIN7), NO}, {C_(7, CQ_DOM7), NO}}},
         {{{C_(0, CQ_MIN7), NO}, {C_(3, CQ_MAJ7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(3, CQ_MAJ7), NO}, {C_(0, CQ_MIN7), NO}, {C_(1, CQ_MAJ7), NO}, {C_(0, CQ_MIN7), NO}, {C_(0, CQ_MIN7), NO}}},
         {{{C_(3, CQ_MAJ7), NO}, {C_(10, CQ_MAJ7), NO}, {C_(5, CQ_MIN7), NO}, {C_(5, CQ_MIN7), NO}, {C_(8, CQ_MAJ7), NO}, {C_(1, CQ_MAJ7), NO}, {C_(0, CQ_MIN7), NO}, {C_(7, CQ_DOM7), NO}}}},
    },
};
#undef C_

/* melody rhythms, one bar each: up to 6 notes as (start step, length in steps); 0xFF ends */
typedef struct { uint8_t n[6][2]; } vt_rhythm_t;
static const vt_rhythm_t VT_RH3[6] = {             /* 3/4 */
    {{{0, 12}, {0xFF, 0}}},
    {{{0, 8}, {8, 4}, {0xFF, 0}}},
    {{{0, 4}, {4, 4}, {8, 4}, {0xFF, 0}}},
    {{{0, 4}, {4, 2}, {6, 2}, {8, 4}, {0xFF, 0}}},
    {{{0, 6}, {6, 2}, {8, 4}, {0xFF, 0}}},
    {{{0, 2}, {2, 2}, {4, 2}, {6, 2}, {8, 4}, {0xFF, 0}}},
};
static const vt_rhythm_t VT_RH4[8] = {             /* 4/4 */
    {{{0, 16}, {0xFF, 0}}},
    {{{0, 8}, {8, 8}, {0xFF, 0}}},
    {{{0, 4}, {4, 4}, {8, 8}, {0xFF, 0}}},
    {{{0, 6}, {6, 2}, {8, 8}, {0xFF, 0}}},
    {{{0, 2}, {2, 2}, {4, 2}, {6, 2}, {8, 4}, {12, 4}}},
    {{{0, 3}, {3, 3}, {6, 2}, {8, 4}, {12, 4}, {0xFF, 0}}},
    {{{4, 4}, {8, 4}, {12, 4}, {0xFF, 0}}},
    {{{0, 6}, {6, 6}, {12, 4}, {0xFF, 0}}},
};
/* which rhythms each style likes for its motif bars (indexes into VT_RH3 / VT_RH4) */
static const uint8_t VT_STYLE_RH[ST_COUNT][4] = {
    {2, 3, 4, 5}, {3, 2, 7, 4}, {5, 6, 2, 4}, {7, 3, 1, 2}, {5, 4, 2, 6}, {1, 0, 3, 7}};

#define VT_INTRO 4u
#define VT_END 4u
#define VT_MAXBARS (VT_INTRO + 64u + VT_END)
#define VT_MAXSTEPS (VT_MAXBARS * 16u)
enum { SEC_INTRO, SEC_A, SEC_B, SEC_END };
static const char *const VT_SEC_NAMES[4] = {"INTRO", "A", "B", "ENDING"};
enum { LM_TUNE, LM_SOLO, LM_CALL, LM_COUNT };
static const char *const VT_LM_NAMES[LM_COUNT] = {"TUNE", "SOLO", "CALL"};

typedef struct {
    uint8_t style, minor, key, bpm, spb, nbars;
    uint8_t chord[VT_MAXBARS][2];                /* absolute: pitch class << 4 | quality */
    uint8_t sec[VT_MAXBARS];                     /* SEC_* */
    uint8_t call[VT_MAXBARS];                    /* 1: the lead plays this bar (CALL mode) */
    uint8_t mel[VT_MAXSTEPS], mlen[VT_MAXSTEPS]; /* the tune: MIDI note (0: none) and its length in steps */
    uint16_t nsteps;
    vt_code_t code;
} vt_score_t;
static vt_score_t vt_scores[2] VT_POOL;

/* ------------------------------------------------------------------------------------------------ tune codes */

static const char VT_B32[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
static vt_code_t vt_code_make(uint32_t keysc, uint32_t style, uint32_t tempo, uint32_t seed)
{
    return VT_CODE_VALID | ((vt_code_t)(keysc % 24u) << 29) | ((vt_code_t)(style % ST_COUNT) << 24) |
           ((vt_code_t)(tempo & 31u) << 19) | (vt_code_t)(seed & 0x7FFFFu);
}
#define VT_CODE_KEYSC(c) ((uint32_t)((c) >> 29) & 31u)  /* key * 2 + minor */
#define VT_CODE_STYLE(c) ((uint32_t)((c) >> 24) & 31u)
#define VT_CODE_TEMPO(c) ((uint32_t)((c) >> 19) & 31u)
#define VT_CODE_SEED(c) ((uint32_t)(c) & 0x7FFFFu)
/* the places of the text and how many characters each takes */
static const uint8_t VT_CODE_PLACES[7] = {24, ST_COUNT, 32, 16, 32, 32, 32};
static uint32_t vt_code_digit(vt_code_t c, uint32_t place)
{
    uint32_t s = VT_CODE_SEED(c);
    switch (place) {
    case 0: return VT_CODE_KEYSC(c) % 24u;
    case 1: return VT_CODE_STYLE(c) % ST_COUNT;
    case 2: return VT_CODE_TEMPO(c);
    case 3: return (s >> 15) & 15u;
    case 4: return (s >> 10) & 31u;
    case 5: return (s >> 5) & 31u;
    default: return s & 31u;
    }
}
static vt_code_t vt_code_set_digit(vt_code_t c, uint32_t place, uint32_t v)
{
    uint32_t ks = vt_code_digit(c, 0), st = vt_code_digit(c, 1), t = vt_code_digit(c, 2), s = VT_CODE_SEED(c);
    switch (place) {
    case 0: ks = v; break;
    case 1: st = v; break;
    case 2: t = v; break;
    case 3: s = (s & ~(15u << 15)) | ((v & 15u) << 15); break;
    case 4: s = (s & ~(31u << 10)) | ((v & 31u) << 10); break;
    case 5: s = (s & ~(31u << 5)) | ((v & 31u) << 5); break;
    default: s = (s & ~31u) | (v & 31u); break;
    }
    return vt_code_make(ks, st, t, s);
}
static void vt_code_text(vt_code_t c, char *s)   /* "ABC-DEFG" */
{
    uint32_t i, j = 0;
    for (i = 0; i < 7u; i++) {
        if (i == 3u) s[j++] = '-';
        s[j++] = VT_B32[vt_code_digit(c, i) & 31u];
    }
    s[j] = 0;
}
static int vt_code_parse(const char *s, vt_code_t *out)
{
    uint32_t d[7], n = 0, i;
    vt_code_t c = VT_CODE_VALID;
    for (; *s && n < 7u; s++) {
        char ch = *s;
        int32_t v = -1;
        if (ch == '-' || ch == ' ') continue;
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
        if (ch == 'O') ch = '0';
        if (ch == 'I' || ch == 'L') ch = '1';
        for (i = 0; i < 32u; i++) if (VT_B32[i] == ch) v = (int32_t)i;
        if (v < 0) return -1;
        d[n++] = (uint32_t)v;
    }
    if (n != 7u) return -1;
    for (i = 0; i < 7u; i++) if (d[i] >= VT_CODE_PLACES[i]) return -1;
    for (i = 0; i < 7u; i++) c = vt_code_set_digit(c, i, d[i]);
    *out = c;
    return 0;
}
static void vt_chord_name(uint32_t ch, char *s, uint32_t cap)
{
    uint32_t n = 0;
    const char *a = VT_NOTE_NAMES[(ch >> 4) % 12u], *b = VT_CQ_NAME[(ch & 15u) % CQ_COUNT];
    while (*a && n + 1u < cap) s[n++] = *a++;
    while (*b && n + 1u < cap) s[n++] = *b++;
    s[n] = 0;
}
static uint32_t vt_style_bpm(uint32_t style, uint32_t tempo)
{
    const vt_style_t *S = &VT_STYLES[style % ST_COUNT];
    return S->bpm_lo + (uint32_t)(S->bpm_hi - S->bpm_lo) * (tempo & 31u) / 31u;
}

/* ------------------------------------------------------------------------------------------------ the composer */

static uint32_t vt_crng;
static uint32_t vt_cr(void)
{
    uint32_t x = vt_crng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    vt_crng = x ? x : 0x1234567u;
    return vt_crng;
}
static uint32_t vt_crn(uint32_t n) { return n ? (vt_cr() >> 8) % n : 0u; }

static const uint8_t VT_MAJ[7] = {0, 2, 4, 5, 7, 9, 11}, VT_MIN[7] = {0, 2, 3, 5, 7, 8, 10};

static uint32_t vt_is_chord_tone(uint32_t note, uint32_t ch)
{
    uint32_t k, pc = note % 12u, r = ch >> 4, q = ch & 15u;
    for (k = 0; k < 4u; k++) if ((r + (uint32_t)(VT_CQ_IV[q % CQ_COUNT][k] + 12)) % 12u == pc) return 1;
    return 0;
}
/* the scale's notes, low .. high, for the tune's range; minor uses the leading tone under a dominant */
static uint32_t vt_in_scale(uint32_t note, uint32_t key, uint32_t minor, uint32_t ch)
{
    uint32_t k, pc = (note + 12u - key) % 12u;
    const uint8_t *sc = minor ? VT_MIN : VT_MAJ;
    if (minor && (ch & 15u) == CQ_DOM7 && ((ch >> 4) + 12u - key) % 12u == 7u) {
        if (pc == 11u) return 1;
        if (pc == 10u) return 0;
    }
    for (k = 0; k < 7u; k++) if (sc[k] == pc) return 1;
    return 0;
}
static uint32_t vt_step_note(uint32_t from, int32_t dir, uint32_t key, uint32_t minor, uint32_t ch)
{
    uint32_t n = from, k;
    for (k = 0; k < 4u; k++) {
        n = (uint32_t)((int32_t)n + dir);
        if (vt_in_scale(n, key, minor, ch)) return n;
    }
    return from;
}
/* the nearest chord tone to want (within the range), on the side dir prefers */
static uint32_t vt_chord_near(int32_t want, uint32_t ch, uint32_t lo, uint32_t hi)
{
    int32_t d;
    for (d = 0; d < 12; d++) {
        if (want + d <= (int32_t)hi && want + d >= (int32_t)lo && vt_is_chord_tone((uint32_t)(want + d), ch)) return (uint32_t)(want + d);
        if (want - d >= (int32_t)lo && want - d <= (int32_t)hi && vt_is_chord_tone((uint32_t)(want - d), ch)) return (uint32_t)(want - d);
    }
    return (uint32_t)want;
}

/* one 8-bar phrase of the tune into the score, from bar b0; cad: 0 ends home (the tonic), 1 ends open (the dominant) */
static void vt_phrase(vt_score_t *sc, uint32_t b0, const uint8_t *motif_rh, uint32_t cad, uint32_t lo, uint32_t hi, uint32_t tonic,
                      int32_t peak)
{
    uint32_t bar, prev = tonic + (vt_crn(2) ? 4u : 7u);
    const vt_style_t *S = &VT_STYLES[sc->style];
    uint32_t spb = sc->spb;
    prev = vt_chord_near((int32_t)prev, sc->chord[b0][0], lo, hi);
    for (bar = 0; bar < 8u; bar++) {
        const vt_rhythm_t *R;
        uint32_t ri, k, b = b0 + bar;
        int32_t target;
        /* the rhythm: the motif's two bars repeat in 3-4 and 5-6; 4 and 8 rest on a long note */
        if (bar == 7u) ri = S->meter == 3u ? 0u : (vt_crn(2) ? 0u : 1u);
        else if (bar == 3u) ri = S->meter == 3u ? (vt_crn(2) ? 0u : 1u) : (vt_crn(2) ? 1u : 3u);
        else ri = motif_rh[bar & 1u];
        R = S->meter == 3u ? &VT_RH3[ri % 6u] : &VT_RH4[ri % 8u];
        /* the contour: up to the peak near bar 5, then home */
        target = (int32_t)tonic + (bar < 5u ? peak * (int32_t)bar / 5 : peak * (int32_t)(7u - bar) / 2);
        for (k = 0; k < 6u && R->n[k][0] != 0xFFu; k++) {
            uint32_t st = R->n[k][0], len = R->n[k][1], half = st >= spb / 2u ? 1u : 0u;
            uint32_t ch = sc->chord[b][half] != NO ? sc->chord[b][half] : sc->chord[b][0], note;
            uint32_t strong = st == 0u || len >= 4u || (st % 4u == 0u && vt_crn(3) == 0u);
            if (bar == 7u && k == 0u) {           /* the cadence */
                note = cad ? vt_chord_near((int32_t)tonic + 7, ch, lo, hi) : vt_chord_near((int32_t)tonic, ch, lo, hi);
                if (!cad && note > tonic + 9u && tonic + 12u <= hi) note = tonic + 12u;
            } else if (strong) {
                int32_t want = ((int32_t)prev * 2 + target) / 3 + (int32_t)vt_crn(3) - 1;
                note = vt_chord_near(want, ch, lo, hi);
                if (note == prev && vt_crn(3)) note = vt_chord_near(want + (target > (int32_t)prev ? 3 : -3), ch, lo, hi);
            } else {
                int32_t dir = target > (int32_t)prev ? 1 : target < (int32_t)prev ? -1 : (vt_crn(2) ? 1 : -1);
                if (vt_crn(5) == 0u) dir = -dir;
                note = vt_step_note(prev, dir, sc->key, sc->minor, ch);
                if (vt_crn(6) == 0u) note = vt_step_note(note, dir, sc->key, sc->minor, ch);   /* a little leap */
            }
            if (note < lo) note += 12u;
            if (note > hi) note -= 12u;
            sc->mel[b * spb + st] = (uint8_t)note;
            sc->mlen[b * spb + st] = (uint8_t)len;
            prev = note;
        }
    }
}

static void vt_copy_bars(vt_score_t *sc, uint32_t from, uint32_t to, uint32_t n)
{
    uint32_t i, spb = sc->spb;
    for (i = 0; i < n * spb; i++) { sc->mel[to * spb + i] = sc->mel[from * spb + i]; sc->mlen[to * spb + i] = sc->mlen[from * spb + i]; }
}

/* THEME: two bars you played, which every A section of the tune then begins with (in the tune's key) */
#define VT_THEME_N 32u                            /* two bars of sixteenths (4/4) */
typedef struct {
    int8_t off[VT_THEME_N];                       /* semitones from the tonic; -128: no note starts here */
    uint8_t len[VT_THEME_N];                      /* in sixteenths */
    uint8_t spb;                                  /* the bar it was played in: 16 (4/4) or 12 (3/4) */
    uint8_t on, minor, pad[2];                    /* minor: it was played over a minor tune */
} vt_theme_t;
static vt_theme_t vt_theme;                       /* (main writes it, then composes) */
static void vt_theme_apply(vt_score_t *sc, uint32_t tonic, uint32_t lo, uint32_t hi)
{
    static const uint8_t A_STARTS[6] = {0, 8, 24, 32, 40, 56};
    uint32_t a, i, spb = sc->spb, rs = vt_theme.spb ? vt_theme.spb : 16u;
    if (!vt_theme.on || !vt_theme.spb) return;
    for (a = 0; a < 6u; a++) {
        uint32_t s0 = (VT_INTRO + A_STARTS[a]) * spb;
        for (i = 0; i < 2u * spb; i++) { sc->mel[s0 + i] = 0; sc->mlen[s0 + i] = 0; }
        for (i = 0; i < 2u * rs && i < VT_THEME_N; i++) {
            int32_t n;
            uint32_t st = i * spb / rs, len = (uint32_t)vt_theme.len[i] * spb / rs;
            if (vt_theme.off[i] == -128) continue;
            n = (int32_t)tonic + vt_theme.off[i];
            if (vt_theme.minor != sc->minor) {   /* a major theme in a minor tune (or back): the 3rd, 6th and 7th follow */
                uint32_t pc = (uint32_t)(vt_theme.off[i] + 120) % 12u;
                if (sc->minor && (pc == 4u || pc == 9u || pc == 11u)) n--;
                else if (!sc->minor && (pc == 3u || pc == 8u || pc == 10u)) n++;
            }
            while (n < (int32_t)lo - 5) n += 12;
            while (n > (int32_t)hi + 5) n -= 12;
            if (len < 1u) len = 1u;
            if (st + len > 2u * spb) len = 2u * spb - st;
            sc->mel[s0 + st] = (uint8_t)n;
            sc->mlen[s0 + st] = (uint8_t)len;
        }
    }
}

static void vt_compose(vt_score_t *sc, vt_code_t code, uint32_t lead_mode)
{
    uint32_t ks = VT_CODE_KEYSC(code) % 24u, style = VT_CODE_STYLE(code) % ST_COUNT;
    uint32_t i, b, ch, tonic, lo, hi, spb, sel_a;
    uint8_t motif[2], motif2[2];
    const vt_style_t *S = &VT_STYLES[style];
    const vt_prog_t *pA1, *pA2, *pB;
    int32_t peak;
    sc->code = code;
    sc->style = (uint8_t)style;
    sc->key = (uint8_t)(ks >> 1);
    sc->minor = (uint8_t)(ks & 1u);
    sc->bpm = (uint8_t)vt_style_bpm(style, VT_CODE_TEMPO(code));
    sc->spb = (uint8_t)(S->meter * 4u);
    spb = sc->spb;
    sc->nbars = (uint8_t)VT_MAXBARS;
    sc->nsteps = (uint16_t)(VT_MAXBARS * spb);
    for (i = 0; i < VT_MAXSTEPS; i++) { sc->mel[i] = 0; sc->mlen[i] = 0; }
    vt_crng = VT_CODE_SEED(code) * 2654435761u + style * 40503u + ks * 977u + 0x5BD1E995u;
    if (!vt_crng) vt_crng = 1u;
    vt_cr(); vt_cr();
    sel_a = vt_crn(2);
    pA1 = &VT_PROGS[style][sc->minor][sel_a ? 1 : 0];
    pA2 = &VT_PROGS[style][sc->minor][vt_crn(3) == 0u ? (sel_a ? 0 : 1) : (sel_a ? 1 : 0)];
    pB = &VT_PROGS[style][sc->minor][2];
    /* the chords: intro (the A's last four bars), A A B A, A A B A, the ending */
    for (b = 0; b < VT_MAXBARS; b++) {
        const vt_prog_t *p;
        uint32_t pb, sec, k;
        if (b < VT_INTRO) { p = pA1; pb = 4u + b; sec = SEC_INTRO; }
        else if (b >= VT_INTRO + 64u) { p = pA1; pb = 7u; sec = SEC_END; if (b == VT_INTRO + 64u + 1u) pb = 6u; }
        else {
            uint32_t ph = ((b - VT_INTRO) / 8u) % 4u;
            pb = (b - VT_INTRO) % 8u;
            p = ph == 0u ? pA1 : ph == 2u ? pB : pA2;
            sec = ph == 2u ? SEC_B : SEC_A;
        }
        for (k = 0; k < 2u; k++) {
            uint32_t c = p->c[pb][k];
            if (sec == SEC_END && b != VT_INTRO + 64u + 1u) c = k ? NO : (sc->minor ? (0u << 4 | CQ_MIN) : (0u << 4 | CQ_MAJ6));
            if (c == NO) { sc->chord[b][k] = NO; continue; }
            sc->chord[b][k] = (uint8_t)((((c >> 4) + sc->key) % 12u) << 4 | (c & 15u));
        }
        sc->sec[b] = (uint8_t)sec;
        sc->call[b] = 1;
    }
    /* the tune's range: around the tonic from G3 to E5 */
    tonic = 60u + sc->key;
    if (tonic > 66u) tonic -= 12u;
    lo = tonic - 5u; hi = tonic + 16u;
    peak = 7 + (int32_t)vt_crn(6);
    motif[0] = VT_STYLE_RH[style][vt_crn(4)];
    motif[1] = VT_STYLE_RH[style][vt_crn(4)];
    motif2[0] = VT_STYLE_RH[style][vt_crn(4)];
    motif2[1] = VT_STYLE_RH[style][vt_crn(4)];
    ch = VT_INTRO;
    vt_phrase(sc, ch, motif, 1, lo, hi, tonic, peak);              /* A1: ends open */
    vt_phrase(sc, ch + 8u, motif, 0, lo, hi, tonic, peak);         /* A2: ends home; the same start when its chords allow */
    if (pA2 == pA1) vt_copy_bars(sc, ch, ch + 8u, 6);
    vt_phrase(sc, ch + 16u, motif2, 1, lo, hi, tonic + (sc->minor ? 3u : 5u), peak - 3);   /* B: elsewhere, ends open */
    vt_copy_bars(sc, ch + 8u, ch + 24u, 8);                        /* the last A is the second */
    /* the second time through: the same tune, a little ornamented (long notes split into a note and its neighbour) */
    vt_copy_bars(sc, ch, ch + 32u, 32);
    for (b = ch + 32u; b < ch + 64u; b++) {
        uint32_t st;
        for (st = 0; st < spb; st++) {
            uint32_t s = b * spb + st, len = sc->mlen[s];
            if (sc->mel[s] && len >= 8u && (b % 8u) != ((ch + 7u) % 8u) && vt_crn(2)) {
                uint32_t half = st + len / 2u >= spb / 2u ? 1u : 0u, c2 = sc->chord[b][half] != NO ? sc->chord[b][half] : sc->chord[b][0];
                sc->mlen[s] = (uint8_t)(len / 2u);
                if (st + len / 2u < spb) {
                    uint32_t nb = vt_step_note(sc->mel[s], vt_crn(2) ? 1 : -1, sc->key, sc->minor, c2);
                    if (len - len / 2u >= 8u && !vt_is_chord_tone(nb, c2)) nb = vt_chord_near((int32_t)nb, c2, sc->mel[s] > 12u ? sc->mel[s] - 12u : 0u, sc->mel[s] + 12u);   /* a long one rests on the chord */
                    sc->mel[s + len / 2u] = (uint8_t)nb;
                    sc->mlen[s + len / 2u] = (uint8_t)(len - len / 2u);
                }
            }
        }
        /* CALL: the lead plays the first two bars of each four; you answer in the other two */
        sc->call[b] = ((b - ch) % 4u) < 2u;
    }
    vt_theme_apply(sc, tonic, lo, hi);
    /* the ending: home, held */
    {
        uint32_t e = (VT_INTRO + 64u) * spb;
        sc->mel[e] = (uint8_t)vt_chord_near((int32_t)tonic + 7, sc->chord[VT_INTRO + 64u][0], lo, hi);
        sc->mlen[e] = (uint8_t)(spb);
        sc->mel[e + spb] = (uint8_t)vt_chord_near((int32_t)tonic + 4, sc->chord[VT_INTRO + 65u][0], lo, hi);
        sc->mlen[e + spb] = (uint8_t)(spb);
        sc->mel[e + 2u * spb] = (uint8_t)tonic;
        sc->mlen[e + 2u * spb] = (uint8_t)(2u * spb - 2u);
    }
    (void)lead_mode;
}

/* ------------------------------------------------------------------------------------------------ sequencer */

static volatile uint8_t vt_seq_req;             /* 1 play the other score, 2 stop, 3 play the current from the top,
                                                   4 take the other score but stay stopped */
static volatile uint8_t vt_seq_cur;             /* (audio writes) */
static volatile uint8_t vt_seq_playing;         /* (audio writes) */
static volatile uint8_t vt_seq_ended;           /* (audio sets, main clears) */
static volatile uint16_t vt_seq_step;           /* (audio writes) */
static volatile uint8_t vt_bpm_over;            /* main: 0 = the tune's tempo */
static volatile uint8_t vt_lead_mode;           /* main: TUNE, SOLO, CALL (read as the song plays) */
static int32_t vt_seq_acc;                      /* Q8 samples until the next step */
static uint32_t vt_seq_steplen;                 /* Q8 samples per step */
static uint32_t vt_tune_left;                   /* blocks until the tune's note lets go */
static uint32_t vt_bar_rng;
static volatile uint8_t vt_count_in;            /* main: one bar of clicks before the band starts */
static uint32_t vt_seq_count;                   /* steps of count-in still to go */
/* recording a THEME: 1 armed (it starts at the next bar), 2 recording two bars, 3 done (main takes it) */
static volatile uint8_t vt_rec_state;
static uint32_t vt_rec_from, vt_rec_open;       /* the step it started; the step of the note still held (255: none) */
static uint8_t vt_rec_note[VT_THEME_N], vt_rec_len[VT_THEME_N], vt_rec_spb;
static void vt_rec_close(uint32_t at)
{
    if (vt_rec_open < VT_THEME_N) {
        uint32_t l = at > vt_rec_open ? at - vt_rec_open : 1u;
        vt_rec_len[vt_rec_open] = (uint8_t)l;
        vt_rec_open = 255u;
    }
}
static uint32_t vt_rec_pos(void)                /* the sixteenth we are in, from the recording's start (rounded) */
{
    uint32_t st = vt_seq_step, p;
    if (vt_seq_acc > (int32_t)(vt_seq_steplen >> 1)) st = st ? st - 1u : 0u;   /* (early in the step: this one) */
    p = st > vt_rec_from ? st - vt_rec_from : 0u;
    return p;
}
static void vt_rec_key(uint32_t on, uint32_t q)
{
    uint32_t p;
    if (vt_rec_state != 2u) return;
    p = vt_rec_pos();
    if (p >= 2u * vt_rec_spb) return;
    if (on) {
        vt_rec_close(p);
        vt_rec_note[p] = (uint8_t)(q >> 1);
        vt_rec_len[p] = 1u;
        vt_rec_open = p;
    } else if (vt_rec_open < VT_THEME_N && vt_rec_note[vt_rec_open] == (uint8_t)(q >> 1)) vt_rec_close(p);
}

static uint32_t vt_step_blocks(uint32_t steps) { return (steps * (vt_seq_steplen >> 8)) / VT_BLK; }

static void vt_seq_set_tempo(const vt_score_t *sc)
{
    uint32_t bpm = vt_bpm_over ? vt_bpm_over : sc->bpm;
    if (bpm < 40u) bpm = 40u;
    vt_seq_steplen = (44100u * 60u * 256u / 4u) / bpm;
    vt_rep_steplen = vt_seq_steplen >> 8;
    {   /* the echo: a dotted eighth, or a quarter when slow enough to fit */
        uint32_t e = (vt_seq_steplen >> 8) * 3u;
        vt_echo_T = e < 30000u ? e : e / 2u;
    }
}
static uint32_t vt_br(void) { uint32_t x = vt_bar_rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; vt_bar_rng = x ? x : 1u; return vt_bar_rng >> 8; }

/* the chord's notes for the comping hand: three or four, around G3..G4 */
static void vt_comp(const vt_score_t *sc, uint32_t ch, uint32_t snd, uint32_t vel, uint32_t len, uint32_t nnotes)
{   /* the chord's notes for the comping hand, around G3..A#4 (three: no root, the bass has it) */
    uint32_t k, r = ch >> 4, q = (ch & 15u) % CQ_COUNT;
    for (k = 0; k < nnotes && k < 4u; k++) {
        uint32_t n = 48u + r + (uint32_t)VT_CQ_IV[q][(k + (nnotes == 3u ? 1u : 0u)) & 3u];
        while (n < 55u) n += 12u;
        while (n > 70u) n -= 12u;
        vt_band_note(snd, n, vel, len, 18u + k * 10u);
    }
    (void)sc;
}

static void vt_seq_step_play(const vt_score_t *sc, uint32_t st)
{
    uint32_t spb = sc->spb, bar = st / spb, s = st % spb, half = s >= spb / 2u ? 1u : 0u;
    uint32_t ch = sc->chord[bar][half] != NO ? sc->chord[bar][half] : sc->chord[bar][0];
    uint32_t root = 36u + (ch >> 4), fifth, sec = sc->sec[bar];
    const vt_style_t *S = &VT_STYLES[sc->style];
    uint32_t fill = (bar >= VT_INTRO && ((bar - VT_INTRO) % 8u) == 7u) || bar + 1u == VT_INTRO;
    uint32_t last = sec == SEC_END && bar >= VT_INTRO + 66u;
    if (root > 45u) root -= 12u;
    fifth = root + 7u;
    if (fifth > 47u) fifth -= 12u;                /* (the fifth below when the root is high) */
    if (s == 0u) vt_bar_rng = (uint32_t)bar * 2654435761u + (uint32_t)sc->code + 77u;
    /* the tune */
    if (sc->mel[st] && sec != SEC_INTRO && (vt_lead_mode == LM_TUNE || (vt_lead_mode == LM_CALL && sc->call[bar]))) {
        vt_lead_tune((uint32_t)sc->mel[st] * 2u);
        vt_tune_left = vt_step_blocks(sc->mlen[st]) - (sc->mlen[st] > 2u ? vt_step_blocks(1) / 3u : vt_step_blocks(1) / 5u);
        if (!vt_tune_left) vt_tune_left = 1;
    }
    if (last && s == 0u && bar == VT_INTRO + 66u) {   /* the last chord, held */
        vt_band_note(S->bass, 36u + (sc->chord[bar][0] >> 4) - ((sc->chord[bar][0] >> 4) > 9u ? 12u : 0u), 100, vt_step_blocks(spb * 2u), 30);
        vt_comp(sc, sc->chord[bar][0], S->comp == BV_PIANO ? BV_STRINGS : S->comp, 70, vt_step_blocks(spb * 2u - 2u), 4);
        if (sc->style != ST_SPACE) vt_drum_hit(DR_TAMB, 70);
        return;
    }
    if (last) return;
    switch (sc->style) {
    case ST_MUSETTE:                             /* oom-pah-pah */
        if (s == 0u) vt_band_note(S->bass, (bar & 1u) ? fifth : root, 104, vt_step_blocks(3), 30);
        if (s == 4u || s == 8u) vt_comp(sc, ch, S->comp, s == 4u ? 76 : 66, vt_step_blocks(3), 3);
        if (s == 0u) vt_drum_hit(DR_KICK, 64);
        if (s == 4u || s == 8u) vt_drum_hit(DR_SWISH, s == 4u ? 70 : 54);
        if (fill && s == 10u) vt_drum_hit(DR_BRUSH, 80);
        break;
    case ST_CHANSON:                             /* a piano, a bass, brushes */
        if (s == 0u) vt_band_note(S->bass, root, 100, vt_step_blocks(7), 30);
        if (s == 8u) vt_band_note(S->bass, vt_br() % 3u ? fifth : root + 12u, 88, vt_step_blocks(7), 30);
        if (s == 14u && (vt_br() & 1u)) vt_band_note(S->bass, root + 11u - 12u * (root + 11u > 47u), 70, vt_step_blocks(2), 30);
        if (s == 0u || (s == 8u && sc->chord[bar][1] != NO)) vt_comp(sc, ch, S->comp, 66, vt_step_blocks(7), 4);
        if (s == 6u || s == 12u) vt_comp(sc, ch, S->comp, 44, vt_step_blocks(2), 3);
        if (s == 0u || s == 8u) vt_drum_hit(DR_SWISH, 60);
        if (s == 4u || s == 12u) vt_drum_hit(DR_BRUSH, 56);
        if (fill && s >= 12u && (s & 1u) == 0u) vt_drum_hit(DR_BRUSH, 40 + s * 3u);
        break;
    case ST_CHACHA:                              /* one, two-and, three; cha-cha-cha */
        if (s == 0u) vt_band_note(S->bass, root, 104, vt_step_blocks(5), 30);
        if (s == 6u) vt_band_note(S->bass, fifth, 90, vt_step_blocks(2), 30);
        if (s == 8u) vt_band_note(S->bass, root + 12u * (root < 40u), 96, vt_step_blocks(4), 30);
        if (s == 2u || s == 6u || s == 10u || s == 14u) vt_comp(sc, ch, S->comp, 58, vt_step_blocks(1), 3);
        if ((s & 3u) == 0u) vt_drum_hit(DR_COWBELL, s == 0u ? 76 : 58);
        if (s == 0u || s == 8u) vt_drum_hit(DR_GUIRO, 66);
        if (s == 2u || s == 10u) vt_drum_hit(DR_BONGO_HI, 60);
        if (s == 6u || s == 14u) vt_drum_hit(DR_BONGO_LO, 64);
        if (s == 12u || s == 14u) vt_drum_hit(DR_RIM, 74);
        if (s == 0u) vt_drum_hit(DR_KICK, 60);
        if (fill && s >= 8u) vt_drum_hit((s & 2u) ? DR_BONGO_HI : DR_BONGO_LO, 70);
        break;
    case ST_EXOTICA:                             /* vibes, hand drums, birds */
        if (s == 0u) vt_band_note(S->bass, root, 92, vt_step_blocks(7), 30);
        if (s == 8u) vt_band_note(S->bass, fifth, 80, vt_step_blocks(7), 30);
        if (s == 0u && (bar == 0u || sc->chord[bar][0] != sc->chord[bar - 1u][0])) vt_comp(sc, ch, BV_STRINGS, 50, vt_step_blocks(spb * 2u), 3);
        if (s % 4u == 0u) {
            uint32_t k = s / 4u, r = ch >> 4, q = (ch & 15u) % CQ_COUNT, n = 60u + r + (uint32_t)VT_CQ_IV[q][k & 3u];
            while (n > 79u) n -= 12u;
            vt_band_note(BV_VIBES, n, 56 + (k == 0u ? 10u : 0u), vt_step_blocks(6), 14u + k * 12u);
        }
        if (s == 0u || s == 8u) vt_drum_hit(DR_BONGO_LO, 62);
        if (s == 3u || s == 6u || s == 11u || s == 14u) vt_drum_hit(DR_BONGO_HI, 50);
        if ((s & 1u) == 0u) vt_drum_hit(DR_SHAKER, (s & 3u) ? 40 : 56);
        if (s == (vt_br() & 15u) && vt_br() % 5u == 0u) vt_drum_hit(DR_BIRD, 70);
        break;
    case ST_BEAT:                                /* drums, bass in eighths, organ off the beat */
        if ((s & 1u) == 0u) vt_band_note(S->bass, s < 8u ? root : (s == 12u ? fifth : root), s == 0u ? 104 : 84, vt_step_blocks(1) + 4u, 30);
        if (s == 2u || s == 6u || s == 10u || s == 14u) vt_comp(sc, ch, S->comp, 60, vt_step_blocks(2), 3);
        if (s == 0u || s == 8u || (s == 10u && (vt_br() & 1u))) vt_drum_hit(DR_KICK, 96);
        if (s == 4u || s == 12u) vt_drum_hit(DR_BRUSH, 108);
        if ((s & 1u) == 0u) vt_drum_hit(DR_HAT, (s & 3u) ? 44 : 60);
        if (s == 4u || s == 12u) vt_drum_hit(DR_TAMB, 64);
        if (fill && s >= 12u) vt_drum_hit(DR_BRUSH, 70 + s * 2u);
        break;
    default:                                     /* SPACE AGE: drones and bleeps, no drums */
        if (s == 0u) vt_band_note(S->bass, root, 84, vt_step_blocks(spb), 30);
        if (s == 0u && (bar == 0u || sc->chord[bar][0] != sc->chord[bar - 1u][0])) vt_comp(sc, ch, BV_STRINGS, 60, vt_step_blocks(spb * 2u), 4);
        if (vt_br() % 9u == 0u) {
            uint32_t r = ch >> 4, q = (ch & 15u) % CQ_COUNT, n = 72u + r + (uint32_t)VT_CQ_IV[q][vt_br() & 3u];
            while (n > 86u) n -= 12u;
            vt_band_note(BV_BELL, n, 50, vt_step_blocks(3), vt_br() % 64u);
        }
        break;
    }
    (void)sec;
}

/* once a block, in the audio interrupt */
static void vt_seq_block(void)
{
    const vt_score_t *sc;
    uint8_t req = vt_seq_req;
    if (req) {
        vt_seq_req = 0;
        if (req == 2u) {
            vt_seq_playing = 0;
            vt_band_all_off();
            vt_lead_tune(0);
            if (vt_rec_state == 2u) { vt_rec_close(vt_rec_pos()); vt_rec_state = 3; }
            else if (vt_rec_state == 1u) vt_rec_state = 0;
        } else if (req == 4u) {
            vt_seq_cur = (uint8_t)(vt_seq_cur ^ 1u);
            if (vt_seq_playing) { vt_seq_playing = 0; vt_band_all_off(); vt_lead_tune(0); }
            vt_seq_step = 0;
        } else {
            uint32_t was = vt_seq_playing;
            if (req == 1u) vt_seq_cur = (uint8_t)(vt_seq_cur ^ 1u);
            vt_band_all_off();
            vt_lead_tune(0);
            vt_seq_step = 0;
            vt_seq_acc = 0;
            vt_seq_playing = 1;
            vt_seq_ended = 0;
            vt_seq_count = vt_count_in && !was ? vt_scores[vt_seq_cur].spb : 0u;   /* one bar of clicks first (from stopped) */
        }
    }
    sc = &vt_scores[vt_seq_cur];
    vt_seq_set_tempo(sc);
    if (vt_tune_left) { if (--vt_tune_left == 0u) vt_lead_tune(0); }
    if (!vt_seq_playing) return;
    vt_seq_acc -= (int32_t)(VT_BLK << 8);
    while (vt_seq_acc <= 0) {
        uint32_t st = vt_seq_step, swing;
        if (vt_seq_count) {                      /* the count-in: a click on every beat, the first one louder */
            uint32_t done = sc->spb - vt_seq_count;
            if ((done & 3u) == 0u) vt_drum_hit(DR_RIM, done ? 80u : 127u);
            vt_seq_count--;
            vt_seq_acc += (int32_t)vt_seq_steplen;
            continue;
        }
        if (vt_rec_state == 1u && st % sc->spb == 0u) {   /* a THEME: it starts on this bar line */
            uint32_t i;
            for (i = 0; i < VT_THEME_N; i++) { vt_rec_note[i] = 0; vt_rec_len[i] = 0; }
            vt_rec_from = st; vt_rec_open = 255u; vt_rec_spb = sc->spb; vt_rec_state = 2;
        } else if (vt_rec_state == 2u && st >= vt_rec_from + 2u * vt_rec_spb) {
            vt_rec_close(2u * vt_rec_spb);
            vt_rec_state = 3;
        }
        if (st >= sc->nsteps) {
            vt_seq_playing = 0;
            vt_seq_ended = 1;
            return;
        }
        vt_seq_step_play(sc, st);
        vt_seq_step = (uint16_t)(st + 1u);
        swing = ((vt_seq_steplen >> 8) * VT_STYLES[sc->style].swing) / 100u;
        vt_seq_acc += (int32_t)vt_seq_steplen + ((st & 1u) ? -(int32_t)(swing << 8) : (int32_t)(swing << 8));
    }
}

/* the live keys, once a block */
static void vt_live_block(void)
{
    if (vt_all_off_req) { vt_all_off_req = 0; vt_held_n = 0; if (vt_ld.src == 0u) vt_lead_release(); }
    if (vt_hold_off_req) {                       /* HOLD let go: a held note of yours ends (unless a key is down) */
        vt_hold_off_req = 0;
        if (!vt_held_n && vt_ld.src == 0u) { vt_lead_release(); if (vt_tune_q) vt_lead_tune(vt_tune_q); }
    }
    while (vt_evq_r != vt_evq_w) {
        vt_ev_t e = vt_evq[vt_evq_r & 63u];
        vt_evq_r++;
        vt_lead_key(e.on, e.q);
        vt_rec_key(e.on, e.q);
    }
}
