#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Valvette's own checks, no hardware and no JieLi toolchain needed (CI runs this on every push):
#   the app builds and runs on the host for both boards, every tune code composes, every style renders a song
#   that is never silent, never clips and sits at a sensible loudness, the tabs are level matched, the hands'
#   gestures are clean, everything falls silent after STOP, FM-1 Live framing, and the browser build.
# Needs cc, python3 with numpy and Pillow; clang + wasm-ld and node for the browser part (skipped without them).
set -e
cd "$(dirname "$0")/.."
OUT=build/host
mkdir -p "$OUT"
F="-O2 -Wall -Werror -Wno-unused-function -DDINGHY_HOST -DAPP_VER=\"dev\" -Ifirmware/hal -Ifirmware/src -Ifirmware/gen"
fail=0
run() { echo "== $1"; shift; if "$@"; then echo "   ok"; else echo "   FAILED"; fail=1; fi; }

run "the FM-1 app on the host: boots, plays a tune, draws the screens" sh tests/run_host.sh tests/scripts/song.txt
run "the host tune: no clips, no clicks, no silence, loudness in range" python3 tests/vt_analyze.py "$OUT/valvette.wav" --check
run "the SMK-37 build on the host" env BOARD=smk37 sh tests/run_host.sh
cc -Wall -o "$OUT/test_fm1_live" tests/test_fm1_live.c
run "FM-1 Live: screen reader, big screen, key lights, panel framing" "$OUT/test_fm1_live"

cc $F -o "$OUT/vt_lab" tests/vt_lab.c -lm
run "tune codes: key and scale, style, tempo, seed, one place at a time, and back again" "$OUT/vt_lab" codes
run "1,728 tunes: every one composes, in range, whole bars, no long note rubbing on its chord" "$OUT/vt_lab" tunes
run "a THEME you play opens every A section, in all 24 keys and every style" "$OUT/vt_lab" theme
run "the kick falls in pitch with no faint whistle above it" "$OUT/vt_lab" kick
run "the birdcall chirps between 2.4 and 4.2 kHz" "$OUT/vt_lab" bird
run "the 12 tabs, alone and stacked: each within 4.5 dB of the plain tone" "$OUT/vt_lab" tabs "$OUT/tabs.wav"
run "the tabs: no clips, no clicks" python3 tests/vt_analyze.py "$OUT/tabs.wav" --check

"$OUT/vt_lab" song 04A-3KQ7 4 30 "$OUT/loud.wav" > /dev/null
# one song per style, each in a different key, with a preset from a different model
for s in 0 1 2 3 4 5; do
    p=$(( (s * 5 + 1) % 24 ))
    k=$(( (s * 7 + 3) % 24 ))
    code=$(printf '%s%s%s-%s%sQ%s' "$(echo 0123456789ABCDEFGHJKMNPQ | cut -c$((k + 1)))" $s $((s * 3 % 10)) $((s + 2)) K $s)
    "$OUT/vt_lab" song "$code" $p 75 "$OUT/style$s.wav" > "$OUT/style$s.txt"
    run "$(sed -n 's/^tune \([^:]*\): \([A-Z -]*\) in.*/\2 (\1)/p' "$OUT/style$s.txt"), preset $p: no clips, no clicks, no silence, loudness in range" \
        python3 tests/vt_analyze.py "$OUT/style$s.wav" --check
done
run "the whole band under a loud lead stays below the soft clip: nothing overloads" python3 -c '
import sys, wave, array
for f in sys.argv[1:]:
    p = max(map(abs, array.array("h", wave.open(f).readframes(1 << 28))))
    if p > 24100: sys.exit(f"{f}: peak {p}")
' "$OUT"/style?.wav "$OUT/loud.wav"
VT_CAP=6 "$OUT/vt_lab" song H26-4KQ2 11 40 "$OUT/cap6.wav" > /dev/null
run "short of processor time, the band drops to 6 voices halfway: still clean" python3 tests/vt_analyze.py "$OUT/cap6.wav" --check
for p in 0 6 9 17 20; do
    "$OUT/vt_lab" gesture $p "$OUT/gesture$p.wav" > /dev/null
    run "the hands, preset $p: a swell, a wobble, a legato run, a press and a FALL, clean" python3 tests/vt_analyze.py "$OUT/gesture$p.wav" --check
done
"$OUT/vt_lab" gesture 5 "$OUT/couple.wav" up1=127 up2=127 cut=64 > /dev/null
run "the octave couplers at full, tabs pulled half way: the hands' phrase is clean" python3 tests/vt_analyze.py "$OUT/couple.wav" --check
"$OUT/vt_lab" gesture 4 "$OUT/strike.wav" strike=1 > /dev/null
python3 tests/vt_analyze.py "$OUT/strike.wav" --check > "$OUT/strike.txt" || true
run "STRIKE: every note struck, no clips, no clicks" sh -c "grep -q 'clipped samples 0' '$OUT/strike.txt' && ! grep -q 'click' '$OUT/strike.txt'"
"$OUT/vt_lab" quiet 0 "$OUT/quiet.wav" > /dev/null
run "stopped: the instrument is silent (no hum, no DC, no drips above -60 dBFS)" python3 tests/vt_analyze.py "$OUT/quiet.wav" --quiet

# after a song stops, every preset falls silent (no echo, room or drone left running)
tails=ok
for p in $(seq 0 23); do
    db=$("$OUT/vt_lab" tail 52A-3KQ7 $p | tail -1 | sed -n 's/.*stop: *\(-*[0-9.]*\) dB.*/\1/p')
    if [ "$(echo "$db" | awk '{print ($1 < -60)}')" != 1 ]; then echo "   preset $p still at $db dB 12 s after stop"; tails=bad; fi
done
run "stopped after a song: all 24 presets below -60 dBFS within 12 s" test $tails = ok

if command -v clang > /dev/null && command -v node > /dev/null; then
    sh web/build_wasm.sh > /dev/null
    run "the browser build: no imports, plays a tune, answers the keys" node tests/wasm_smoke.mjs web/valvette.wasm
else
    echo "== the browser build: skipped (no clang or node)"
fi

[ $fail = 0 ] && echo "ALL VALVETTE CHECKS PASSED" || { echo "SOME CHECKS FAILED"; exit 1; }
