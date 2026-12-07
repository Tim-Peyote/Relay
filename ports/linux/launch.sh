#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${RELAY_PROFILE:=auto}"
export RELAY_PROFILE
: "${SDL_AUDIODRIVER:=alsa}"
export SDL_AUDIODRIVER
exec ./relay-update launch "$@"
