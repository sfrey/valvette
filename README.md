# Valvette

**A singing tube keyboard and a little dance band.** Valvette is firmware for the M-VAVE FM-1 handheld synth (and a
studio that runs the same code in your browser), inspired by the Ondioline, the electronic keyboard Georges Jenny built
in France from the 1940s. One voice, played with the whole hand: press into a note to swell it, rock the key to make
it wobble, add tone tabs to turn it into a flute, an oboe, a voice or a banjo. A little band plays along.

> [!WARNING]
> **Beta 0.2. Not yet tested on an FM-1.** Valvette runs on the same platform as other FM-1 firmware and is designed
> to work with both the original and the newer flash chip. Back up your FM-1's factory flash before you try it, and
> please report what happens.

- **Studio (play it in your browser):** https://sfrey.github.io/valvette/ (once the repository is public)
- **Download the firmware:** https://github.com/sfrey/valvette/releases/latest/download/valvette.fwsc
- **Manual:** [docs/MANUAL.md](docs/MANUAL.md) · **Cheat sheet:** [docs/CHEATSHEET.md](docs/CHEATSHEET.md)

## What it does

- **A voice you play with your hand.** The Ondioline's keys hang on springs: players press in to swell and brighten a
  note and rock the keys sideways for vibrato. Valvette has press (a swell on each note, the studio's finger, or
  aftertouch), a sprung-key **wobble** on the ALGORITHM encoder (a damped spring that rings and settles), a **knee**
  lever for the volume, and a hand vibrato that starts a moment after the note, as a hand does.
- **A tube voice:** a band-limited pulse in eight shapes (ROUND to SHARP, through the famous NASAL), two sub-octaves,
  a little drift, a warm tube stage and a small cabinet speaker.
- **Twelve tone tabs**, up to six at once, level matched so a tab changes the colour, not the loudness: mute, flute,
  clarinet, oboe, bassoon, horn, trumpet, strings, three vowels, bright.
- **Six models, 24 presets:** Salon, Cabaret, Orchestra, Piano Top (the percussion wire: banjo, mandolin), Quarter (the
  keys step by quarter tones) and Space Age.
- **A little band** in six styles: Musette (a 3/4 waltz), Chanson, Cha-cha, Exotica, Beat Pop and Space Age. Every
  tune is A A B A twice with an intro and an ending, and has a seven-character code: the same code plays the same tune
  everywhere. Valvette can play the tune, leave it to you, or trade two bars each with you.
- **Moves:** swell, shake, fall, scoop, echoes, hush, and the mandolin's repeat.
- **A songbook** of eight tunes.
- **Accessible:** FM-1 Live screen reader support on the hardware; in the browser, every control works from the
  keyboard and is labelled for screen readers.

## Try it

- **In a browser:** open the studio, or serve the site yourself: `python3 web/build_site.py && python3 -m http.server -d site`.
- **On an FM-1:** read [Before you flash](docs/MANUAL.md#before-you-flash), then install the
  [latest release](https://github.com/sfrey/valvette/releases/latest) with `python3 tools/fm1_install.py valvette.fwsc`.

## Build and test

```sh
sh tests/run_app_tests.sh   # the app on the host (both boards), tune codes, 1,728 tunes, a song per style, tabs,
                            # the hands, silence after STOP, FM-1 Live, the browser build
sh web/build_wasm.sh        # the browser build, web/valvette.wasm
python3 web/build_site.py   # the site, in site/
./build.sh                  # the FM-1 firmware, build/valvette.fwsc (needs the JieLi toolchain and AC79 SDK;
                            # GitHub Actions builds it: release.yml)
```

`tests/vt_lab.c` is the listening lab: render one note, a gesture, the tabs, a whole tune for a code, or print a
tune as a score.

## Where things are

| | |
| --- | --- |
| `firmware/src/valvette.c` | the app: pages, knobs, keys, buttons, MIDI, the browser's exports |
| `firmware/src/vt_dsp.h` | the sound: the lead (pulse, tabs, press, wobble, tube, speaker), the band, the drums, the cabinet, the master |
| `firmware/src/vt_band.h` | the band: styles, progressions, the composer, tune codes, the sequencer |
| `firmware/src/vt_presets.h`, `vt_ui.h` | the 24 presets; the screen |
| `tools/gen_tables.py` | the tables in `vt_tables.h`, the tabs' filters among them |
| `web/` | the studio (`index.html`, `app.js`, `style.css`) and its WebAssembly bridge (`wasm_host.c`) |
| `tools/make_icon.py` | the valve logo and icons |

## Names and originality

Valvette's name, words, sounds and pictures are its own. It is inspired by the Ondioline as an instrument, borrows no
one's recordings, samples or artwork, and is not affiliated with anyone who makes or sells an Ondioline.

## Licence and credits

GPL-3.0-only. Built on the Dinghy FM-1 platform (Leo Kuroshita / Hügelton Instruments' Felucca, isod89's SLOOP,
zvenson, genkigenki), with GAZE-1's FM-1 Live support and 6❄7's sound rules. Several v0.2 ideas were inspired by
the [CLAVIOLINE firmware for the FM-1](https://github.com/MammothCheese/clavioline) by MammothCheese. See `LICENSING.md`. Created by sfrey,
with Claude. "M-VAVE" and "FM-1" belong to their owners; Valvette is not made or endorsed by them.
