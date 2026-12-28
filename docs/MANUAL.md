# Valvette v0.2.1 beta manual

Valvette turns the M-VAVE FM-1 into a singing tube keyboard with a little dance band. It is inspired by the
Ondioline, the electronic keyboard Georges Jenny built in France from the 1940s: one voice, played with the whole
hand, that can sound like a flute, an oboe, a voice or a banjo. Everything below also works in the browser studio,
which runs the same code.

> **Beta 0.2.1.** Valvette has been tested on an FM-1 with the original flash chip, not yet on one with the newer chip,
> though it is designed to work with both. Flashing custom firmware is at your own risk.
> Back up first, and please report what happens.

## Before you flash

1. **Back up your FM-1's factory flash** (for example with MvaveFM1Unbricker). The FM-1 has one flash bank and no
   recovery button.
2. **Download** `valvette.fwsc` from the [latest release](https://github.com/sfrey/valvette/releases/latest).
   The release page also lists its SHA-256 sum.
3. **Install:** connect the FM-1 with a USB data cable and run `python3 tools/fm1_install.py valvette.fwsc`
   (or use the FM-1 Firmware Hub in Chrome or Edge). Don't unplug while it writes.
4. **If an install is interrupted,** start it again from the computer: the update loader stays on the FM-1 and
   finishes it. (Holding **OCT−** at power-on is meant to open a USB rescue mode, but on an FM-1 it does not appear: a
   known issue. The computer is the way to recover.)
5. Its identity is `FM-1_849`, so it keeps its own settings and does not overwrite another firmware's.
6. **Both FM-1 flash chips** (the original and the newer one) are meant to work. If the rescue screen ever says
   UNKNOWN FLASH, settings are kept only until power-off and updates are refused: please report that.

To go back, install your previous firmware's `.fwsc` the same way.

## The first minute

1. Switch on. The valve warms up on the splash screen, with the version under the name (any key skips it). Then
   Valvette picks a new tune and a sound, and the band starts to play. (To start quietly instead, set
   GLOBAL → START to QUIET and press SAVE.)
2. **PLAY** stops and starts the band.
3. Play along on the keys. The lead is one voice, as on the Ondioline: the last key you press is the one you hear.
4. Turn **PRESETS** for another sound, and **SELECT** for another model.
5. Hold **OCT+** for half a second: a new tune, in a new style, with a new sound.

## Playing with your hand

The Ondioline's keyboard is hung on springs. Players press into the keys to swell and brighten a note, and rock
them sideways for a vibrato. Valvette does the same in several ways:

| What | On the FM-1 | In the studio | With MIDI |
| --- | --- | --- | --- |
| **Press** (swell and brighten) | a fresh note swells in by itself (PLAY → PRESS) | slide your finger up the key: a light touch is soft and closed, the top of the key is louder and brighter than the FM-1's own keys | aftertouch (all the way: the brightest) |
| **Wobble** (the sprung key) | turn **ALGORITHM** while a note sounds: each click flicks the key, and it rings and settles (the WOBBLE knob in the studio swings with it) | push sideways on the key; Wobble button | pitch bend holds it |
| **Knee** (the volume lever) | **SEL + PRESETS**, or PLAY → KNEE | the Knee slider | mod wheel or CC 11 |
| **Hand vibrato** | PLAY → HAND | the same | CC 76 |

The hand vibrato starts a moment after the note, as a player's hand does. How loosely the key wobbles is GLOBAL → FEEL.

### The knee by a knob

SEL + PRESETS (and the KNEE knob on the PLAY page) move the knee lever. Turned slowly, each click is one fine step, for
an even swell; turned quickly, each click goes further, so a fast turn covers the whole range.

### How a note starts

A fresh note starts a little above the level it then holds, and settles, as a valve keyboard's does: gently (about
2 dB) when played, sharply (about 6 dB, gone in a few hundredths of a second) when struck: with STRIKE, PERC or the
Piano Top presets. A legato note (a key pressed while another is held) has no new start.

## Tabs

Twelve tone tabs, like the stops on an organ. Up to six can be down at once. Each shapes the tone, and Valvette keeps
the level even, so a tab changes the colour, not the loudness.

| Tab | Sound | Tab | Sound |
| --- | --- | --- | --- |
| MUTE | soft, covered | STRINGS (STRG) | a bowed string's bite |
| FLUTE (FLUT) | round and breathy | VOICE AH | an open vowel |
| CLARINET (CLAR) | hollow, square | VOICE OO | a round vowel |
| OBOE | nasal, reedy | VOICE EE | a bright vowel |
| BASSOON (BSSN) | dark, woody | BRIGHT (BRIT) | thin and cutting |
| HORN | warm brass | TRUMPET (TRMP) | brassy edge |

Toggle a tab with **SEL + C4 … B4** (C4 is MUTE, C#4 FLUTE, and so on up to B4 BRIGHT). On the TABS page (press HOME
twice) the keys C4 … B4 work without SEL, and the screen shows all twelve with the key for each. There, a key pulls
its tab all the way, a second press pulls it only half way (drawn half filled: half its colour), and a third puts it
back, as the later Ondiolines' sliders could be set part way. In the studio, the slider under each tab sets it
anywhere from 10 to 100%.

### Tab sets

Keep four favourite combinations of tabs and switch between them in one touch, as a player on stage would. On the
TABS page, **SEL + C5 … D#5** keeps the tabs that are down now as set 1 to 4, and **C5 … D#5** (without SEL) brings a
set back. In the studio, the Tab sets row under the tabs does the same. SAVE keeps the sets through power-off.

## Models and presets

Six models, four presets each. **SELECT** steps through the models, **PRESETS** through all 24, and
**SEL + C5 … F5** jumps straight to a model.

| Model | Presets | The idea |
| --- | --- | --- |
| SALON | Flute, Clarinet, Soft Horn, Hum | the parlour Ondioline: soft and sweet |
| CABARET | Oboe, Musette, Torch Voice, Sax | the nasal, singing cabaret tone |
| ORCHESTRA | Strings, French Horn, Bassoon, Trumpet | the orchestra's colours, one at a time |
| PIANO TOP | Banjo, Mandolin, Harpsichord, Steel Guitar | the percussion wire: plucked notes that die away |
| QUARTER | Bagpipe, Drone Reed, Bent Voice, Wobble Bell | the keys step by **quarter tones** (C4 stays C4) |
| SPACE AGE | Ether, Saucer, Bubble, Moon Choir | the later, stranger sounds: glides and machine vibrato |

## Moves (hold SEL)

| Keys | Move |
| --- | --- |
| SEL + F3 | SWELL: the knee all the way down while held |
| SEL + F#3 | SHAKE: a wide, fast vibrato while held |
| SEL + G3 | FALL: the note falls away while held |
| SEL + G#3 | SCOOP: every note slides up into place (on and off) |
| SEL + A3 | ECHOES: the echo keeps going while held |
| SEL + A#3 | HUSH: the band steps back while held |
| SEL + B3 | REPEAT on and off (the mandolin's strum) |
| SEL + C4 … B4 | the twelve tabs |
| SEL + C5 … F5 | the six models (on the TABS page: keep tab sets 1 to 4 instead) |
| SEL + F#5 | HOLD on and off: a note you let go of keeps sounding until you play the next one |
| SEL + G5 | TAP: tap four times or more on the beat to set the band's tempo |
| SEL + REC | record a THEME (see below) |
| SEL + OCT− (hold) | STRIKE: every note is struck on the percussion wire while held, whatever the preset |

## Hold

With HOLD on, a note keeps sounding after you let go of the key, until you play another note, so both hands are free
for the knee, the knobs and the tabs. The SEL light stays on while HOLD is on. Turn it off and the held note ends.
In the studio, the Hold button beside the Knee slider does the same.

## The band

The band plays a tune in one of six styles. Every tune has the same shape: a four-bar intro, the tune (A A B A) twice,
the second time a little ornamented, and a four-bar ending.

| Style | Feel |
| --- | --- |
| MUSETTE | a waltz in 3/4 with an accordion-like reed, 150 to 190 bpm |
| CHANSON | a slow, swung song with piano, 70 to 96 bpm |
| CHA-CHA | piano, bongos, cowbell and guiro, 108 to 126 bpm |
| EXOTICA | vibes, bongos and birdcalls, 78 to 100 bpm |
| BEAT POP | organ, a backbeat and tambourine, 118 to 140 bpm |
| SPACE AGE | slow strings and a light pulse, 60 to 88 bpm |

**LEAD** (BAND page) says who plays the tune: TUNE (Valvette plays it, and your keys take over while you play),
SOLO (the band plays and the tune is yours), or CALL (Valvette plays two bars, you answer with two).

With **NEXT** on (GLOBAL), a new tune follows when one ends.

### Tempo: tap it, count in

**SEL + G5** is TAP: tap it four times or more, on the beat, and the band takes that tempo (40 to 200 bpm; the BAND
page's BPM shows it). Turn BPM back to AUTO for the tune's own tempo. **COUNT-IN** (ARP → MORE page, knob 3) plays one
bar of clicks before the band starts from stopped, so you can come in on the first beat.

### Your theme

Give the band a tune of your own. Press **SEL + REC**: the band starts if it was stopped (after the count-in, if it
is on), and the two bars from the next bar line are recorded. The REC light blinks while it listens. Play a phrase
on the keys; whatever you play in those two bars becomes the **theme**. Every A section of the tune then begins with
your two bars, moved into the tune's key (and into minor or major to match), and the band goes back to the top so
you hear it. The screen says THEME KEPT, or NO THEME HEARD if you played nothing.

**THEME** (ARP → MORE page, knob 4) turns your theme on and off for every tune. Press SEL + REC again while it waits
or records to stop without keeping anything. The theme is kept on this FM-1 (or in this browser) with SAVE; a tune
code does not carry it, so a code you share plays its own melody elsewhere.

## Buttons

| Button | What it does |
| --- | --- |
| PLAY | the band starts or stops. On the SONGBOOK page: plays the chosen tune. On the CODE page: plays the code you typed |
| HOME | the PLAY page; press again for the TABS page |
| EDIT | VOICE: the wave, the sub-octaves, drift. Press again: OCTAVES, the sub-octaves and the couplers |
| ENV | TOUCH: attack, percussion, release, glide |
| LFO | VIBRATO: hand vibrato, rate, machine vibrato, tremolo |
| FX | CABINET: room, echo, tube, speaker |
| SEQ | BAND, then MIX, then SONGBOOK, then CODE |
| ARP | MORE: REPEAT (the mandolin's strum) and its rate, COUNT-IN and THEME |
| GLO | GLOBAL: MIDI channel, FEEL, START, NEXT |
| REC | keeps the current tune in the songbook (the first empty slot). SEL + REC: record a theme |
| SAVE | saves your settings and the songbook to flash (when the band is stopped) |
| OCT− / OCT+ | the octave, three each way (as the Ondioline's register knob stretched its keyboard). Hold OCT+ for half a second: a new tune. SEL + OCT−: STRIKE |
| HOME (hold a second) | shows the battery as the FM-1 reads it (a raw number, and the level the battery icon shows), so its thresholds can be checked |
| SEL (tap) | says what is playing: style, key and tempo. Tap twice: the processor load (CPU now, PK peak, and V, the band voices in use: if the processor runs short, the band gives up voices, down to 6, rather than crackle) |

## Pages and knobs

| Page (button) | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
| --- | --- | --- | --- | --- |
| PLAY (HOME) | KNEE | PRESS | HAND | VOLUME |
| TABS (HOME twice) | BRIGHT | BODY | AIR | VOWEL |
| VOICE (EDIT) | WAVE | SUB 1 | SUB 2 | DRIFT |
| OCTAVES (EDIT twice) | TUNE | SUB 1 | 8VA | 15MA |
| TOUCH (ENV) | ATTACK | PERC | RELEASE | GLIDE |
| VIBRATO (LFO) | HAND | RATE | AUTO | TREMOLO |
| CABINET (FX) | ROOM | ECHO | TUBE | SPEAKER |
| BAND (SEQ) | STYLE | KEY | BPM | LEAD |
| MIX (SEQ twice) | LEAD | BASS | CHORDS | DRUMS |
| SONGBOOK (SEQ ×3) | SLOT | | | EMPTY (four clicks clockwise) |
| CODE (SEQ ×4) | PLACE | CHARACTER | | |
| MORE (ARP) | REPEAT | RATE | COUNT-IN | THEME |
| GLOBAL (GLO) | MIDI | FEEL | START | NEXT |

**TUNE** tunes everything, the lead and the band, up to 50 cents either way from A440, to play along with a record
or a piano that is not quite at concert pitch.

**8VA** and **15MA** are octave couplers, as on some Ondiolines: the octave above, and two octaves above, sound with
every note, locked to it, for a fuller organ or accordion colour. MUSETTE, HARPSICHORD and MOON CHOIR use them.

The eight **waves** run from ROUND (a soft square, flute-like) through HOLLOW, REED, VOCAL and NASAL (the famous
nasal tone) to THIN, BUZZ and SHARP. **TUBE** drives the valve harder: louder is warmer. **SPEAKER** is the small
cabinet speaker's colour. KEY and BPM on the BAND page are AUTO by default (the tune's own); set them to play any tune
in your key or tempo.

## Tune codes

Every tune has a seven-character code, shown at the top right of the screen, like `C42-7ABQ`:

| Place | Means |
| --- | --- |
| 1 | the key and major or minor (24 choices) |
| 2 | the style (0 to 5) |
| 3 | the tempo, within the style's range |
| 4 to 7 | the tune itself |

The same code plays the same tune on every Valvette and in the studio. Codes use 0–9 and A–Z without I, L, O and U.

### Typing a code on the FM-1

Press SEQ until the CODE page. **SELECT** (or knob 1) moves between the places, **ALGORITHM** (or knob 2) changes the
character, and a key sets the first place to that key. **PLAY** plays it.

## Songbook

Eight slots for tunes worth keeping. **REC** keeps the current tune. On the SONGBOOK page, SELECT or knob 1 chooses a
slot, PLAY plays it, and knob 4 turned four clicks clockwise empties it (on purpose, so it can't happen by accident).
Press SAVE to keep the songbook through power-off.

## MIDI

Valvette listens on USB MIDI and the TRS MIDI input (GLOBAL → MIDI: OMNI or a channel) and sends your keys out.
Notes play the lead. Aftertouch presses, pitch bend wobbles (±2 semitones), CC 1 and CC 11 are the knee, CC 76 the
hand vibrato, CC 80 percussion, CC 5 glide, and CC 123 lets every note go. In the QUARTER model the in-between quarter
tones are not sent out, because MIDI notes have none.

## The browser studio

[sfrey.github.io/valvette](https://sfrey.github.io/valvette/) runs the same code as the firmware. It adds a keyboard
you can press into and push sideways, a **ribbon** above the keys for one unbroken glide (slide a finger along it, like
the ribbon of the Ondes Martenot, the Ondioline's French cousin; it covers the same notes as the keys below it), the
knee as a slider, Hold, the tabs, tab sets and moves as buttons, Tap and Count-in, theme recording, the band, the songbook,
share links (`#tune-C42-7ABQ`), recording to MP3 or WAV, and Web MIDI input. It works offline once loaded, and it
can be installed as an app. Its knobs and buttons are laid out much as on the FM-1: MASTER (the studio's own volume;
recordings keep their full level), SELECT, PRESETS, ALGORITHM and OCT− / OCT+ left of the screen, knobs 1 to 4 and the
two rows of six buttons right of it (below it on an upright phone). On a phone, the screen, the FM-1's controls and
the keyboard fit on one screen, upright or sideways; everything else is below them.

## Recording your FM-1

The FM-1 is also a USB audio input on a computer, named "Valvette FM-1". Record it in any audio program, or record in
the studio with the Record button.

## Saving power

When nothing has sounded for a tenth of a second and the band is stopped, the sound engine rests and does no work
until a key, a MIDI note or the band wakes it. You hear no difference.

## Accessibility

- The studio works with a keyboard alone and with a screen reader: every control is labelled, sliders say their
  values, and changes are announced. The ribbon works from the keyboard too (focus it, then the arrows glide and
  Escape lets go), and on the FM-1's knobs in the studio the arrow keys turn them.
- On the FM-1, FM-1 Live (a screen reader and a big screen in the browser) reads the pages and values aloud.
- The studio follows your system's reduced motion and high contrast settings.

## Getting help

Please report problems, sounds you love, and what happens on your FM-1 at
[github.com/sfrey/valvette/issues](https://github.com/sfrey/valvette/issues).

## Credits

Valvette is inspired by the Ondioline of Georges Jenny. It is not affiliated with anyone who makes or sells an
Ondioline. It is built on the Dinghy platform (Felucca, SLOOP, OberVave) and shares its sound rules with 6❄7 and
GAZE-1. Several ideas in v0.2 (the engine resting in silence, the tube at twice the rate, a knee that
speeds up, TUNE, the battery reading, the note's bloom and the preset clips) were inspired by the [CLAVIOLINE firmware for the FM-1](https://github.com/MammothCheese/clavioline) by MammothCheese, a recreation
of the Ondioline's rival, the Clavioline. See [LICENSING.md](https://github.com/sfrey/valvette/blob/HEAD/LICENSING.md).
