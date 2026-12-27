#!/bin/sh
# make_icon.sh in.ico out.icns
set -e
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/icon.iconset"
sips -s format png "$1" --out "$tmp/icon.png" >/dev/null
for size in 16 32 128 256; do
    sips -z $size $size "$tmp/icon.png" --out "$tmp/icon.iconset/icon_${size}x${size}.png" >/dev/null
done
iconutil -c icns "$tmp/icon.iconset" -o "$2"
