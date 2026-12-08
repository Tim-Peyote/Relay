#!/bin/sh
# Stage a Linux test build with the same factory library as the tracked app.
set -eu
if { [ "$#" -ne 2 ] && [ "$#" -ne 3 ]; } || [ ! -x "$1" ]; then
    echo "Usage: $0 /path/to/relay /path/to/new-archive.tar.gz [banana|banana-update]" >&2
    exit 2
fi
binary=$1
archive=$2
if [ -e "$archive" ]; then echo "Archive already exists: $archive" >&2; exit 1; fi
repo=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
# An explicit asset list excludes users' live projects, samples and recordings.
git -C "$repo" ls-files -z -- app/factory app/samples app/licenses app/text.atlas app/icon.png > "$stage/assets.list"
COPYFILE_DISABLE=1 tar -cf "$stage/factory.tar" -C "$repo" --null -T "$stage/assets.list"
tar -xf "$stage/factory.tar" -C "$stage"
mv "$stage/app" "$stage/Relay"
cp "$binary" "$stage/Relay/relay"
platform=${RELAY_PLATFORM:-}
if [ -z "$platform" ]; then
    case "${3:-linux}" in banana|banana-update) platform=banana ;; *) case "$(file -b "$binary")" in *64-bit*) platform=arm64 ;; *32-bit*) platform=armhf ;; *) exit 2 ;; esac ;; esac
fi
"$repo/tools/build-updater.sh" "$platform" "${RELAY_TAG:-portable-021-alpha.14}" "$stage/Relay"
cp "$repo/app/launch.sh" "$stage/Relay/launch.sh"
chmod +x "$stage/Relay/relay" "$stage/Relay/launch.sh"
case "${3:-linux}" in
    linux|banana-update) set -- Relay ;;
    banana)
        mkdir -p "$stage/store/apps" "$stage/store/tiles/media/box"
        mv "$stage/Relay" "$stage/store/apps/Relay"
        cp "$repo/ports/banana/Relay.sh" "$stage/store/tiles/Relay.sh"
        cp "$stage/store/apps/Relay/icon.png" "$stage/store/tiles/media/box/Relay.png"
        set -- store
        ;;
    *) echo "Unknown port profile" >&2; exit 2 ;;
esac
COPYFILE_DISABLE=1 tar -czf "$stage/Relay.tar.gz" -C "$stage" "$@"
cp "$stage/Relay.tar.gz" "$archive"
