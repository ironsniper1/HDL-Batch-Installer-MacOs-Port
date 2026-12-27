#!/bin/sh
# Downloads wxWidgets and builds it for both Intel and Apple Silicon into wx/.
# Only needs to run once; build.sh calls it. Nothing is installed system-wide.
set -e
VERSION=3.2.12
SHA256=a62719bb5e1dcc41c1a6fc1eecd499c7ee8521f70402c7b1bb3342a1e16344e0
MACOS_MIN=${MACOS_MIN:-10.13}

cd "$(dirname "$0")"
[ ! -f wx/.done ] || exit 0
mkdir -p wx
cd wx
ARCHIVE=wxWidgets-$VERSION.tar.bz2
[ -f $ARCHIVE ] || curl -fL -o $ARCHIVE https://github.com/wxWidgets/wxWidgets/releases/download/v$VERSION/$ARCHIVE
echo "$SHA256  $ARCHIVE" | shasum -a 256 -c -
tar xjf $ARCHIVE
mkdir -p build
cd build
../wxWidgets-$VERSION/configure \
    --enable-universal_binary=x86_64,arm64 --with-macosx-version-min=$MACOS_MIN \
    --disable-shared --enable-unicode --with-cxx=11 --disable-tests \
    --with-libpng=builtin --with-regex=builtin --with-zlib=builtin --with-expat=builtin \
    --without-libjpeg --without-libtiff --without-liblzma --without-opengl \
    --disable-mediactrl --disable-webview --disable-stc --disable-html --disable-xrc \
    --disable-ribbon --disable-propgrid --disable-aui --disable-richtext
make -j "$(sysctl -n hw.ncpu)"
touch ../.done
