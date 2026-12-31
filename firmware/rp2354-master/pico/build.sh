#!/bin/sh
# Compila el maestro TacMag para Pico 2 usando el SDK y el
# toolchain locales de tools/ (ver README.md). Uso: ./build.sh
set -eu
cd "$(dirname "$0")"
ROOT="$(cd ../../.. && pwd)"
export PICO_SDK_PATH="${PICO_SDK_PATH:-$ROOT/tools/pico-sdk}"
if [ -x "$ROOT/tools/arm-gcc/bin/arm-none-eabi-gcc" ]; then
    export PATH="$ROOT/tools/arm-gcc/bin:$PATH"
fi
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build -j"$(nproc 2>/dev/null || echo 4)"
echo
ls -lh build/tacmag_master.bin build/tacmag_master.elf
if [ -f build/tacmag_master.uf2 ]; then ls -lh build/tacmag_master.uf2; fi
arm-none-eabi-size build/tacmag_master.elf || true
