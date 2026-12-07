#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${SDL_AUDIODRIVER:=alsa}"
export SDL_AUDIODRIVER
if [ -d /usr/trimui/lib ]; then
    export LD_LIBRARY_PATH="/usr/trimui/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    mkdir -p projects samples
    flags=""
    for f in /tmp/stay_awake /tmp/stay_alive; do
        if [ ! -e "$f" ]; then echo 1 > "$f"; flags="$flags $f"; fi
    done
    trap 'for f in $flags; do rm -f "$f"; done' EXIT
    ./relay-update launch "$@" > relay.log 2>&1
else
    exec ./relay-update launch "$@"
fi
