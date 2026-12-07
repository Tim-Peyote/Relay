#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${SDL_INCLUDE:?Specify the SDL2 include directory}"
: "${ALSA_INCLUDE:?Specify the stock SDK usr/include directory}"
: "${TRIMUI_LIB:?Specify the stock SDL2 and ALSA library directory}"
zig=${ZIG:-zig}
obj=$(mktemp -d)
trap 'rm -rf "$obj"' EXIT
# The assembler cache does not track .incbin dependencies.
drum_crc=$(cksum < vendor/drums/machines.pcm | awk '{print $1}')
"$zig" cc -target aarch64-linux-gnu.2.33 -DRELAY_DRUM_CRC="$drum_crc" -c src/drum_rom.S -o "$obj/drum_rom.o"
for f in vendor/msfa/*.cc src/dx.cc; do
    "$zig" cc -x c++ -std=c++11 -O3 -fwrapv -fno-exceptions -fno-rtti -include stddef.h -Ivendor/msfa \
        -target aarch64-linux-gnu.2.33 -mcpu=cortex_a53 -c "$f" -o "$obj/$(basename "$f").o"
done
for d in 0 1; do
    for name in engine mix; do
        "$zig" cc -std=gnu11 -O3 -target aarch64-linux-gnu.2.33 -mcpu=cortex_a53 -DDECK=$d \
          -include src/decknames.h -c "src/$name.c" -o "$obj/$name$d.o"
    done
done
for f in src/*.c; do
    case "$f" in src/mix.c|src/engine.c) continue;; esac
    "$zig" cc -std=gnu11 -O3 -Wall -Wextra -target aarch64-linux-gnu.2.33 -mcpu=cortex_a53 \
      -I"$SDL_INCLUDE" -I"$ALSA_INCLUDE" -c "$f" -o "$obj/$(basename "$f").o"
done
"$zig" cc -target aarch64-linux-gnu.2.33 -mcpu=cortex_a53 "$obj"/*.o -L"$TRIMUI_LIB" -lSDL2 -lasound -lm -o app/relay
