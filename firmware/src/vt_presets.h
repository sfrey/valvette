/* SPDX-License-Identifier: GPL-3.0-only */
/* Valvette models and presets. A model is a kind of instrument (as the tube keyboards came in many variants);
 * each has four presets, so PRESETS steps through all 24 and SELECT jumps to a model's first. */
#pragma once
#include <stdint.h>

/* tabs, as bits */
#define T_MUTE 0x001u
#define T_FLUTE 0x002u
#define T_CLAR 0x004u
#define T_OBOE 0x008u
#define T_BSSN 0x010u
#define T_HORN 0x020u
#define T_TRUMP 0x040u
#define T_STRNG 0x080u
#define T_AH 0x100u
#define T_OO 0x200u
#define T_EE 0x400u
#define T_BRITE 0x800u

typedef struct {
    char name[14];
    uint8_t model;
    uint8_t wave, sub1, sub2, drift;             /* VOICE */
    uint8_t atk, perc, rel, glide;               /* TOUCH */
    uint8_t hand, rate, autovib, trem;           /* VIBRATO */
    uint8_t room, echo, tube, speaker;           /* CABINET */
    uint8_t bright, body, air, vowel;            /* TABS page */
    uint8_t knee, press;                         /* PLAY page */
    uint8_t rep_on, rep_rate, quarter, up1;      /* REPEAT; the quarter-tone keys; the 8VA coupler */
    uint16_t tabs;
    uint8_t up2, pad1;                           /* the 15MA coupler */
    uint8_t tabcut[12];                          /* each tab pulled all the way (0), half (64), ... */
} vt_patch_t;

enum { MD_SALON, MD_CABARET, MD_ORCHESTRA, MD_PIANOTOP, MD_QUARTER, MD_SPACE, MD_COUNT };
static const char *const VT_MODEL_NAMES[MD_COUNT] = {"SALON", "CABARET", "ORCHESTRA", "PIANO TOP", "QUARTER", "SPACE AGE"};
static const char *const VT_MODEL_ABBR[MD_COUNT] = {"SALON", "CABAR", "ORCH", "PIANO", "QUART", "SPACE"};

#define VT_NPRESETS 24u
static const vt_patch_t VT_PRESETS[VT_NPRESETS] = {
    /* name          model         wav s1 s2 dr   atk prc rel gl   hnd rt auto trm  room ech tub spk  brt bod air vow  kne prs  rep rr qt 8va tabs, 15ma */
    {"FLUTE",        MD_SALON,      0, 0, 0, 40,  30, 0, 40, 0,    60, 50, 0, 0,    40, 0, 20, 90,   90, 20, 24, 0,   110, 50,  0, 2, 0, 0, T_FLUTE},
    {"CLARINET",     MD_SALON,      1, 0, 0, 30,  18, 0, 34, 0,    40, 50, 0, 0,    40, 0, 30, 90,   96, 30, 8, 0,    110, 40,  0, 2, 0, 0, T_CLAR},
    {"SOFT HORN",    MD_SALON,      2, 30, 0, 30, 40, 0, 46, 0,    50, 46, 0, 0,    50, 0, 30, 90,   80, 40, 0, 0,    110, 60,  0, 2, 0, 0, T_HORN | T_MUTE},
    {"HUM",          MD_SALON,      0, 50, 0, 40, 50, 0, 50, 0,    50, 44, 0, 0,    50, 0, 20, 90,   70, 30, 10, 40,  110, 60,  0, 2, 0, 0, T_OO | T_MUTE},
    {"OBOE",         MD_CABARET,    4, 0, 0, 30,  16, 0, 34, 0,    70, 56, 30, 0,   60, 0, 50, 100,  110, 10, 6, 0,   110, 50,  0, 2, 0, 0, T_OBOE},
    {"MUSETTE",      MD_CABARET,    2, 0, 0, 30,  14, 0, 32, 0,    20, 70, 50, 30,  60, 0, 50, 100,  110, 20, 0, 0,   110, 30,  0, 2, 0, 40, T_OBOE | T_STRNG},
    {"TORCH VOICE",  MD_CABARET,    3, 20, 0, 40, 34, 0, 50, 0,    80, 50, 20, 0,   70, 20, 40, 100, 100, 30, 10, 60, 110, 80,  0, 2, 0, 0, T_AH},
    {"SAX",          MD_CABARET,    4, 20, 0, 30, 14, 0, 30, 0,    60, 54, 20, 0,   60, 10, 70, 100, 110, 50, 16, 20, 110, 60,  0, 2, 0, 0, T_AH | T_TRUMP},
    {"STRINGS",      MD_ORCHESTRA,  5, 0, 0, 40,  60, 0, 60, 0,    70, 56, 20, 0,   70, 0, 30, 60,   100, 20, 10, 0,  110, 50,  0, 2, 0, 0, T_STRNG},
    {"FRENCH HORN",  MD_ORCHESTRA,  1, 20, 0, 30, 40, 0, 50, 0,    40, 46, 0, 0,    70, 0, 30, 60,   80, 60, 0, 0,    110, 60,  0, 2, 0, 0, T_HORN | T_MUTE},
    {"BASSOON",      MD_ORCHESTRA,  2, 30, 0, 30, 20, 0, 36, 0,    40, 46, 0, 0,    60, 0, 40, 60,   100, 40, 6, 0,   110, 40,  0, 2, 0, 0, T_BSSN},
    {"TRUMPET",      MD_ORCHESTRA,  6, 0, 0, 30,  12, 0, 30, 0,    50, 56, 10, 0,   70, 0, 60, 60,   110, 20, 0, 0,   110, 70,  0, 2, 0, 0, T_TRUMP | T_HORN},
    {"BANJO",        MD_PIANOTOP,   7, 0, 0, 20,  0, 104, 30, 0,   0, 50, 0, 0,     40, 0, 30, 100,  110, 20, 0, 0,   110, 0,   0, 2, 0, 0, T_BRITE},
    {"MANDOLIN",     MD_PIANOTOP,   4, 0, 0, 20,  0, 84, 30, 0,    20, 56, 0, 0,    50, 0, 30, 100,  110, 10, 0, 0,   110, 0,   1, 2, 0, 0, T_STRNG},
    {"HARPSICHORD",  MD_PIANOTOP,   6, 0, 0, 10,  0, 92, 36, 0,    0, 50, 0, 0,     50, 0, 20, 100,  100, 10, 0, 0,   110, 0,   0, 2, 0, 50, T_BRITE | T_OBOE, 30},
    {"STEEL GUITAR", MD_PIANOTOP,   1, 0, 0, 30,  4, 40, 50, 60,   90, 40, 0, 0,    60, 30, 40, 100, 100, 30, 0, 20,  110, 20,  0, 2, 0, 0, T_AH},
    {"BAGPIPE",      MD_QUARTER,    4, 0, 0, 20,  10, 0, 30, 0,    10, 60, 0, 0,    60, 0, 40, 100,  100, 30, 6, 0,   110, 20,  0, 2, 1, 0, T_OBOE | T_BRITE, 0, 0, {[11] = 64}},   /* no SUB 2: BRIGHT kept only its clicks, a buzz two octaves down */
    {"DRONE REED",   MD_QUARTER,    2, 70, 0, 30, 20, 0, 40, 0,    40, 50, 0, 0,    60, 0, 40, 100,  100, 20, 0, 0,   110, 40,  0, 2, 1, 0, T_EE},
    {"BENT VOICE",   MD_QUARTER,    3, 20, 0, 40, 30, 0, 50, 50,   60, 50, 0, 0,    70, 20, 40, 100, 100, 30, 10, 50, 110, 60,  0, 2, 1, 0, T_AH | T_OO},
    {"WOBBLE BELL",  MD_QUARTER,    0, 0, 0, 40,  0, 60, 50, 0,    30, 60, 60, 0,   70, 30, 20, 100, 110, 10, 0, 0,   110, 0,   0, 2, 1, 0, T_FLUTE},
    {"ETHER",        MD_SPACE,      0, 0, 0, 50,  40, 0, 60, 80,   70, 54, 30, 0,   80, 60, 20, 60,  90, 20, 10, 0,   110, 50,  0, 2, 0, 0, T_FLUTE | T_MUTE},
    {"SAUCER",       MD_SPACE,      1, 20, 0, 30, 30, 0, 60, 50,   20, 70, 64, 0,   80, 60, 30, 60,  90, 30, 10, 0,   110, 40,  0, 2, 0, 0, T_OO},
    {"BUBBLE",       MD_SPACE,      1, 30, 0, 40, 0, 60, 50, 0,    30, 60, 20, 0,   80, 80, 30, 60,  100, 20, 0, 80,  110, 30,  0, 2, 0, 0, T_OO},
    {"MOON CHOIR",   MD_SPACE,      3, 40, 0, 50, 80, 0, 70, 0,    60, 44, 20, 0,   110, 40, 20, 60, 90, 30, 16, 40,  110, 70,  0, 2, 0, 30, T_AH | T_OO, 20},
};
