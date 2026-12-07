#!/bin/sh
set -eu
cd "$(dirname "$0")/Relay"
# Banana's Ports launcher parks the lower backlight before calling this script.
# Use its own restore helper, which also clears the marker used on lid resume.
if [ -r /usr/libexec/banana/one-panel ] && [ -r /run/banana/panel-off ]; then
    . /usr/libexec/banana/one-panel
    read -r ONE_PANEL_BL < /run/banana/panel-off
    case "$ONE_PANEL_BL" in /sys/class/backlight/*) one_panel_restore ;; esac
fi
export SDL_VIDEODRIVER=offscreen SDL_BANANA_PANELS=stack RELAY_PANEL_LAYOUT=stack
: "${RELAY_SD_ROOT:=/data/roms}"
export RELAY_SD_ROOT
exec ./launch.sh "$@"
