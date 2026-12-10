#!/bin/sh
set -eu
cd "$(dirname "$0")/../apps/Relay"
exec ./launch.sh "$@" > relay.log 2>&1
