#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${SDL_INCLUDE:?Specify the SDL2 include directory}"
: "${ALSA_INCLUDE:?Specify the target SDK usr/include directory}"
target_lib=${TARGET_LIB:-${TRIMUI_LIB:?Specify TARGET_LIB or TRIMUI_LIB for the target SDL2 and ALSA libraries}}
zig=${ZIG:-zig}
target=${RELAY_TARGET:-aarch64-linux-gnu.2.28}
cpu=${RELAY_CPU:-cortex_a53}
obj=$(mktemp -d)
trap 'rm -rf "$obj"' EXIT
# The assembler cache does not track .incbin dependencies.
drum_crc=$(cksum < vendor/drums/machines.pcm | awk '{print $1}')
"$zig" cc -target "$target" -DRELAY_DRUM_CRC="$drum_crc" -DRELAY_KEYS_CRC="$(cksum < vendor/keys/club-keys.pcm | cut -d' ' -f1)" -c src/drum_rom.S -o "$obj/drum_rom.o"
for f in vendor/msfa/*.cc src/dx.cc; do
    "$zig" cc -x c++ -std=c++11 -O3 -fwrapv -fno-exceptions -fno-rtti -include stddef.h -Ivendor/msfa \
        -target "$target" -mcpu="$cpu" -c "$f" -o "$obj/$(basename "$f").o"
done
for d in 0 1; do
    for name in engine mix; do
        "$zig" cc -std=gnu11 -D_FILE_OFFSET_BITS=64 -O3 -target "$target" -mcpu="$cpu" -DDECK=$d \
          -include src/decknames.h -c "src/$name.c" -o "$obj/$name$d.o"
    done
done
for f in src/*.c; do
    case "$f" in src/mix.c|src/engine.c) continue;; esac
    "$zig" cc -std=gnu11 -D_FILE_OFFSET_BITS=64 -O3 -Wall -Wextra -target "$target" -mcpu="$cpu" \
      -I"$SDL_INCLUDE" -I"$ALSA_INCLUDE" -c "$f" -o "$obj/$(basename "$f").o"
done
"$zig" cc -target "$target" -mcpu="$cpu" "$obj"/*.o -L"$target_lib" -lSDL2 -lasound -lm -o "${RELAY_OUTPUT:-app/relay}"
