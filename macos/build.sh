#!/bin/sh
# Builds the application for Intel and Apple Silicon into macos/build, runs the
# tests, and packs it into a zip file to share.
# Needs: Xcode command line tools and cmake (brew install cmake)
# Optional: macFUSE, for mounting PS2 partitions
#
# To sign it so that it opens on other Macs without a warning, set SIGN_IDENTITY to
# a "Developer ID Application" certificate (needs a paid Apple developer account).
set -e
cd "$(dirname "$0")"
APP="build/HDL Batch Installer.app"
SIGN_IDENTITY=${SIGN_IDENTITY:--}

./build_wx.sh
cmake -S . -B build "$@"
cmake --build build -j "$(sysctl -n hw.ncpu)"

if [ "$SIGN_IDENTITY" = - ]; then OPTIONS=; else OPTIONS="--options runtime --timestamp"; fi
for file in "$APP"/Contents/MacOS/hdl_dump "$APP"/Contents/MacOS/pfsfuse "$APP"; do
    [ ! -e "$file" ] || codesign --force $OPTIONS --sign "$SIGN_IDENTITY" "$file"
done

ctest --test-dir build --output-on-failure
sh tests/check_app.sh "$APP"
ditto -c -k --keepParent "$APP" build/HDL-Batch-Installer-macOS.zip
echo "Done: $PWD/$APP"
echo "To share: $PWD/build/HDL-Batch-Installer-macOS.zip"
