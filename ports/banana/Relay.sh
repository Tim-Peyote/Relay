#!/bin/sh
set -eu
cd "$(dirname "$0")/../apps/Relay"
exec ./launch.sh "$@"
