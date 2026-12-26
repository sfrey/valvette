A cleaner-sounding Valvette: a singing tube keyboard and a little dance band for the M-VAVE FM-1, inspired by Georges
Jenny's Ondioline. A browser studio runs the same code.

**Beta 0.2.1.** Valvette 0.2 was tested on an FM-1 with the original flash chip, not yet on one with the newer chip,
though it is designed to work with both. The sound fixes in 0.2.1 were checked by ear in the studio, not yet on an FM-1.
Back up your FM-1's factory flash first, and please report what happens.

Its identity is `FM-1_849`, as before: it installs over 0.2 and keeps your settings and songbook.

New in 0.2.1:

- **The mix no longer overloads:** a loud lead over the band used to keep the limiter working hard. There is more
  headroom now, so Valvette plays about 3 dB quieter.
- **No more swoops:** the kick and bongos left a faint falling whistle, the birdcall in EXOTICA zipped through the whole
  range, and the echo bent in pitch when the tempo changed.
- **Less breath noise:** the hiss under each note sounded like little puffs in fast tunes. AIR is much gentler, and
  CLARINET has none.
- **A warmer BAGPIPE,** without its buzz. (If you have changed BAGPIPE yourself, your version stays.)
- **Softer percussion:** the brush, guiro and tambourine are lighter and airier.

Highlights of 0.2:

- **The engine rests** when nothing sounds and the band is stopped, and wakes on a key: less battery, more time for
  the band.
- **A smoother tube:** it runs at twice the rate, so high notes with a lot of TUBE no longer fold back harsh tones.
- **A knee that speeds up:** turn SEL + PRESETS slowly for fine steps, quickly to sweep.
- **TUNE** (EDIT twice, knob 1): ±50 cents, the lead and the band together.
- **The battery reading:** hold HOME for a second.
- **Notes bloom:** a fresh note starts a little over its held level and settles; struck notes start with a sharp peak.
- **Hear every preset** on the cheat sheet: a short clip of each, rendered by Valvette's own code.
- Thanks to the [CLAVIOLINE firmware for the FM-1](https://github.com/MammothCheese/clavioline) by MammothCheese for the inspiration for several of these.

Also in Valvette: one singing voice played with your hand (press, wobble, the knee), eight waves, twelve
tabs (half or full), octave couplers, six models and 24 presets, Hold, Strike, tab sets, a band in six styles with
tune codes, tap tempo and count-in, your own theme, a songbook, and a studio with a ribbon.

Install with the Firmware Hub, M-UPGRADE or `python3 tools/fm1_install.py valvette.fwsc`. Identity `FM-1_849`.
Known issue: holding OCT− at power-on does not open the rescue screen (confirmed on an FM-1). If an install is
interrupted, install again from a computer: the update loader stays on the FM-1 and finishes it.
