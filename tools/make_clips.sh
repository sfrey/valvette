#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The cheat sheet's sound clips: every preset plays the same short tune, rendered by the firmware's own code
# (tests/vt_lab.c demo), as small mono MP3s in web/clips/. Needs cc and ffmpeg. Run again after changing a preset.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/host web/clips
cc -O2 -DDINGHY_HOST -DAPP_VER=\"dev\" -Ifirmware/hal -Ifirmware/src -Ifirmware/gen -o build/host/vt_lab tests/vt_lab.c -lm
for p in $(seq 0 23); do
    n=$(printf '%02d' "$p")
    build/host/vt_lab demo "$p" "build/host/clip$n.wav"
    ffmpeg -loglevel error -y -i "build/host/clip$n.wav" -ac 1 -b:a 80k -map_metadata -1 -fflags +bitexact "web/clips/preset$n.mp3"
done
ls -l web/clips | tail -3
