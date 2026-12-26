#!/bin/sh
# Build the Valvette firmware straight to WebAssembly: the same C, the same sound, the same 240x240 screen.
set -e
cd "$(dirname "$0")/.."
mkdir -p web
clang --target=wasm32 -O2 -nostdlib -fno-builtin \
  -DDINGHY_WASM -DAPP_VER=\"${APP_VER:-0.2.1}\" \
  -Ifirmware/hal -Ifirmware/src -Ifirmware/gen \
  -Wl,--no-entry -Wl,--export-dynamic \
  -Wl,--initial-memory=2097152 -Wl,--max-memory=4194304 \
  -o web/valvette.wasm firmware/src/valvette.c
ls -lh web/valvette.wasm
