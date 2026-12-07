#!/bin/sh
cd "$(dirname "$0")" || exit 1
export LD_LIBRARY_PATH="/usr/trimui/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_AUDIODRIVER=alsa
mkdir -p projects samples || exit 1
flags=""
for f in /tmp/stay_awake /tmp/stay_alive; do
    if [ ! -e "$f" ]; then echo 1 > "$f" && flags="$flags $f"; fi
done
trap 'for f in $flags; do rm -f "$f"; done' EXIT
./relay-update launch "$@" > relay.log 2>&1
