The first beta of Valvette: a singing tube keyboard and a little dance band for the M-VAVE FM-1, inspired by Georges
Jenny's Ondioline. A browser studio runs the same code: https://sfrey.github.io/valvette/ (once the site is live).

**Beta 0.1: not yet tested on an FM-1.** Valvette runs on the same platform as other FM-1 firmware and is designed
to work with both the original and the newer flash chip. Back up your FM-1's factory flash first, and please report
what happens.

What's in it:

- **One singing voice played with your hand.** Press into a note to swell and brighten it, flick the ALGORITHM
  encoder to wobble the sprung key, and use the knee lever (SEL + PRESETS) for the volume swell.
- **Eight waves and twelve tone tabs** (mute, flute, clarinet, oboe, bassoon, horn, trumpet, strings, three vowels,
  bright). Up to six tabs at once, level matched.
- **Six models, 24 presets:** Salon, Cabaret, Orchestra, Piano Top (plucked banjo, mandolin, harpsichord), Quarter
  (the keys step by quarter tones), Space Age.
- **A little band in six styles:** Musette, Chanson, Cha-cha, Exotica, Beat Pop, Space Age. Every tune has a
  seven-character code; the same code plays the same tune everywhere.
- **Moves:** swell, shake, fall, scoop, echoes, hush. Repeat for the mandolin's strum.
- **A songbook** of eight tunes, saved to flash.
- **Hold** (SEL + F#5): a note keeps sounding after you let go, until the next.
- **Four tab sets:** keep favourite tab combinations and recall them in one touch (TABS page, C5 … D#5).
- **Tap tempo** (SEL + G5) and a one-bar **count-in** (ARP → MORE).
- **From the Ondioline's own models:** octave couplers (8VA, 15MA on the new OCTAVES page), a register of three
  octaves each way, tabs pulled half way (or anywhere in the studio), and STRIKE (SEL + OCT−) to strike any preset
  on the percussion wire.
- **Your theme** (SEL + REC): play two bars and every A section of the tune begins with them, in the tune's key.
- **The studio:** a keyboard you press into and push sideways, a ribbon for continuous glides, recording to MP3 or
  WAV, Web MIDI, share links. On a phone the screen, the FM-1's controls and the keyboard fit on one screen, upright
  or sideways.

Install with the Firmware Hub, M-UPGRADE or `python3 tools/fm1_install.py valvette.fwsc`. Identity `FM-1_853`.
Known issue: on at least one FM-1 the OCT− rescue screen does not appear; install from a computer instead.
