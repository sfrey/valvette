The first public beta of Valvette: a singing tube keyboard and a little dance band for the M-VAVE FM-1, inspired by Georges
Jenny's Ondioline. A browser studio runs the same code.

**Beta 0.2: tested on an FM-1 with the original flash chip, not yet on one with the newer chip**, though it is
designed to work with both. Back up your FM-1's factory flash first, and please report what happens.

Its identity is `FM-1_849`, so it keeps its own settings and does not overwrite another firmware's. (The first upload of
0.2, on 26 December, carried `FM-1_839`, which another firmware uses: if you installed it, install this one.)

Highlights:

- **The engine rests** when nothing sounds and the band is stopped, and wakes on a key: less battery, more time for
  the band.
- **A smoother tube:** it runs at twice the rate, so high notes with a lot of TUBE no longer fold back harsh tones.
- **A knee that speeds up:** turn SEL + PRESETS slowly for fine steps, quickly to sweep.
- **TUNE** (EDIT twice, knob 1): ±50 cents, the lead and the band together.
- **The battery reading:** hold HOME for a second.
- **Notes bloom:** a fresh note starts a little over its held level and settles; struck notes start with a sharp peak.
- **Hear every preset** on the cheat sheet: a short clip of each, rendered by Valvette's own code.
- Thanks to the [CLAVIOLINE firmware for the FM-1](https://github.com/MammothCheese/clavioline) by MammothCheese for the inspiration for several of these.
- Bagpipe is a little less loud, to sit with the other presets.

Also in Valvette: one singing voice played with your hand (press, wobble, the knee), eight waves, twelve
tabs (half or full), octave couplers, six models and 24 presets, Hold, Strike, tab sets, a band in six styles with
tune codes, tap tempo and count-in, your own theme, a songbook, and a studio with a ribbon.

Install with the Firmware Hub, M-UPGRADE or `python3 tools/fm1_install.py valvette.fwsc`. Identity `FM-1_849`.
Known issue: holding OCT− at power-on does not open the rescue screen (confirmed on an FM-1). If an install is
interrupted, install again from a computer: the update loader stays on the FM-1 and finishes it.
