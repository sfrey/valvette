/* SPDX-License-Identifier: GPL-3.0-only */
/* Valvette's sound lab: render one part of the engine on its own into a WAV, to listen to it or to measure it.
 *
 *   cc -O2 -DDINGHY_HOST -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o build/host/vt_lab tests/vt_lab.c -lm
 *   build/host/vt_lab note PRESET NOTE SECS OUT.wav    one note of a preset, held, then let go
 *   build/host/vt_lab demo PRESET OUT.wav               the cheat sheet's clip of a preset (about 6 s)
 *   build/host/vt_lab gesture PRESET OUT.wav            a phrase played with the hands: swell, wobble, a run, a fall
 *   build/host/vt_lab tabs OUT.wav                      one note through each tab alone, then stacks: level matched?
 *   build/host/vt_lab kick                              the kick alone: no whistle above it
 *   build/host/vt_lab bird [OUT.wav]                    the birdcall alone: its pitch stays a bird's
 *   build/host/vt_lab drum N OUT.wav                    one drum (DR_KICK = 0 ...) alone, four times
 *   build/host/vt_lab quiet PRESET OUT.wav              stopped, nothing played: 3 s
 *   build/host/vt_lab song CODE PRESET SECS OUT.wav     the song of a tune code (hex or text), with a preset
 *   build/host/vt_lab tail CODE PRESET                  play 30 s, stop, and watch what keeps sounding
 *   build/host/vt_lab score CODE                        the score as text
 *   build/host/vt_lab codes                             the code text round-trips, one place at a time
 *   build/host/vt_lab tunes                             compose many codes: checks, no sound
 *   build/host/vt_lab theme                             a played THEME opens every A section, in every key and style
 * KEY=VALUE after the others sets a parameter (vt_params_t) by name. */
#define main app_host_main
#include "valvette.c"
#undef main
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

static int16_t *lab_wav;
static uint32_t lab_n, lab_cap;
static uint64_t lab_cycles, lab_frames, lab_worst;
static inline uint64_t lab_rdtsc(void)
{
#if defined(__x86_64__) || defined(__i386__)
    uint32_t lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return (uint64_t)hi << 32 | lo;
#else
    return 0;
#endif
}
static void lab_render(uint32_t frames)
{
    static int32_t blk[2 * 256];
    frames = (frames + 15u) & ~15u;              /* (the engine renders whole blocks of 16, as the FM-1 asks) */
    while (frames) {
        uint32_t i, n = frames > 256u ? 256u : frames;
        uint64_t t0, dt;
        memset(blk, 0, sizeof blk);
        t0 = lab_rdtsc();
        app_audio(blk, n);
        dt = lab_rdtsc() - t0;
        lab_cycles += dt; lab_frames += n;
        if (n == 256u && dt > lab_worst) lab_worst = dt;
        if (lab_n + n > lab_cap) { lab_cap = (lab_n + n) * 2u; lab_wav = realloc(lab_wav, lab_cap * 4u); }
        for (i = 0; i < 2u * n; i++) lab_wav[2u * lab_n + i] = (int16_t)vt_clamp(blk[i], -32767, 32767);
        lab_n += n;
        frames -= n;
    }
}
static void lab_write(const char *path)
{
    FILE *f = fopen(path, "wb");
    uint32_t bytes = lab_n * 4u, v[] = {16, 0x00020001u, 44100u, 44100u * 4u, 0x00100004u};
    if (!f) { perror(path); exit(1); }
    fwrite("RIFF", 1, 4, f); bytes += 36; fwrite(&bytes, 4, 1, f); bytes -= 36;
    fwrite("WAVEfmt ", 1, 8, f); fwrite(v, 4, 5, f);
    fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
    fwrite(lab_wav, 4, lab_n, f);
    fclose(f);
    printf("%s: %u frames\n", path, lab_n);
}
static double lab_rms_db(uint32_t from, uint32_t to)
{
    double e = 0;
    uint32_t i;
    for (i = from; i < to && i < lab_n; i++) e += (double)lab_wav[2u * i] * lab_wav[2u * i];
    return 10 * log10(e / (to > from ? to - from : 1) / 32768.0 / 32768.0 + 1e-12);
}
static int lab_argc;
static char **lab_argv;
static void lab_overrides(void)
{
    static const struct { const char *n; uint32_t off; } F[] = {
        {"wave", offsetof(vt_params_t, wave)}, {"sub1", offsetof(vt_params_t, sub1)}, {"sub2", offsetof(vt_params_t, sub2)},
        {"atk", offsetof(vt_params_t, atk)}, {"perc", offsetof(vt_params_t, perc)}, {"rel", offsetof(vt_params_t, rel)},
        {"glide", offsetof(vt_params_t, glide)}, {"hand", offsetof(vt_params_t, hand)}, {"autovib", offsetof(vt_params_t, autovib)},
        {"room", offsetof(vt_params_t, room)}, {"echo", offsetof(vt_params_t, echo)}, {"tube", offsetof(vt_params_t, tube)},
        {"speaker", offsetof(vt_params_t, speaker)}, {"bright", offsetof(vt_params_t, bright)}, {"vowel", offsetof(vt_params_t, vowel)},
        {"press", offsetof(vt_params_t, press)}, {"knee", offsetof(vt_params_t, knee)}, {"lead", offsetof(vt_params_t, lvl_lead)},
        {"bass", offsetof(vt_params_t, lvl_bass)}, {"chords", offsetof(vt_params_t, lvl_chords)}, {"drums", offsetof(vt_params_t, lvl_drums)}, {"livepress", offsetof(vt_params_t, live_press)}, {"up1", offsetof(vt_params_t, up1)}, {"up2", offsetof(vt_params_t, up2)},
        {"strike", offsetof(vt_params_t, strike)}, {"air", offsetof(vt_params_t, air)}, {"drift", offsetof(vt_params_t, drift)},
        {"trem", offsetof(vt_params_t, trem)}, {"body", offsetof(vt_params_t, body)}};
    int i;
    uint32_t k;
    for (i = 2; i < lab_argc; i++) {
        char *eq = strchr(lab_argv[i], '=');
        if (!eq) continue;
        if (!strncmp(lab_argv[i], "tabs=", 5)) { ((vt_params_t *)&vt_p)->tabs = (uint16_t)strtoul(eq + 1, 0, 16); continue; }
        if (!strncmp(lab_argv[i], "cut=", 4)) { uint32_t t; for (t = 0; t < 12u; t++) ((vt_params_t *)&vt_p)->tabcut[t] = (uint8_t)atoi(eq + 1); continue; }
        if (!strncmp(lab_argv[i], "mode=", 5)) { vt_lead_mode = (uint8_t)atoi(eq + 1); g.lead_mode = vt_lead_mode; continue; }
        for (k = 0; k < sizeof F / sizeof F[0]; k++)
            if (!strncmp(lab_argv[i], F[k].n, (size_t)(eq - lab_argv[i])) && strlen(F[k].n) == (size_t)(eq - lab_argv[i]))
                ((uint8_t *)&vt_p)[F[k].off] = (uint8_t)atoi(eq + 1);
    }
}
static void lab_setup(uint32_t preset)
{
    uint32_t i;
    vt_fx_init();
    vt_ld.stage = LS_OFF;
    for (i = 0; i < VT_NB; i++) vt_bv[i].stage = LS_OFF;
    vt_defaults();
    vt_load_preset(preset);
    vt_apply_params();
    ((vt_params_t *)&vt_p)->live_press = 255;
    lab_overrides();
}
static vt_code_t lab_code(const char *s)
{
    vt_code_t c = 0;
    if (strchr(s, '-') && vt_code_parse(s, &c) == 0) return c;
    if (strlen(s) == 7u && vt_code_parse(s, &c) == 0) return c;
    return (vt_code_t)strtoull(s, 0, 16) | VT_CODE_VALID;
}
static void lab_song_start(vt_code_t code)
{
    vt_compose(&vt_scores[0], code, vt_lead_mode);
    g.code = code;
    vt_seq_cur = 0;
    vt_seq_req = 3;
}
int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    lab_argc = argc;
    lab_argv = argv;
    if (!strcmp(argv[1], "note") && argc >= 6) {
        uint32_t n = (uint32_t)atoi(argv[3]), secs = (uint32_t)atoi(argv[4]);
        lab_setup((uint32_t)atoi(argv[2]));
        vt_live_note(1, n * 2u);
        lab_render(secs * 44100u);
        vt_live_note(0, n * 2u);
        lab_render(44100u * 2u);
        lab_write(argv[5]);
        printf("held: %.1f dBFS RMS; after release: %.1f dBFS\n", lab_rms_db(22050, secs * 44100u), lab_rms_db(secs * 44100u + 66150u, lab_n));
    } else if (!strcmp(argv[1], "demo") && argc >= 4) {   /* the cheat sheet's clip: a short tune, the last note pressed and rocked */
        static const uint8_t MEL[9] = {67, 72, 74, 76, 74, 72, 69, 71, 72};
        static const uint8_t LEN[9] = {2, 2, 1, 1, 2, 1, 1, 2, 6};   /* eighths at ~100 bpm (13230 samples) */
        uint32_t i, t;
        lab_setup((uint32_t)atoi(argv[2]));
        lab_render(2205u);
        for (i = 0; i < 9u; i++) {
            uint32_t q = (uint32_t)MEL[i] * 2u, len = LEN[i] * 13230u;
            vt_live_note(1, q);
            if (i == 8u) {
                lab_render(len / 3u);
                for (t = 0; t < 20u; t++) { ((vt_params_t *)&vt_p)->live_press = (uint8_t)(70u + t * 3u); lab_render(len / 60u); }
                for (t = 0; t < 4u; t++) { vt_wobble_kick += (t & 1u) ? -2 : 2; lab_render(4410u); }
                lab_render(len / 6u);
            } else lab_render(len * 7u / 8u);
            vt_live_note(0, q);
            lab_render(i == 8u ? 0u : len / 8u);
        }
        ((vt_params_t *)&vt_p)->live_press = 255;
        lab_render(44100u);
        lab_write(argv[3]);
    } else if (!strcmp(argv[1], "gesture") && argc >= 4) {
        static const uint8_t RUN[8] = {67, 69, 71, 72, 74, 72, 71, 69};
        uint32_t i, t;
        lab_setup((uint32_t)atoi(argv[2]));
        /* a long note that swells (PRESS), then rocked with the encoder (WOBBLE) */
        vt_live_note(1, 72u * 2u); lab_render(44100u);
        for (i = 0; i < 6u; i++) { vt_wobble_kick += (i & 1u) ? -2 : 2; lab_render(4410u); }
        lab_render(22050u);
        vt_live_note(0, 72u * 2u); lab_render(11025u);
        /* a run, legato */
        for (i = 0; i < 8u; i++) { vt_live_note(1, RUN[i] * 2u); if (i) vt_live_note(0, RUN[i - 1u] * 2u); lab_render(8820u); }
        vt_live_note(0, RUN[7] * 2u); lab_render(11025u);
        /* the finger presses into a note (studio / aftertouch), then a FALL */
        vt_live_note(1, 64u * 2u);
        for (t = 0; t < 40u; t++) { ((vt_params_t *)&vt_p)->live_press = (uint8_t)(t * 3u); lab_render(1102u); }
        ((vt_params_t *)&vt_p)->fall = 1; lab_render(26460u); ((vt_params_t *)&vt_p)->fall = 0;
        vt_live_note(0, 64u * 2u); ((vt_params_t *)&vt_p)->live_press = 255;
        lab_render(66150u);
        lab_write(argv[3]);
    } else if (!strcmp(argv[1], "tabs") && argc >= 3) {
        uint32_t t, off = 0;
        double ref = 0;
        static const uint16_t STACK[4] = {0x108, 0x2A0, 0x0C6, 0xF00};
        lab_setup(0);
        ((vt_params_t *)&vt_p)->hand = 0; ((vt_params_t *)&vt_p)->room = 0;
        for (t = 0; t < 1u + VT_NTABS + 4u; t++) {
            uint32_t a = lab_n;
            ((vt_params_t *)&vt_p)->tabs = (uint16_t)(t == 0u ? 0u : t <= VT_NTABS ? 1u << (t - 1u) : STACK[t - 1u - VT_NTABS]);
            vt_live_note(1, 60u * 2u);
            lab_render(33075u);
            vt_live_note(0, 60u * 2u);
            lab_render(11025u);

            {
                double db = lab_rms_db(a + 11025u, a + 33075u);
                if (t == 0u) ref = db;
                else if (db - ref > 4.5 || ref - db > 4.5) off++;
                printf("%-10s %6.1f dBFS\n", t == 0u ? "no tab" : t <= VT_NTABS ? VT_TABS[t - 1u].name : "stack", db);
            }
        }
        lab_write(argv[2]);
        printf("%u settings more than 4.5 dB from the plain tone\n", off);
        return off ? 1 : 0;
    } else if (!strcmp(argv[1], "kick")) {       /* a kick falls in pitch: nothing may whistle above it (3 kHz up, 40 ms on) */
        double hp[4] = {0}, in[4] = {0}, e = 0, all = 0, db;
        uint32_t i, j;
        lab_setup(0);
        vt_drum_hit(DR_KICK, 100);
        lab_render(13230u);
        for (i = 0; i < lab_n; i++) {
            double x = lab_wav[2u * i];
            all += x * x;
            for (j = 0; j < 4u; j++) { double y = 0.70 * (hp[j] + x - in[j]); in[j] = x; hp[j] = y; x = y; }
            if (i > 1764u) e += x * x;
        }
        db = 10 * log10(e / all + 1e-12);
        printf("above 3 kHz: %.1f dB under the kick\n", -db);
        return db > -72.0 ? 1 : 0;
    } else if (!strcmp(argv[1], "bird")) {       /* the birdcall: up from 2.4 towards 4.2 kHz and back, never outside */
        uint32_t i, last = 0, lo = 99999u, hi = 0;
        lab_setup(0);
        ((vt_params_t *)&vt_p)->room = 0;
        vt_drum_hit(DR_BIRD, 127);
        for (i = 0; i < 400u && vt_dv[0].stage; i++) {
            lab_render(16u);
            last = (uint32_t)(((uint64_t)vt_dv[0].inc * 44100u) >> 32);
            if (last < lo) lo = last;
            if (last > hi) hi = last;
        }
        if (argc >= 3) lab_write(argv[2]);
        printf("%u blocks, %u to %u Hz, ends at %u Hz\n", i, lo, hi, last);
        return lo < 2300u || hi > 4300u || hi < 2900u ? 1 : 0;
    } else if (!strcmp(argv[1], "drum") && argc >= 4) {   /* one drum alone, four times, as loud as in a song */
        uint32_t i;
        lab_setup(0);
        for (i = 0; i < 4u; i++) { vt_drum_hit((uint32_t)atoi(argv[2]) % DR_COUNT, 68); lab_render(17640u); }
        lab_write(argv[3]);
    } else if (!strcmp(argv[1], "quiet") && argc >= 4) {
        lab_setup((uint32_t)atoi(argv[2]));
        lab_render(3u * 44100u);
        lab_write(argv[3]);
    } else if (!strcmp(argv[1], "song") && argc >= 6) {
        vt_code_t code = lab_code(argv[2]);
        char t[12];
        lab_setup((uint32_t)atoi(argv[3]));
        lab_song_start(code);
        if (getenv("VT_CAP")) {                  /* the processor runs short halfway: the band drops to VT_CAP voices */
            lab_render((uint32_t)atoi(argv[4]) * 22050u);
            vt_band_cap = (uint8_t)atoi(getenv("VT_CAP"));
            lab_render((uint32_t)atoi(argv[4]) * 22050u);
        } else lab_render((uint32_t)atoi(argv[4]) * 44100u);
        lab_write(argv[5]);
        vt_code_text(code, t);
        printf("cpu: %llu cycles per frame on average, %llu in the worst block (x86 TSC)\n",
               (unsigned long long)(lab_cycles / (lab_frames ? lab_frames : 1)), (unsigned long long)(lab_worst / 256u));
        printf("tune %s: %s in %s %s, %u bpm, %u bars\n", t, VT_STYLES[vt_scores[0].style].name, VT_NOTE_NAMES[vt_scores[0].key],
               vt_scores[0].minor ? "minor" : "major", vt_scores[0].bpm, vt_scores[0].nbars);
    } else if (!strcmp(argv[1], "tail") && argc >= 4) {
        uint32_t s;
        lab_setup((uint32_t)atoi(argv[3]));
        lab_song_start(lab_code(argv[2]));
        lab_render(30u * 44100u);
        vt_seq_req = 2;
        for (s = 0; s < 12u; s++) {
            uint32_t i0 = lab_n;
            lab_render(44100u);
            printf("%2us after stop: %6.1f dB", s + 1u, lab_rms_db(i0, lab_n));

            printf("\n");
        }
        if (argc >= 5 && !strchr(argv[4], '=')) lab_write(argv[4]);
    } else if (!strcmp(argv[1], "score") && argc >= 3) {
        vt_code_t code = lab_code(argv[2]);
        const vt_score_t *sc = &vt_scores[0];
        uint32_t bar, st;
        char t[12], cn[12];
        lab_setup(0);
        vt_compose(&vt_scores[0], code, LM_TUNE);
        vt_code_text(code, t);
        printf("%s: %s in %s %s, %u bpm, %u steps a bar\n", t, VT_STYLES[sc->style].name, VT_NOTE_NAMES[sc->key], sc->minor ? "minor" : "major", sc->bpm, sc->spb);
        for (bar = 0; bar < sc->nbars; bar++) {
            vt_chord_name(sc->chord[bar][0], cn, sizeof cn);
            printf("%3u %-6s %-6s|", bar, VT_SEC_NAMES[sc->sec[bar] & 3u], cn);
            for (st = bar * sc->spb; st < (bar + 1u) * sc->spb; st++) {
                if (sc->mel[st]) printf("%-3s%u", VT_NOTE_NAMES[sc->mel[st] % 12u], sc->mel[st] / 12u - 1u);
                else printf(st % 4u == 0u ? " .  " : "    ");
            }
            printf("|%s\n", sc->call[bar] ? "" : " (yours)");
        }
    } else if (!strcmp(argv[1], "codes")) {
        uint32_t ks, st, t, s, n = 0, bad = 0;
        vt_code_t c2;
        char txt[12];
        for (ks = 0; ks < 24u; ks++)
            for (st = 0; st < ST_COUNT; st++)
                for (t = 0; t < 32u; t += 3u)
                    for (s = 0; s < 0x80000u; s += 7919u) {
                        vt_code_t c = vt_code_make(ks, st, t, s);
                        uint32_t pl, v, i;
                        vt_code_text(c, txt);
                        n++;
                        if (vt_code_parse(txt, &c2) || c2 != c || VT_CODE_KEYSC(c) != ks || VT_CODE_STYLE(c) != st || VT_CODE_SEED(c) != s || strlen(txt) != 8u) {
                            if (bad++ < 5) printf("bad: %llx %s\n", (unsigned long long)c, txt);
                        }
                        pl = n % 7u;
                        for (v = 0; v < VT_CODE_PLACES[pl]; v++) {
                            c2 = vt_code_set_digit(c, pl, v);
                            if (vt_code_digit(c2, pl) != v) bad++;
                            for (i = 0; i < 7u; i++) if (i != pl && vt_code_digit(c2, i) != vt_code_digit(c, i)) bad++;
                        }
                    }
        if (vt_code_parse("R00-0000", &c2) == 0) { printf("bad: a 25th key parsed\n"); bad++; }
        if (vt_code_parse("06A-0000", &c2) == 0) { printf("bad: a 7th style parsed\n"); bad++; }
        if (vt_code_parse("000-G000", &c2) == 0) { printf("bad: a 17th seed-top parsed\n"); bad++; }
        printf("%u codes, %u bad\n", n, bad);
        return bad ? 1 : 0;
    } else if (!strcmp(argv[1], "tunes")) {
        uint32_t ks, st, s, n = 0, bad = 0;
        lab_setup(0);
        for (ks = 0; ks < 24u; ks++)
            for (st = 0; st < ST_COUNT; st++)
                for (s = 0; s < 12u; s++) {
                    vt_code_t c = vt_code_make(ks, st, s * 3u, s * 40503u + ks * 7u);
                    const vt_score_t *sc = &vt_scores[0];
                    uint32_t i, notes = 0, lo = 127, hi = 0, clash = 0, bar;
                    vt_compose(&vt_scores[0], c, LM_TUNE);
                    for (i = 0; i < sc->nsteps; i++)
                        if (sc->mel[i]) {
                            uint32_t m = sc->mel[i], b2 = i / sc->spb, half = (i % sc->spb) >= sc->spb / 2u && sc->chord[b2][1] != NO;
                            uint32_t ch = sc->chord[b2][half];
                            notes++;
                            if (m < lo) lo = m;
                            if (m > hi) hi = m;
                            /* a long note a half step from a chord tone, not one itself: it rubs */
                            if (sc->mlen[i] >= 8u && !vt_is_chord_tone(m, ch) && (vt_is_chord_tone(m + 1u, ch) || vt_is_chord_tone(m - 1u, ch))) clash++;
                            if (i + sc->mlen[i] > sc->nsteps) bad++;
                        }
                    for (bar = 0; bar < sc->nbars; bar++) if (sc->chord[bar][0] == NO) bad++;
                    if (notes < 60u || hi - lo > 26u || hi > 84u || lo < 43u || clash > 3u) {
                        if (bad++ < 8) printf("tune %llx (%s): %u notes, range %u..%u, %u long clashes\n", (unsigned long long)c, VT_STYLES[st].name, notes, lo, hi, clash);
                    }
                    n++;
                }
        printf("%u tunes composed, %u bad\n", n, bad);
        return bad ? 1 : 0;
    } else if (!strcmp(argv[1], "theme")) {
        static const uint8_t A_STARTS[6] = {0, 8, 24, 32, 40, 56};
        static const int8_t OFF[5] = {0, 4, 7, 12, 7};
        static const uint8_t AT[5] = {0, 4, 8, 12, 16}, LEN[5] = {4, 4, 4, 4, 16};
        uint32_t ks, st, n = 0, bad = 0, i, a;
        lab_setup(0);
        vt_theme_clear(&vt_theme);
        for (i = 0; i < 5u; i++) { vt_theme.off[AT[i]] = OFF[i]; vt_theme.len[AT[i]] = LEN[i]; }
        vt_theme.spb = 16; vt_theme.on = 1;
        for (ks = 0; ks < 24u; ks++)
            for (st = 0; st < ST_COUNT; st++) {
                const vt_score_t *sc = &vt_scores[0];
                vt_compose(&vt_scores[0], vt_code_make(ks, st, 7u, ks * 911u + st), LM_TUNE);
                for (a = 0; a < 6u; a++) {
                    uint32_t s0 = (VT_INTRO + A_STARTS[a]) * sc->spb, found = 0, j, first = sc->mel[s0];
                    for (j = 0; j < 2u * sc->spb; j++) if (sc->mel[s0 + j]) found++;
                    if (found != 5u || !first) { if (bad++ < 6) printf("style %u key %u A%u: %u notes, not the 5 of the theme\n", st, ks, a, found); continue; }
                    for (i = 0; i < 5u; i++) {
                        uint32_t at = AT[i] * sc->spb / 16u, m = sc->mel[s0 + at];
                        uint32_t want = (uint32_t)(OFF[i] + 12) % 12u;
                        if (sc->minor && want == 4u) want = 3u;   /* (a major theme in a minor tune: a minor 3rd) */
                        if (!m || (m + 120u - first) % 12u != want || m < 40u || m > 90u) {
                            if (bad++ < 6) printf("style %u key %u A%u: note %u is %u\n", st, ks, a, i, m);
                        }
                    }
                }
                n++;
            }
        vt_theme.on = 0;
        printf("%u tunes with a theme, %u bad\n", n, bad);
        return bad ? 1 : 0;
    } else return 2;
    return 0;
}
