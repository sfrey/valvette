# Valvette v0.2.1 beta cheat sheet

A singing tube keyboard and a little dance band for the M-VAVE FM-1. Beta: tested on an FM-1 with the original flash chip, not yet with the newer chip.

## Play

| Do | To |
| --- | --- |
| PLAY | start or stop the band |
| keys | play the lead (one voice: the last key wins) |
| ALGORITHM | wobble: flick the sprung key |
| SEL + PRESETS | the knee (volume lever) |
| PRESETS | the next preset (24) |
| SELECT | the next model (6) |
| hold OCT+ | a new tune, a new style, a new sound |
| OCT− / OCT+ (tap) | the octave (three each way) |
| REC | keep this tune in the songbook |
| SEL + OCT− (hold) | STRIKE: every note struck on the wire |
| SEL + REC | record a theme: two bars from the next bar line open every A section |
| SAVE | save settings and the songbook |
| hold HOME | the battery reading |
| SEL (tap) | what is playing; tap twice: processor load |

## Hold SEL and press a key

| F3 | F#3 | G3 | G#3 | A3 | A#3 | B3 |
| --- | --- | --- | --- | --- | --- | --- |
| SWELL | SHAKE | FALL | SCOOP (on/off) | ECHOES | HUSH | REPEAT (on/off) |

| C4 | C#4 | D4 | D#4 | E4 | F4 | F#4 | G4 | G#4 | A4 | A#4 | B4 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| MUTE | FLUTE | CLAR | OBOE | BSSN | HORN | TRMP | STRG | AH | OO | EE | BRIT |

Tabs: up to six at once, and the level stays even. On the TABS page (HOME twice) no SEL is needed, and a key cycles FULL, HALF, OFF.

| C5 | C#5 | D5 | D#5 | E5 | F5 | F#5 | G5 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| SALON | CABARET | ORCHESTRA | PIANO TOP | QUARTER | SPACE AGE | HOLD (on/off) | TAP tempo |

QUARTER: the keys step by quarter tones. On the TABS page, C5 … D#5 recall tab sets 1 to 4 and SEL + C5 … D#5 keep
the tabs now as a set.

## Pages

| Button | Page | Knobs 1 to 4 |
| --- | --- | --- |
| HOME | PLAY | KNEE, PRESS, HAND, VOLUME |
| HOME ×2 | TABS | BRIGHT, BODY, AIR, VOWEL |
| EDIT | VOICE | WAVE, SUB 1, SUB 2, DRIFT |
| EDIT ×2 | OCTAVES | TUNE (±50 cents), SUB 1, 8VA, 15MA (octave couplers) |
| ENV | TOUCH | ATTACK, PERC, RELEASE, GLIDE |
| LFO | VIBRATO | HAND, RATE, AUTO, TREMOLO |
| FX | CABINET | ROOM, ECHO, TUBE, SPEAKER |
| SEQ | BAND | STYLE, KEY, BPM, LEAD |
| SEQ ×2 | MIX | LEAD, BASS, CHORDS, DRUMS |
| SEQ ×3 | SONGBOOK | SLOT, -, -, EMPTY (4 clicks) |
| SEQ ×4 | CODE | PLACE, CHARACTER (PLAY plays it) |
| ARP | MORE | REPEAT, RATE, COUNT-IN, THEME |
| GLO | GLOBAL | MIDI, FEEL, START, NEXT |

## Hear the presets

Every preset plays the same short tune, rendered by Valvette's own code (the last note pressed and rocked).

<!-- clips -->

## Styles

MUSETTE (3/4 waltz) · CHANSON (slow, swung) · CHA-CHA · EXOTICA · BEAT POP · SPACE AGE.
LEAD: TUNE (Valvette plays the tune), SOLO (you do), CALL (two bars each).

## Tune codes

`C42-7ABQ`: key and major or minor, style, tempo, then four for the tune. Same code, same tune, everywhere.

## MIDI

Aftertouch = press · pitch bend = wobble · CC 1 / 11 = knee · CC 76 = hand vibrato · CC 80 = percussion ·
CC 5 = glide · CC 123 = all notes off.

Studio extras: a ribbon above the keys for one unbroken glide, Hold, Tap, tab sets, Record a theme.

Studio: [sfrey.github.io/valvette](https://sfrey.github.io/valvette/) · Manual: [manual](manual.html)
