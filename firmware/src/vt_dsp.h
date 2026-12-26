/* SPDX-License-Identifier: GPL-3.0-only */
/* Valvette sound engine: the tube lead, the bandstand's voices and drums, the cabinet and the master.
 * Integers only (Q15 levels, 32-bit phases), rendered in blocks of 16 frames inside app_audio().
 *
 *   lead     one voice, as on the 1950s tube keyboards: a pulse oscillator with a rounded, slightly drifting edge
 *            (WAVE), two divide-down sub-octaves, a stack of up to six fixed filter TABS, then the player's hands:
 *            PRESS (a held key swells), KNEE (the volume lever), WOBBLE (a sprung key rocked sideways: a damped
 *            spring the ALGORITHM encoder flicks), HAND (a wrist vibrato that starts late and wanders), PERC (the
 *            percussion wire), GLIDE; then the cabinet: TUBE, SPEAKER, ROOM (a spring-ish reverb), ECHO (tape)
 *   band     ten small FM voices (piano, vibes, organ, musette reeds, strings, upright bass, a space bell)
 *   drums    synthesized: kick, brushes, rim, hat, bongos, cowbell, guiro, tambourine, shaker, a birdcall
 *   master   a gentle high shelf, a limiter, a soft clip (as in 6snowflake7, the same rules: it never clips)
 */
#pragma once
#include <stdint.h>
#include "vt_tables.h"

#ifndef VT_POOL
#define VT_POOL
#endif

#define VT_BLK 16u                               /* frames per control block */
#define VT_NB 10u                                /* band voices */
#define VT_ND 8u                                 /* drum voices */
#define VT_MAXTABS 6u                            /* tabs sounding at once */

static inline int32_t vt_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int32_t vt_sin(uint32_t ph) { return VT_SINE[ph >> 22]; }
static inline int32_t vt_sini(uint32_t ph)
{
    uint32_t i = ph >> 22;
    int32_t a = VT_SINE[i], b = VT_SINE[(i + 1u) & 1023u];
    return a + (((b - a) * (int32_t)((ph >> 12) & 1023u)) >> 10);
}
static inline int32_t vt_iabs(int32_t v) { return v < 0 ? -v : v; }

static uint32_t vt_rng_audio = 0x9E3779B9u;      /* the audio thread's noise */
static inline uint32_t vt_rand_a(void)
{
    uint32_t x = vt_rng_audio;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    vt_rng_audio = x;
    return x;
}
static inline int32_t vt_noise(void) { return (int32_t)(vt_rand_a() >> 16) - 32768; }

/* ------------------------------------------------------------------------------------------------ parameters */

/* everything the main loop sets and the audio reads (one writer: the main loop) */
typedef struct {
    uint8_t wave, sub1, sub2, drift;            /* VOICE */
    uint8_t atk, perc, rel, glide;              /* TOUCH */
    uint8_t hand, rate, autovib, trem;          /* VIBRATO */
    uint8_t room, echo, tube, speaker;          /* CABINET */
    uint8_t bright, body, air, vowel;           /* TABS page */
    uint8_t knee, press;                        /* PLAY page */
    uint8_t lvl_lead, lvl_bass, lvl_chords, lvl_drums;
    uint8_t volume;                             /* the master level, 0..127 (127: as made) */
    uint8_t rep_on, rep_rate;                   /* REPEAT (the mandolin) */
    uint8_t quarter;                            /* the quarter-tone model: the keys play quarter steps */
    uint8_t feel;                               /* WOBBLE feel: the spring's rate and give */
    uint8_t live_press;                         /* 0..127 from the studio or aftertouch; 255: none (the swell plays) */
    uint8_t swell, shake, fall, scoop, echoes, hush;   /* the six moves */
    uint16_t tabs;                              /* the tabs that are on (bit per tab) */
    uint8_t up1, up2;                           /* OCTAVES: the couplers, an octave and two octaves above */
    uint8_t strike;                             /* the STRIKE move: every note struck on the wire while held */
    uint8_t tabcut[12];                         /* how far each tab is pulled: 0 all the way, 64 half, 127 hardly */
} vt_params_t;
static volatile vt_params_t vt_p;
static volatile int32_t vt_wobble_hold;        /* main: the sideways hold of the key (studio drag, pitch bend), 1/64 st */
static volatile int32_t vt_wobble_kick;        /* main: encoder clicks owed to the spring (+ right, - left) */

/* ------------------------------------------------------------------------------------------------ the lead */

typedef struct { const char *name, *abbr; uint16_t duty; uint16_t round; uint16_t level; } vt_wave_t;
#define VT_NWAVES 8u
static const vt_wave_t VT_WAVES[VT_NWAVES] = {
    /* duty Q16, rounding (one-pole a, Q15; 32767 = sharp), level Q12 */
    {"ROUND", "ROUND", 32768, 7000, 4096},       /* a soft square through a warm tube: flute-like */
    {"HOLLOW", "HOLLW", 32768, 16000, 3500},     /* odd harmonics: clarinet-like */
    {"REED", "REED", 21845, 18000, 3800},        /* a third: reedy */
    {"VOCAL", "VOCAL", 16384, 15000, 3900},      /* a quarter, the width breathing with the vibrato */
    {"NASAL", "NASAL", 13107, 22000, 4300},      /* a fifth: the famous nasal tone */
    {"THIN", "THIN", 7864, 24000, 5300},         /* an eighth: thin and bright */
    {"BUZZ", "BUZZ", 3932, 19000, 7400},         /* a narrow pulse: buzzy */
    {"SHARP", "SHARP", 3932, 32767, 6200},       /* the same, unrounded: cutting */
};

enum { LS_OFF, LS_ATK, LS_HOLD, LS_REL, LS_KILL };   /* KILL: a quick fade, then the next note (no step) */
typedef struct {
    uint32_t ph, ph1, ph2;                       /* the main and sub-octave phases */
    int32_t pitch, target;                       /* 1/1024 semitone (MIDI note x 1024) */
    int32_t env, press_env;                      /* Q15 */
    int32_t press_y, press_y2;                   /* the press's low-pass */
    int32_t os_x[3], os_yo[3], os_ye;            /* the tube at twice the rate: input history, odd and even outputs */
    int32_t bloom;                               /* a fresh note starts over its held level, then settles (Q12 extra) */
    uint8_t stage, gated, src;                   /* src: who plays it (0 the keys, 1 the tune) */
    uint32_t age;                                /* blocks since the note began */
    int32_t round_y, bright_y, body_y;
    int32_t svf[VT_MAXTABS][4];                  /* per active tab: lp, bp (and the second filter's) */
    int32_t vw_lp, vw_bp;                        /* VOWEL */
    int32_t agc_pre, agc_post, agc_gain;         /* the tabs' level matching */
    int32_t sp_hp_lp, sp_lp, sp_bp, sp_pk_lp, sp_pk_bp;   /* the speaker */
    int32_t wob_x, wob_v;                        /* the sprung key: displacement (1/64 st << 16), velocity */
    uint32_t vib_ph, auto_ph;
    int32_t vib_rate_wander, drift;              /* drift: 1/1024 st */
    int32_t fall;                                /* the FALL move: 1/1024 st below */
    uint32_t rep_acc;
    int32_t scoop;                               /* the SCOOP move: 1/1024 st below, gliding up */
} vt_lead_t;
static vt_lead_t vt_ld;

/* the held keys: last note priority (pitches in quarter tones, MIDI note x 2) */
static uint8_t vt_held_q[8], vt_held_n;
static uint32_t vt_tune_q;                       /* the tune's note now (quarter tones; 0 none) */
static volatile uint32_t vt_lead_q_now;          /* what the lead plays (quarter tones), for the key lights */
static uint32_t vt_rep_steplen = 5000u;          /* samples per sixteenth (the sequencer sets it) */
static volatile uint8_t vt_hold;                 /* HOLD: a key let go keeps sounding until the next (or HOLD off) */
static volatile int32_t vt_ribbon = -1;
static volatile int32_t vt_tune_c;              /* TUNE: cents, -50..50 (main sets it) */
static volatile uint32_t vt_tune_mul = 65536u;   /* the same, as a Q16 frequency factor (for the band) */          /* the studio's ribbon: the pitch (1/1024 semitone), -1 when untouched */

static void vt_lead_trigger(uint32_t q, uint32_t legato)
{
    vt_lead_t *v = &vt_ld;
    int32_t p = (int32_t)q * 512;
    v->target = p;
    vt_lead_q_now = q;
    if (!legato || v->stage == LS_OFF || v->stage == LS_REL || vt_p.perc > 0u || vt_p.strike || vt_p.rep_on) {
        if (v->stage == LS_OFF || vt_p.glide == 0u) v->pitch = p;
        if (v->stage == LS_OFF) {
            uint32_t j;
            v->ph = v->ph1 = v->ph2 = 0; v->env = 0;
            for (j = 0; j < 3u; j++) v->os_x[j] = v->os_yo[j] = 0;
            v->os_ye = 0;
        }
        v->stage = LS_ATK;
        v->age = 0;
        v->bloom = vt_p.strike || vt_p.perc > 0u ? 4096 : 1100;   /* struck: ~+6 dB at the start; played: ~+2 dB */
        v->press_env = 32767 - (int32_t)vt_p.press * 180;
        v->rep_acc = 0;
        if (vt_p.scoop) v->scoop = 1100;           /* a quarter step and a bit below, sliding up */
    } else if (vt_p.glide == 0u) v->pitch = p;
    v->gated = 1;
}
static void vt_lead_release(void)
{
    vt_ld.gated = 0;
    if (vt_ld.stage != LS_OFF) vt_ld.stage = LS_REL;
}
/* the keys and the tune share the one voice: a held key wins */
static void vt_lead_key(uint32_t on, uint32_t q)
{
    uint32_t i, j;
    for (i = 0; i < vt_held_n; i++)
        if (vt_held_q[i] == q) { for (j = i; j + 1u < vt_held_n; j++) vt_held_q[j] = vt_held_q[j + 1u]; vt_held_n--; break; }
    if (on) {
        uint32_t legato = vt_held_n > 0u;
        if (vt_held_n < 8u) vt_held_q[vt_held_n++] = (uint8_t)q;
        vt_ld.src = 0;
        vt_lead_trigger(q, legato);
    } else if (vt_held_n) {
        vt_lead_trigger(vt_held_q[vt_held_n - 1u], 1);   /* back to the one still held */
    } else if (vt_ld.src == 0u && !vt_hold) {
        vt_lead_release();
    }
}
static void vt_lead_tune(uint32_t q)             /* the tune: q = 0 lets go */
{
    vt_tune_q = q;
    if (vt_held_n) return;                       /* (your hands are on it) */
    if (vt_hold && vt_ld.src == 0u && vt_ld.gated) return;   /* (a held note of yours stays) */
    if (q) { vt_ld.src = 1; vt_lead_trigger(q, vt_ld.gated && vt_ld.src == 1u && vt_p.glide > 0u); }
    else if (vt_ld.src == 1u) vt_lead_release();
}

/* the live keys, from the main loop through a ring */
typedef struct { uint8_t on, q; } vt_ev_t;
static vt_ev_t vt_evq[64];
static volatile uint32_t vt_evq_w, vt_evq_r;
static void vt_live_note(uint32_t on, uint32_t q)
{
    uint32_t w = vt_evq_w;
    if (w - vt_evq_r >= 64u) return;
    vt_evq[w & 63u].on = (uint8_t)on;
    vt_evq[w & 63u].q = (uint8_t)q;
    __asm__ volatile("" ::: "memory");
    vt_evq_w = w + 1u;
}
static volatile uint8_t vt_all_off_req, vt_hold_off_req;

static inline int32_t vt_svf_step(int32_t *lp, int32_t *bp, int32_t x, int32_t f, int32_t q)
{   /* (shifted so that no product leaves 32 bits: |bp| < 160000, f < 16384, q < 49152) */
    int32_t hp;
    *lp += (f * (*bp >> 1)) >> 14;
    *lp = vt_clamp(*lp, -300000, 300000);
    hp = vt_clamp(x - *lp - ((q * (*bp >> 2)) >> 13), -260000, 260000);
    *bp += (f * (hp >> 1)) >> 14;
    *bp = vt_clamp(*bp, -160000, 160000);
    return hp;
}

/* the tube's curve: y - y^3/3 and a touch of y^2 (even harmonics); louder is warmer */
static inline int32_t vt_tube_curve(int32_t x, int32_t drive, int32_t mk)
{
    int32_t y = vt_clamp((int32_t)(((int64_t)x * drive) >> 12), -32767, 32767), s = (y * y) >> 15;
    y = y - ((((s * y) >> 15) * 10923) >> 15) + ((s * (int32_t)vt_p.tube) >> 11);
    return (y * mk) >> 12;
}

/* one tab, in place: in -> out */
static inline int32_t vt_tab_run(const vt_tab_t *t, int32_t *s, int32_t x)
{
    int32_t hp;
    switch (t->mode) {
    case TM_LP: vt_svf_step(&s[0], &s[1], x, t->f1, t->q1); return s[0];
    case TM_HP: return vt_svf_step(&s[0], &s[1], x, t->f1, t->q1);
    case TM_PEAK: vt_svf_step(&s[0], &s[1], x, t->f1, t->q1); return x + ((s[1] * (int32_t)t->g1) >> 12);
    case TM_LPK: vt_svf_step(&s[0], &s[1], x, t->f1, t->q1); return s[0] + ((s[1] * (int32_t)t->g1) >> 12);
    case TM_HSH: hp = vt_svf_step(&s[0], &s[1], x, t->f1, t->q1); return x + ((hp * (int32_t)t->g1) >> 12);
    default:
        vt_svf_step(&s[0], &s[1], x, t->f1, t->q1);
        vt_svf_step(&s[2], &s[3], x, t->f2, t->q2);
        return ((s[1] * (int32_t)t->g1) >> 12) + ((s[3] * (int32_t)t->g2) >> 12) + (x >> 3);
    }
}

/* PolyBLEP: the step's correction near a jump, t and dt in Q16 of a cycle, rdt = 2^30 / dt; Q15 out */
static inline int32_t vt_blep(int32_t t, int32_t dt, int32_t rdt)
{
    if (t < dt) {
        int32_t x = (t * rdt) >> 14;             /* Q16, 0..1 */
        return (2 * x - ((x * (x >> 1)) >> 15) - 65536) >> 1;
    }
    if (t > 65536 - dt) {
        int32_t x = ((t - 65536) * rdt) >> 14;   /* Q16, -1..0 */
        return (((x * (x >> 1)) >> 15) + 2 * x + 65536) >> 1;
    }
    return 0;
}

static int32_t vt_lead_l[VT_BLK];                /* the lead's block, mono, before the room */
static uint32_t vt_peak_lead;                    /* the tube's glow */

static uint32_t vt_pitch_inc(int32_t p)          /* 1/1024 semitone -> phase step */
{
    int32_t n, f;
    if (p < 0) p = 0;
    if (p > 120 * 1024) p = 120 * 1024;
    n = p >> 10;
    f = (p >> 4) & 63;
    return (uint32_t)(((uint64_t)VT_NOTE_INC[n] * VT_FINE_Q16[f]) >> 16);
}

/* the lead, one block: control first, then 16 frames */
static void vt_lead_render(void)
{
    vt_lead_t *v = &vt_ld;
    const vt_wave_t *w = &VT_WAVES[vt_p.wave % VT_NWAVES];
    const vt_tab_t *tabs[VT_MAXTABS];
    int32_t tamt[VT_MAXTABS], u1, u2, dtu1, rdtu1 = 0, dtu2, rdtu2 = 0;
    uint32_t ntab = 0, i, k, inc, tabmask = vt_p.tabs;
    int32_t pitch, dt, rdt, dt1, rdt1, dt2, rdt2, duty, lvl, lvl0, dlvl, gain0, dgain;
    int32_t pre = 0, post = 0, s1 = vt_p.sub1 * 190, s2 = vt_p.sub2 * 150;
    int32_t press_a, round_a = w->round, bright_a, body_g, air, vw_m, vw_f, drive, mk;
    if (v->stage == LS_OFF) {
        for (i = 0; i < VT_BLK; i++) vt_lead_l[i] = 0;
        v->wob_x = v->wob_v = 0;
        return;
    }
    for (k = 0; k < VT_NTABS && ntab < VT_MAXTABS; k++)
        if (tabmask >> k & 1u) { tamt[ntab] = 128 - (int32_t)(vt_p.tabcut[k] & 127u); tabs[ntab++] = &VT_TABS[k]; }
    if (tabmask >> 2 & 1u) round_a = 26000;     /* CLARINET: the edge stays square */
    v->age++;

    /* the envelope */
    lvl0 = v->env;
    if (v->stage == LS_ATK) {
        uint32_t idx = vt_p.strike ? 5u : 5u + (uint32_t)vt_p.atk * 41u / 127u;   /* (struck: at once) */
        int32_t step = (int32_t)(32767u / VT_TAU_BLOCKS[idx]) + 1;
        v->env += step;
        if (v->env >= 32767) { v->env = 32767; v->stage = LS_HOLD; }
    } else if (v->stage == LS_HOLD) {
        if (vt_p.perc || vt_p.strike) {          /* the percussion wire: it dies away while held (STRIKE: at least so much) */
            uint32_t pc = vt_p.strike && vt_p.perc < 90u ? 90u : vt_p.perc;
            uint32_t idx = 50u - pc * 34u / 127u;
            v->env = (int32_t)(((int64_t)v->env * VT_DECAY_Q16[idx]) >> 16);
            if (v->env < 8) { v->env = 0; v->stage = LS_OFF; }
        }
        if (vt_p.rep_on && v->gated) {          /* the mandolin: the held note strums again and again */
            static const uint8_t DIV[4] = {4, 2, 1, 1};   /* 1/4, 1/8, 1/16, 1/16 triplet-ish */
            uint32_t per = vt_rep_steplen * DIV[vt_p.rep_rate & 3u];
            if ((vt_p.rep_rate & 3u) == 3u) per = per * 2u / 3u;
            v->rep_acc += VT_BLK;
            if (v->rep_acc >= per) { v->rep_acc -= per; v->env >>= 2; v->stage = LS_ATK; v->bloom = 2400; }
        }
    } else if (v->stage == LS_REL) {
        uint32_t idx = 8u + (uint32_t)vt_p.rel * 44u / 127u;
        v->env = (int32_t)(((int64_t)v->env * VT_DECAY_Q16[idx]) >> 16);
        if (v->env < 8) { v->env = 0; v->stage = LS_OFF; }
    }
    /* PRESS: the key swells (or the studio's finger, or aftertouch, holds it) */
    if (vt_p.live_press <= 127u) {
        int32_t want = 5000 + (int32_t)vt_p.live_press * 275;   /* (past 32767: pressed past full, brighter still) */
        v->press_env += (want - v->press_env) >> 6;
    } else {
        v->press_env += ((32767 - v->press_env) * 17) >> 15;
        v->press_env += v->press_env < 32767;
    }
    if (vt_p.swell) v->press_env += (32767 - v->press_env) >> 7;

    /* the pitch: glide, the sprung key, the hand, the machine vibrato, drift, the moves */
    if (vt_ribbon >= 0) {                        /* the ribbon: the finger's pitch, smoothed a little (no zipper) */
        v->target = vt_ribbon;
        v->pitch += (v->target - v->pitch) / 4;
    } else if (vt_p.glide && v->pitch != v->target) {
        int32_t d = v->target - v->pitch, sp = 4 + (int32_t)vt_p.glide * 6;
        int32_t st = d / sp;
        if (!st) st = d > 0 ? 1 : -1;
        v->pitch += st;
    } else v->pitch = v->target;
    {   /* WOBBLE: a damped spring, flicked by the encoder, held by a finger */
        int32_t feel = vt_p.feel, kq = 8 + feel / 8, cq = 120 + (127 - feel) * 2;   /* ~4.5 .. 7 Hz */
        int32_t kick = vt_wobble_kick;
        if (kick) { vt_wobble_kick = 0; v->wob_v += kick * 15000; }
        v->wob_v -= (int32_t)(((int64_t)(v->wob_x - (vt_wobble_hold << 16)) * kq) >> 16) + (int32_t)(((int64_t)v->wob_v * cq) >> 16);
        v->wob_x += v->wob_v;
        v->wob_x = vt_clamp(v->wob_x, -(128 << 16), 128 << 16);
    }
    pitch = v->pitch + (v->wob_x >> 12);         /* (1/64 st << 16) -> 1/1024 st */
    {
        int32_t hand = vt_p.hand, rate = vt_p.rate, depth = 0;
        uint32_t vinc;
        if (vt_p.shake) { hand = 127; rate = 127; }
        /* the hand: starts after a quarter of a second, fades in, and its rate wanders a little */
        v->vib_rate_wander += ((int32_t)(vt_rand_a() >> 22) - 512) >> 2;
        v->vib_rate_wander -= v->vib_rate_wander >> 9;
        vinc = (uint32_t)(3500 + rate * 31 + (v->vib_rate_wander >> 4)) * 1558u;   /* ~3.5 .. 7.5 Hz (per block) */
        v->vib_ph += vinc;
        if (v->age > 690u) depth = hand * 470;   /* up to ~45 cents */
        if (v->age < 1790u && v->age > 690u) depth = depth * (int32_t)(v->age - 690u) / 1100;
        if (vt_p.shake) depth = 127 * 520;
        pitch += (vt_sin(v->vib_ph) * depth) >> 22;
        /* the machine's own vibrato (later models): steady, from the first moment */
        v->auto_ph += (uint32_t)(3900 + rate * 31) * 1558u;
        pitch += (vt_sin(v->auto_ph) * (int32_t)vt_p.autovib * 300) >> 22;
    }
    {   /* drift: a tube never sits still (a few cents, slowly) */
        v->drift += ((int32_t)(vt_rand_a() >> 24) - 128) >> 3;
        v->drift -= v->drift >> 10;
        pitch += (v->drift * (int32_t)vt_p.drift) >> 9;
    }
    if (vt_p.fall) { v->fall += 10 + (v->fall >> 6); if (v->fall > 12 * 1024) v->fall = 12 * 1024; }
    else v->fall -= v->fall >> 4;
    pitch -= v->fall;
    if (v->scoop) { pitch -= v->scoop; v->scoop -= 3 + (v->scoop >> 7); if (v->scoop < 0) v->scoop = 0; }
    pitch += vt_tune_c * 1024 / 100;             /* TUNE */
    inc = vt_pitch_inc(pitch);
    dt = (int32_t)(inc >> 16); if (dt < 1) dt = 1;
    rdt = (int32_t)(0x40000000u / (uint32_t)dt);
    dt1 = dt >> 1; if (dt1 < 1) dt1 = 1; rdt1 = (int32_t)(0x40000000u / (uint32_t)dt1);
    dt2 = dt >> 2; if (dt2 < 1) dt2 = 1; rdt2 = (int32_t)(0x40000000u / (uint32_t)dt2);
    /* the octave couplers: squares locked to the note's own phase, an octave and two above (not past ~5 kHz) */
    u1 = vt_p.up1 * 64; u2 = vt_p.up2 * 48;
    dtu1 = dt * 2; dtu2 = dt * 4;
    if (dtu1 >= 16384) u1 = 0; else if (u1) rdtu1 = (int32_t)(0x40000000u / (uint32_t)dtu1);
    if (dtu2 >= 16384) u2 = 0; else if (u2) rdtu2 = (int32_t)(0x40000000u / (uint32_t)dtu2);
    duty = w->duty;
    if (vt_p.wave % VT_NWAVES == 3u) duty += vt_sin(v->vib_ph) >> 4;   /* VOCAL: the width breathes */
    if (tabmask >> 2 & 1u) duty += (32768 - duty) * 3 / 4;   /* CLARINET */

    /* the level: envelope x press x knee x tremolo x the layer */
    {
        int32_t knee = vt_p.knee, trem = 32767, g;
        if (vt_p.swell) knee = 127;
        if (vt_p.trem) trem = 32767 - (((vt_sin(v->vib_ph + 0x40000000u) + 32767) * (int32_t)vt_p.trem) >> 8);
        g = (int32_t)(((int64_t)v->env * v->press_env) >> 15);
        g = (int32_t)(((int64_t)g * (knee * knee * 2 + 30)) >> 15);
        g = (int32_t)(((int64_t)g * trem) >> 15);
        g = (int32_t)(((int64_t)g * (4096 + v->bloom)) >> 12);   /* the bloom: settles fast when struck, slowly when played */
        v->bloom -= (vt_p.strike || vt_p.perc > 0u) ? (v->bloom >> 5) + 1 : (v->bloom >> 7) + 1;
        if (v->bloom < 0) v->bloom = 0;
        g = (int32_t)(((int64_t)g * ((int32_t)vt_p.lvl_lead * vt_p.lvl_lead * 2)) >> 15);
        lvl = g;
        (void)lvl0;
    }
    {
        static int32_t lvl_prev;
        dlvl = (lvl - lvl_prev) / (int32_t)VT_BLK;
        lvl0 = lvl_prev;
        lvl_prev = lvl;
    }
    bright_a = 2600 + (int32_t)vt_p.bright * 237;
    {   /* pressed lightly, the tone closes: the wave's edge rounds off (full press: the preset as made) */
        int32_t soft = 32767 - vt_clamp(v->press_env, 0, 32767);
        round_a -= (int32_t)(((int64_t)soft * (round_a - (round_a >> 2))) >> 15);
    }
    {   /* and a soft hand closes the tone: two low-poles that open all the way at full press (~0.8 .. 3 .. 6 kHz .. open);
         * pressed past full (the studio's key slid to the top, aftertouch all the way), the edge and BRIGHT open further */
        int32_t pe = vt_clamp(v->press_env, 0, 32767), over = vt_clamp(v->press_env - 32767, 0, 7233);
        press_a = 2000 + (int32_t)((((pe * pe) >> 15) * 30767) >> 15);
        round_a += (over * (32767 - round_a)) / 7233;
        bright_a += (over * (32767 - bright_a)) / 7233;
    }
    body_g = (int32_t)vt_p.body * 48;
    air = (int32_t)vt_p.air * 5;                /* (a breath under the tone; at 18 every note of a fast tune came with a puff) */
    vw_m = (int32_t)vt_p.vowel * 258;
    vw_f = VT_SVF_F[vt_clamp(18 + (v->press_env * 24 >> 15) + ((int32_t)vt_p.knee >> 4), 0, 63)];
    drive = 4096 + (int32_t)vt_p.tube * 96 + ((v->press_env * (int32_t)vt_p.tube) >> 12);
    mk = ((int32_t)(0x1000000u / (uint32_t)drive) + 4096) >> 1;   /* the makeup: half way back */
    gain0 = v->agc_gain ? v->agc_gain : (4096 << 8);   /* Q20: 1.0 = 4096 << 8 */
    {   /* the tabs' level matching: what goes in, against what comes out (slow; held while silent) */
        int32_t want = 4096;
        if (ntab && v->agc_post > 64) {
            want = (int32_t)(((uint32_t)v->agc_pre << 6) / ((uint32_t)v->agc_post >> 6 ? (uint32_t)v->agc_post >> 6 : 1u));
            want = vt_clamp(want, 300, (tabmask & 0x800u) ? 10000 : 12000);
        }
        dgain = ((want << 8) - gain0) / 64 / (int32_t)VT_BLK;
    }
    for (i = 0; i < VT_BLK; i++) {
        int32_t t, x, y, s;
        v->ph += inc; v->ph1 += inc >> 1; v->ph2 += inc >> 2;
        t = (int32_t)(v->ph >> 16);
        x = t < duty ? 32767 : -32767;
        x += vt_blep(t, dt, rdt);
        x -= vt_blep((t - duty) & 0xFFFF, dt, rdt);
        x -= ((2 * duty - 65536) * 32767) >> 16;              /* (no DC) */
        x = (x * (int32_t)w->level) >> 14;
        if (u1 | u2) {
            int32_t ta = (int32_t)((v->ph << 1) >> 16), tb = (int32_t)((v->ph << 2) >> 16), qa, qb;
            if (u1) {
                qa = (ta < 32768 ? 32767 : -32767) + vt_blep(ta, dtu1, rdtu1) - vt_blep((ta - 32768) & 0xFFFF, dtu1, rdtu1);
                x += (qa * u1) >> 15;
            }
            if (u2) {
                qb = (tb < 32768 ? 32767 : -32767) + vt_blep(tb, dtu2, rdtu2) - vt_blep((tb - 32768) & 0xFFFF, dtu2, rdtu2);
                x += (qb * u2) >> 15;
            }
        }
        v->round_y += (int32_t)(((int64_t)(x - v->round_y) * round_a) >> 15);
        x = v->round_y;
        if (s1 | s2) {
            int32_t t1 = (int32_t)(v->ph1 >> 16), t2 = (int32_t)(v->ph2 >> 16), q1, q2;
            q1 = (t1 < 32768 ? 32767 : -32767) + vt_blep(t1, dt1, rdt1) - vt_blep((t1 - 32768) & 0xFFFF, dt1, rdt1);
            q2 = (t2 < 32768 ? 32767 : -32767) + vt_blep(t2, dt2, rdt2) - vt_blep((t2 - 32768) & 0xFFFF, dt2, rdt2);
            x += (q1 * s1) >> 15;
            x += (q2 * s2) >> 15;
        }
        if (air) x += (vt_noise() * air) >> 12;
        pre += vt_iabs(x) >> 4;
        for (k = 0; k < ntab; k++) {             /* a tab pulled part way: part of its colour */
            int32_t y2 = vt_tab_run(tabs[k], v->svf[k], x);
            x = tamt[k] >= 128 ? y2 : x + (((y2 - x) * tamt[k]) >> 7);
        }
        post += vt_iabs(x) >> 4;
        gain0 += dgain;
        x = (int32_t)(((int64_t)x * gain0) >> 20);
        /* BRIGHT, BODY, VOWEL */
        v->bright_y += (int32_t)(((int64_t)(x - v->bright_y) * bright_a) >> 15);
        x = v->bright_y;
        v->body_y += ((x - v->body_y) * 1167) >> 15;
        x += (v->body_y * body_g) >> 12;
        if (vw_m) {
            vt_svf_step(&v->vw_lp, &v->vw_bp, x, vw_f, 13000);
            x += (int32_t)(((int64_t)((v->vw_bp * 2 + (v->vw_lp >> 1)) - x) * vw_m) >> 15);
        }
        /* the level, then the tube: louder is warmer */
        lvl0 += dlvl;
        x = (int32_t)(((int64_t)x * lvl0) >> 15);
        {   /* the tube runs at twice the rate, so its harmonics on high notes do not fold back as harsh tones:
             * the midpoint by a 4-point half-band [-1 9 9 -1]/16, the curve on both, back down by [-1 0 9 16 9 0 -1]/32 */
            int32_t a = v->os_x[0], b = v->os_x[1], c = v->os_x[2], m, ye, yo;
            m = (9 * (b + c) - a - x) >> 4;
            v->os_x[0] = b; v->os_x[1] = c; v->os_x[2] = x;
            ye = vt_tube_curve(b, drive, mk);
            yo = vt_tube_curve(m, drive, mk);
            y = (16 * v->os_ye + 9 * (v->os_yo[1] + v->os_yo[2]) - v->os_yo[0] - yo) >> 5;
            v->os_yo[0] = v->os_yo[1]; v->os_yo[1] = v->os_yo[2]; v->os_yo[2] = yo;
            v->os_ye = ye;
            (void)s;
        }
        /* the speaker: a small box (no deep bass, no fizz, a little bump in the middle) */
        if (vt_p.speaker) {
            int32_t b;
            v->sp_hp_lp += ((y - v->sp_hp_lp) * 650) >> 15;   /* ~140 Hz */
            b = y - v->sp_hp_lp;
            vt_svf_step(&v->sp_lp, &v->sp_bp, b, 21500, 30000);   /* ~5.2 kHz low-pass */
            b = v->sp_lp;
            vt_svf_step(&v->sp_pk_lp, &v->sp_pk_bp, b, 5100, 16000);   /* ~1.1 kHz, Q 2 */
            b += (v->sp_pk_bp * 3) >> 3;
            y += ((b - y) * (int32_t)vt_p.speaker) >> 7;
        }
        v->press_y += (int32_t)(((int64_t)(y - v->press_y) * press_a) >> 15);
        v->press_y2 += (int32_t)(((int64_t)(v->press_y - v->press_y2) * press_a) >> 15);
        y = v->press_y2;
        vt_lead_l[i] = y;
        if ((uint32_t)vt_iabs(y) > vt_peak_lead) vt_peak_lead = (uint32_t)vt_iabs(y);
    }
    v->agc_gain = gain0;
    if (v->env > 2000) {
        v->agc_pre += (pre - v->agc_pre) >> 3;
        v->agc_post += (post - v->agc_post) >> 3;
    }
}

/* ------------------------------------------------------------------------------------------------ the band */

enum { BV_PIANO, BV_VIBES, BV_ORGAN, BV_REEDS, BV_STRINGS, BV_BASS, BV_BELL, BV_COUNT };
typedef struct {
    const char *name;
    uint16_t ratio;                              /* modulator / carrier, Q8 */
    uint16_t index;                              /* the FM index at the start, Q8 (radians) */
    uint8_t idx_dec;                             /* the index's decay (VT_DECAY index; 63 holds) */
    uint8_t atk, dec, rel;                       /* attack (VT_TAU), decay while held and release (VT_DECAY) */
    uint8_t sus;                                 /* where the decay settles, 0..127 */
    uint8_t twin;                                /* a second carrier this many cents x 4 up (0: none) */
    uint16_t level;                              /* Q12 */
} vt_bsound_t;
static const vt_bsound_t VT_BSOUNDS[BV_COUNT] = {
    {"PIANO", 256, 450, 40, 2, 44, 30, 0, 0, 3000},
    {"VIBES", 896, 300, 32, 1, 48, 44, 0, 0, 2600},
    {"ORGAN", 512, 200, 63, 4, 63, 22, 127, 0, 1500},
    {"REEDS", 256, 620, 63, 10, 63, 26, 127, 40, 1500},
    {"STRINGS", 256, 300, 63, 34, 63, 38, 127, 24, 1300},
    {"BASS", 256, 240, 36, 2, 42, 24, 0, 0, 4600},
    {"BELL", 361, 520, 46, 3, 54, 48, 0, 0, 2200},
};
typedef struct {
    uint32_t pc, pm, pt, inc, minc, tinc;
    int32_t env, idx, gl, gr;
    uint32_t atk_step, left;                     /* left: blocks until the note lets go (0: held) */
    uint8_t stage, snd, note, pan, vel;
    uint8_t p_snd, p_note, p_pan, p_vel;          /* the note waiting for this voice to fade (LS_KILL) */
    uint32_t p_left;
} vt_bvoice_t;
static vt_bvoice_t vt_bv[VT_NB];
static volatile uint8_t vt_band_cap = VT_NB;    /* the voices the band may use now (fewer if the processor runs short) */
enum { BL_BASS, BL_CHORDS };

static void vt_band_start(vt_bvoice_t *v, uint32_t snd, uint32_t note, uint32_t vel, uint32_t len_blocks, uint32_t pan)
{
    const vt_bsound_t *s = &VT_BSOUNDS[snd % BV_COUNT];
    v->snd = (uint8_t)(snd % BV_COUNT);
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->pan = (uint8_t)(pan > 64u ? 64u : pan);
    v->inc = (uint32_t)(((uint64_t)VT_NOTE_INC[note] * vt_tune_mul) >> 16);   /* (TUNE) */
    v->minc = (uint32_t)(((uint64_t)v->inc * s->ratio) >> 8);
    v->tinc = s->twin ? (uint32_t)(((uint64_t)v->inc * (65536u + (uint32_t)s->twin * 9u)) >> 16) : 0u;   /* ~ +0.06 % per step */
    v->idx = (int32_t)s->index * 81;
    v->atk_step = 32767u / VT_TAU_BLOCKS[s->atk] + 1u;
    v->left = len_blocks;
    v->env = 0; v->pc = v->pm = v->pt = 0;
    if (v->stage == LS_OFF) v->gl = v->gr = 0;
    v->stage = LS_ATK;
}
static void vt_band_note(uint32_t snd, uint32_t note, uint32_t vel, uint32_t len_blocks, uint32_t pan)
{
    uint32_t i, best = 0, bs = 0xFFFFFFFFu;
    vt_bvoice_t *v;
    if (note < 12u || note > 115u) return;
    for (i = vt_band_cap; i < VT_NB; i++)        /* (voices above the cap let go) */
        if (vt_bv[i].stage == LS_ATK || vt_bv[i].stage == LS_HOLD) vt_bv[i].stage = LS_REL;
    for (i = 0; i < vt_band_cap && i < VT_NB; i++) {   /* the same note of the same sound: that voice again (no stacking) */
        uint32_t sc;
        v = &vt_bv[i];
        if (v->stage != LS_OFF && v->snd == snd && v->note == note) { best = i; break; }
        sc = v->stage == LS_OFF ? 0u : v->stage == LS_REL ? 0x10000000u + (uint32_t)v->env : 0x40000000u + (uint32_t)v->env;
        if (sc < bs) { bs = sc; best = i; }
    }
    v = &vt_bv[best];
    if (v->stage != LS_OFF && v->env > 64) {     /* it still sounds: fade it out for a millisecond, then start */
        v->p_snd = (uint8_t)snd; v->p_note = (uint8_t)note; v->p_vel = (uint8_t)vel;
        v->p_pan = (uint8_t)(pan > 64u ? 64u : pan); v->p_left = len_blocks;
        v->stage = LS_KILL;
        return;
    }
    vt_band_start(v, snd, note, vel, len_blocks, pan);
}
static void vt_band_all_off(void)
{
    uint32_t i;
    for (i = 0; i < VT_NB; i++) if (vt_bv[i].stage != LS_OFF) vt_bv[i].stage = LS_REL;
}

static int32_t vt_bus[2][VT_BLK];                /* dry: band + drums + the lead */
static int32_t vt_send[VT_BLK];                  /* to the room (mono) */
static int32_t vt_esend[VT_BLK];                 /* to the echo (mono) */

static void vt_band_render(void)
{
    uint32_t i, n;
    int32_t gb = (int32_t)vt_p.lvl_bass * vt_p.lvl_bass * 2, gc = (int32_t)vt_p.lvl_chords * vt_p.lvl_chords * 2;
    if (vt_p.hush) gc >>= 2;
    for (n = 0; n < VT_NB; n++) {
        vt_bvoice_t *v = &vt_bv[n];
        const vt_bsound_t *s = &VT_BSOUNDS[v->snd];
        int32_t e0 = v->env, de, g, gl, gr, k, dgl, dgr;
        if (v->stage == LS_OFF) continue;
        if (v->stage == LS_KILL && e0 <= 64) {       /* faded: the waiting note */
            vt_band_start(v, v->p_snd, v->p_note, v->p_vel, v->p_left, v->p_pan);
            s = &VT_BSOUNDS[v->snd];
            e0 = 0;
        }
        if (v->left && v->stage != LS_KILL) { if (--v->left == 0u) v->stage = LS_REL; }
        if (v->stage == LS_ATK) { v->env += (int32_t)v->atk_step; if (v->env >= 32767) { v->env = 32767; v->stage = LS_HOLD; } }
        else if (v->stage == LS_KILL) v->env >>= 2;
        else if (v->stage == LS_HOLD) {
            int32_t floor = (int32_t)s->sus * 258;
            if (v->env > floor) v->env = floor + (int32_t)(((int64_t)(v->env - floor) * VT_DECAY_Q16[s->dec]) >> 16);
            if (s->sus == 0u && v->env < 16) { v->env = 0; v->stage = LS_OFF; }
        } else {
            v->env = (int32_t)(((int64_t)v->env * VT_DECAY_Q16[s->rel]) >> 16);
            if (v->env < 16) { v->env = 0; v->stage = LS_OFF; }
        }
        if (s->idx_dec < 63u) v->idx = (int32_t)(((int64_t)v->idx * VT_DECAY_Q16[s->idx_dec]) >> 16);
        de = (v->env - e0) / (int32_t)VT_BLK;
        g = (int32_t)s->level * ((int32_t)v->vel + 20) >> 7;               /* Q12 */
        g = (int32_t)(((int64_t)g * (v->snd == BV_BASS ? gb : gc)) >> 15);
        gl = (g * VT_PAN[v->pan]) >> 15;
        gr = (g * VT_PAN[64u - v->pan]) >> 15;
        dgl = (gl - v->gl) / (int32_t)VT_BLK;
        dgr = (gr - v->gr) / (int32_t)VT_BLK;
        k = v->idx;
        for (i = 0; i < VT_BLK; i++) {
            int32_t m, x;
            v->pm += v->minc;
            v->pc += v->inc;
            m = vt_sini(v->pm);                  /* (interpolated: no faint whine above a bass note) */
            x = vt_sini(v->pc + (uint32_t)m * (uint32_t)(k >> 4) * 16u);
            if (v->tinc) { v->pt += v->tinc; x = (x + vt_sini(v->pt + (uint32_t)m * (uint32_t)(k >> 4) * 16u)) >> 1; }
            e0 += de;
            x = (x * (e0 >> 3)) >> 12;
            v->gl += dgl; v->gr += dgr;
            vt_bus[0][i] += (x * v->gl) >> 12;
            vt_bus[1][i] += (x * v->gr) >> 12;
            vt_send[i] += (x * (v->gl + v->gr)) >> 15;
        }
        v->gl = gl; v->gr = gr;
    }
}

/* ------------------------------------------------------------------------------------------------ drums */

enum { DR_KICK, DR_BRUSH, DR_RIM, DR_HAT, DR_BONGO_HI, DR_BONGO_LO, DR_COWBELL, DR_GUIRO, DR_TAMB, DR_SHAKER, DR_BIRD, DR_SWISH, DR_COUNT };
enum { DT_SINE, DT_NOISE, DT_METAL, DT_RATCHET, DT_CHIRP };
typedef struct {
    uint8_t type;
    uint16_t hz0, hz1;                           /* the pitch (sine) or the band (noise): start and end */
    uint8_t sweep;                               /* how fast the pitch goes from hz0 to hz1 (VT_DECAY index) */
    uint8_t atk;                                 /* blocks of attack (brushes swish in) */
    uint8_t dec;                                 /* the decay (VT_DECAY index) */
    uint8_t q;                                   /* the noise band's damping, Q8 */
    uint16_t level;                              /* Q12 */
    uint8_t pan;
} vt_drum_t;
static const vt_drum_t VT_DRUMS[DR_COUNT] = {
    {DT_SINE, 150, 48, 14, 1, 26, 0, 7600, 32},      /* a soft felt kick (a 0.7 ms swell: a felt beater, no click) */
    {DT_NOISE, 3400, 2400, 30, 3, 21, 200, 1700, 38},   /* the brush slap */
    {DT_METAL, 1700, 1700, 63, 0, 10, 140, 2100, 24},   /* rim / clave */
    {DT_NOISE, 7500, 7500, 63, 0, 13, 200, 1100, 44},   /* a light hat */
    {DT_SINE, 520, 440, 18, 1, 19, 0, 3300, 18},     /* bongo, high */
    {DT_SINE, 330, 270, 18, 1, 21, 0, 3800, 22},     /* bongo, low */
    {DT_METAL, 560, 840, 63, 0, 18, 160, 1800, 40},  /* cowbell (two tones) */
    {DT_RATCHET, 4200, 4200, 63, 2, 21, 240, 700, 46},   /* guiro: a scraped ratchet, well back (nearer, it chirped) */
    {DT_NOISE, 6800, 6800, 63, 0, 16, 210, 800, 14}, /* tambourine (a wide band: a narrow one whistles like a chirp) */
    {DT_NOISE, 5200, 5200, 63, 2, 12, 200, 1100, 50},  /* shaker */
    {DT_CHIRP, 2400, 4200, 14, 0, 22, 0, 700, 10},   /* a birdcall (exotica) */
    {DT_NOISE, 5600, 5600, 63, 6, 22, 250, 520, 36},   /* the brush's swish: light and airy (lower and longer, it puffed) */
};
typedef struct {
    uint32_t ph, ph2, inc, inc_end;
    int32_t env, lp, bp, f, f_end;
    uint32_t age;
    uint8_t which, stage;
    int32_t gain;
} vt_dvoice_t;
static vt_dvoice_t vt_dv[VT_ND];
static uint32_t vt_hz_inc(uint32_t hz) { return hz * 97392u; }   /* 2^32 / 44100 */
static int32_t vt_hz_svf(uint32_t hz) { uint32_t f = hz > 6000u ? 6000u : hz; return (int32_t)((f * 4669u) >> 10); }

static void vt_drum_hit(uint32_t which, uint32_t vel)
{
    const vt_drum_t *d;
    vt_dvoice_t *v;
    uint32_t i;
    if (which >= DR_COUNT) return;
    d = &VT_DRUMS[which];
    for (i = 0; i < VT_ND; i++) if (vt_dv[i].stage == 1u && vt_dv[i].which == which) vt_dv[i].stage = 2;   /* a drum chokes itself: a quick fade */
    for (i = 0; i < VT_ND; i++) if (!vt_dv[i].stage) break;
    if (i == VT_ND) {                            /* none free: take the quietest */
        uint32_t k;
        for (i = 0, k = 1; k < VT_ND; k++) if (vt_dv[k].env < vt_dv[i].env) i = k;
    }
    v = &vt_dv[i];
    v->ph = 0; v->ph2 = 0x40000000u;
    v->which = (uint8_t)which;
    v->stage = 1;
    v->age = 0;
    v->env = 0;                                  /* (at least one block of attack: no step) */
    v->inc = vt_hz_inc(d->hz0);
    v->inc_end = vt_hz_inc(d->hz1);
    v->f = vt_hz_svf(d->hz0);
    v->f_end = vt_hz_svf(d->hz1);
    v->gain = (int32_t)d->level * (int32_t)vel >> 7;
}

static void vt_drums_render(void)
{
    uint32_t n, i;
    int32_t g = (int32_t)vt_p.lvl_drums * vt_p.lvl_drums * 2;
    if (vt_p.hush) g >>= 3;
    for (n = 0; n < VT_ND; n++) {
        vt_dvoice_t *v = &vt_dv[n];
        const vt_drum_t *d = &VT_DRUMS[v->which];
        int32_t e0, de, gl, gr, gain;
        if (!v->stage) continue;
        e0 = v->env;
        if (v->stage == 2u) v->env >>= 2;
        else if (v->age <= d->atk) v->env = (int32_t)((v->age + 1u) * 32767u / ((uint32_t)d->atk + 1u));
        else v->env = (int32_t)(((int64_t)v->env * VT_DECAY_Q16[d->dec]) >> 16);
        v->age++;
        if ((v->age > d->atk + 1u || v->stage == 2u) && e0 < 12) { v->stage = 0; continue; }
        /* the pitch or the band glides from start to end */
        if (d->sweep < 63u) {
            uint32_t m = VT_DECAY_Q16[d->sweep];
            v->inc = v->inc_end + (uint32_t)(int32_t)(((int64_t)(int32_t)(v->inc - v->inc_end) * m) >> 16);   /* (signed: the bird rises) */
            if (d->type == DT_CHIRP && v->age == 80u) { v->inc_end = vt_hz_inc(d->hz0); }   /* up, and back down */
            v->f = v->f_end + (int32_t)(((int64_t)(v->f - v->f_end) * m) >> 16);
        }
        de = (v->env - e0) / (int32_t)VT_BLK;
        gain = (int32_t)(((int64_t)v->gain * g) >> 15);
        gl = (gain * VT_PAN[d->pan]) >> 15;
        gr = (gain * VT_PAN[64u - d->pan]) >> 15;
        for (i = 0; i < VT_BLK; i++) {
            int32_t x;
            switch (d->type) {
            case DT_SINE: case DT_CHIRP:
                v->ph += v->inc; x = vt_sini(v->ph); break;   /* (interpolated: the plain table's faint images whistle down as the pitch falls) */
            case DT_METAL:
                v->ph += v->inc; v->ph2 += (uint32_t)(((uint64_t)v->inc * 98304u) >> 16);   /* 1.5 x */
                {   /* two sines pushed into a soft clip: a hollow, woody ring without aliasing steps */
                    int32_t a = vt_clamp((vt_sini(v->ph) * 3) >> 1, -32767, 32767), b = vt_clamp((vt_sini(v->ph2) * 3) >> 1, -32767, 32767);
                    a = a - ((((a * a) >> 15) * a) >> 15) / 3;
                    b = b - ((((b * b) >> 15) * b) >> 15) / 3;
                    x = (a >> 1) + ((b * 3) >> 3);
                }
                vt_svf_step(&v->lp, &v->bp, x, v->f, d->q * 128);
                x = v->bp;
                break;
            case DT_RATCHET:
                x = vt_noise();
                {   /* the scraper's teeth, rounded */
                    int32_t th = (int32_t)((v->age * VT_BLK + i) % 1400u);
                    x = (x * (th < 700 ? th : 1400 - th)) / 700;
                }
                vt_svf_step(&v->lp, &v->bp, x, v->f, d->q * 128);
                x = v->bp;
                break;
            default:
                x = vt_noise();
                vt_svf_step(&v->lp, &v->bp, x, v->f, d->q * 128);
                x = v->bp;
                break;
            }
            e0 += de;
            x = (x * (e0 >> 3)) >> 12;
            vt_bus[0][i] += (x * gl) >> 12;
            vt_bus[1][i] += (x * gr) >> 12;
            vt_send[i] += (x * (gl + gr)) >> 16;
        }
        if ((v->age > d->atk + 1u || v->stage == 2u) && v->env < 12) v->stage = 0;   /* (v->env: the block's target, not the rounded ramp) */
    }
}

/* ------------------------------------------------------------------------------------------------ the cabinet */

/* ROOM: a short spring-like reverb (a dispersive allpass chain, then four combs and two allpasses a side) */
#define VT_CB_N 4u
static const uint16_t VT_CB_LEN[VT_CB_N] = {1557, 1617, 1491, 1422};
#define VT_CB_TOTAL (1557u + 1617u + 1491u + 1422u)
static int16_t vt_cb_buf[VT_CB_TOTAL] VT_POOL;
static uint32_t vt_cb_off[VT_CB_N], vt_cb_pos[VT_CB_N];
static int32_t vt_cb_lp[VT_CB_N];
static const uint16_t VT_AP_LEN[4] = {556, 441, 579, 421};
static int16_t vt_ap_buf[4][600] VT_POOL;
static uint32_t vt_ap_pos[4];
static const uint8_t VT_SP_LEN[3] = {37, 53, 71};   /* the spring's chirp */
static int16_t vt_sp_buf[3][72] VT_POOL;
static uint32_t vt_sp_pos[3];
/* ECHO: a tape delay with a little wow */
#define VT_ECHO_LEN 32768u
static int16_t vt_echo_buf[VT_ECHO_LEN] VT_POOL;
static uint32_t vt_echo_w, vt_echo_wow;
static uint32_t vt_echo_T = 16000u;              /* samples: a dotted eighth (the sequencer sets it) */
static int32_t vt_echo_lp, vt_echo_t_now = 16000 << 8, vt_echo_fade = 32768;

static void vt_fx_init(void)
{
    uint32_t i, o = 0;
    for (i = 0; i < VT_CB_N; i++) { vt_cb_off[i] = o; o += VT_CB_LEN[i]; }
}
static inline int16_t vt_s16(int32_t v) { return (int16_t)vt_clamp(v, -32767, 32767); }
/* a * b >> 15, rounded toward zero: a feedback loop then dies out to silence (>> alone rounds down, and a
 * loop can hang at -1 forever: a faint, endless hum) */
static inline int32_t vt_mz15(int32_t a, int32_t b) { int32_t p = a * b; return p >= 0 ? p >> 15 : -((-p) >> 15); }   /* |a * b| < 2^31 */
static inline int32_t vt_mz15w(int32_t a, int32_t b) { int64_t p = (int64_t)a * b; return (int32_t)(p >= 0 ? p >> 15 : -((-p) >> 15)); }

static int32_t vt_dc_x[2], vt_dc_y[2], vt_shelf_lp[2];
static int32_t vt_lim_env = 0, vt_lim_gain = 32767;
static uint32_t vt_peak_meter;

static void vt_fx_render(int32_t *out)
{
    uint32_t i, k;
    int32_t room = (int32_t)vt_p.room * 200, echo = vt_p.echo;
    int32_t fb_e = 7000 + echo * 105;           /* echo feedback, Q15 */
    int32_t mix_e = echo * 160;
    int32_t lead_room = room + 4000;
    if (vt_p.echoes) fb_e = 30000;
    int32_t fade = vt_echo_fade, dfade = 0;
    {   /* a new tempo: the echo dips, moves to its new time while silent, and comes back (~25 ms each way). Gliding
         * there instead bends the echoes' pitch: a swoop, like a radio being tuned */
        int32_t want = (int32_t)vt_echo_T << 8;
        if (want != vt_echo_t_now) {
            if (fade == 0) vt_echo_t_now = want;
            else dfade = -32;
        } else if (fade < 32768) dfade = 32;
    }
    for (i = 0; i < VT_BLK; i++) {
        int32_t lead = vt_lead_l[i], in, l, r, e, rd;
        uint32_t d;
        vt_bus[0][i] += lead;
        vt_bus[1][i] += lead;
        vt_send[i] += (lead * lead_room) >> 15;
        vt_esend[i] = lead;
        /* the tape echo */
        vt_echo_wow += 3100u;
        d = (uint32_t)(vt_echo_t_now >> 8) + (uint32_t)((vt_sin(vt_echo_wow) + 32768) >> 11);
        if (d > VT_ECHO_LEN - 4u) d = VT_ECHO_LEN - 4u;
        rd = vt_echo_buf[(vt_echo_w - d) & (VT_ECHO_LEN - 1u)];
        vt_echo_lp += vt_mz15(rd - vt_echo_lp, 12000);
        fade += dfade;
        e = vt_mz15w(vt_echo_lp, fade);
        vt_echo_buf[vt_echo_w & (VT_ECHO_LEN - 1u)] = vt_s16(((vt_esend[i] * echo) >> 7) + vt_mz15(e, fb_e));
        vt_echo_w++;
        /* the room */
        in = vt_clamp(vt_send[i] >> 1, -65000, 65000);
        for (k = 0; k < 3u; k++) {               /* the spring's dispersion */
            int16_t *b = vt_sp_buf[k];
            uint32_t p = vt_sp_pos[k];
            int32_t bo = b[p], y = bo - vt_mz15(in, 19661);
            b[p] = vt_s16(in + vt_mz15(y, 19661));
            vt_sp_pos[k] = p + 1u >= VT_SP_LEN[k] ? 0u : p + 1u;
            in = y;
        }
        l = r = 0;
        for (k = 0; k < VT_CB_N; k++) {
            int16_t *b = vt_cb_buf + vt_cb_off[k];
            uint32_t p = vt_cb_pos[k];
            int32_t o = b[p];
            vt_cb_lp[k] += vt_mz15(o - vt_cb_lp[k], 22000);
            b[p] = vt_s16(in + vt_mz15(vt_cb_lp[k], 27000));
            vt_cb_pos[k] = p + 1u >= VT_CB_LEN[k] ? 0u : p + 1u;
            if (k & 1u) r += o; else l += o;
        }
        for (k = 0; k < 4u; k++) {
            int16_t *b = vt_ap_buf[k];
            uint32_t p = vt_ap_pos[k];
            int32_t x = k < 2u ? l : r, bo = b[p], y = bo - x / 2;
            b[p] = vt_s16(x + y / 2);
            vt_ap_pos[k] = p + 1u >= VT_AP_LEN[k] ? 0u : p + 1u;
            if (k < 2u) l = y; else r = y;
        }
        out[2u * i] = vt_bus[0][i] + ((l * room) >> 16) + ((e * mix_e) >> 14);
        out[2u * i + 1u] = vt_bus[1][i] + ((r * room) >> 16) + ((e * mix_e) >> 14);
    }
    vt_echo_fade = fade;
}

/* the master: the gentle high shelf, DC, the limiter, a soft clip (as 6snowflake7's) */
#define VT_HEADROOM 23000                        /* -3 dB: a loud lead over the band rarely needs the limiter (it used to work a third of
                                                  * the time, pulling the whole band down and rounding the peaks) */
#define VT_LIM_AT 23500                          /* below the soft clip's 24000: what the limiter holds stays clean */
static void vt_master_render(int32_t *out)
{
    uint32_t i, c;
    int32_t peak = 0;
    for (i = 0; i < VT_BLK; i++)
        for (c = 0; c < 2u; c++) {
            int32_t x = (int32_t)(((int64_t)out[2u * i + c] * VT_HEADROOM) >> 15), a;
            vt_shelf_lp[c] += (int32_t)(((int64_t)(x - vt_shelf_lp[c]) * 21000) >> 15);   /* ~7 kHz */
            x -= (int32_t)(((int64_t)(x - vt_shelf_lp[c]) * 9000) >> 15);                 /* the highs above it ~3 dB down */
            vt_dc_y[c] = x - vt_dc_x[c] + vt_mz15w(vt_dc_y[c], 32604);   /* (toward zero: no stuck offset) */
            vt_dc_x[c] = x;
            x = vt_dc_y[c];
            a = x < 0 ? -x : x;
            if (a > peak) peak = a;
            out[2u * i + c] = x;
        }
    if (peak > vt_lim_env) vt_lim_env = peak;
    else vt_lim_env -= (vt_lim_env >> 9) + 1;
    {
        static int32_t held[2u * VT_BLK];
        int32_t vol = (int32_t)vt_p.volume * vt_p.volume * 2 + (vt_p.volume == 127u ? 509 : 0);
        int32_t g = vt_lim_env > VT_LIM_AT ? (int32_t)(((uint32_t)VT_LIM_AT * 32767u) / (uint32_t)vt_lim_env) : 32767;
        int32_t g0 = vt_lim_gain, dg;
        if (g > g0) g = g0 + ((g - g0) >> 4);
        dg = (g - g0) / (int32_t)VT_BLK;
        for (i = 0; i < VT_BLK; i++) {
            g0 += dg;
            for (c = 0; c < 2u; c++) {
                int32_t now = out[2u * i + c];
                int32_t x = (int32_t)(((int64_t)held[2u * i + c] * g0) >> 15), ax;
                held[2u * i + c] = now;
                ax = x < 0 ? -x : x;
                if (ax > 24000) {
                    int32_t over = ax - 24000;
                    if (over > 32767) over = 32767;
                    ax = 24000 + over - ((over * over) >> 15) / 2;
                    if (ax > 32000) ax = 32000;
                    x = x < 0 ? -ax : ax;
                }
                if ((uint32_t)ax > vt_peak_meter) vt_peak_meter = (uint32_t)ax;
                out[2u * i + c] = (int32_t)(((int64_t)x * vol) >> 15);
            }
        }
        vt_lim_gain = g;
    }
}
