#!/bin/sh
# usage: check_app.sh path.app
# Fails if the application would not start on a Mac other than this one.
set -eu
MACOS="$1/Contents/MacOS"
MIN=$(plutil -extract LSMinimumSystemVersion raw "$1/Contents/Info.plist")
for f in "$MACOS"/*; do
    name=$(basename "$f")
    for arch in x86_64 arm64; do
        lipo "$f" -verify_arch $arch || { echo "FAILED: $name does not support $arch" >&2; exit 1; }
        want=$MIN; [ $arch = x86_64 ] || want=11.0
        got=$(otool -arch $arch -l "$f" | awk '/LC_BUILD_VERSION|LC_VERSION_MIN_MACOSX/ {f=1} f && ($1=="minos" || $1=="version") {print $2; exit}')
        [ "$got" = "$want" ] || { echo "FAILED: $name ($arch) needs macOS $got instead of $want" >&2; exit 1; }
    done
    # libfuse belongs to macFUSE, which mounting needs anyway
    if otool -L "$f" | grep '^	' | grep -v '^	/usr/lib/\|^	/System/\|/libfuse\.'; then
        echo "FAILED: $name uses the libraries above, which other Macs lack" >&2; exit 1
    fi
done
codesign --verify --deep --strict "$1"
echo "Runs on Intel (macOS $MIN+) and Apple Silicon (macOS 11+)"
