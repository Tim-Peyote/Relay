#!/bin/sh
set -eu
if [ "$#" -ne 3 ]; then echo "Usage: $0 brick|banana|arm64|armhf release-tag output-directory" >&2; exit 2; fi
case "$1" in brick|banana|arm64) arch=arm64;; armhf) arch=arm;; *) exit 2;; esac
mkdir -p "$3"
dest=$(cd "$3" && pwd)
cd "$(dirname "$0")/../updater"
CGO_ENABLED=0 GOOS=linux GOARCH="$arch" GOARM=7 "${GO:-go}" build -trimpath -ldflags "-s -w -X main.target=$1 -X main.buildTag=$2" -o "$dest/relay-update" .
printf '%s %s\n' "$2" "$1" > "$dest/release.id"
