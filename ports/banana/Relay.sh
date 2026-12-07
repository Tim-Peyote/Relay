#!/bin/sh
set -eu
cd "$(dirname "$0")/../apps/Relay"
export RELAY_PROFILE=rg-ds-plus
export SDL_VIDEODRIVER=offscreen SDL_BANANA_PANELS=stack RELAY_PANEL_LAYOUT=stack
: "${RELAY_SD_ROOT:=/data/roms}"
export RELAY_SD_ROOT
exec ./launch.sh "$@"
