#!/bin/sh
# Optional x86-64 Wine for local VM tests on Apple Silicon with Rosetta.
# Keep all source and build products under the ignored host build tree.
set -eu
cd "$(dirname "$0")/../.."
mkdir -p build-ui/tooling
cd build-ui/tooling
export PATH="$(brew --prefix bison)/bin:$PATH"
arch -x86_64 /usr/bin/true
command -v x86_64-w64-mingw32-gcc >/dev/null
archive=wine-11.0.tar.xz
if [ ! -f "$archive" ]; then
    curl -fL "https://dl.winehq.org/wine/source/11.0/$archive" -o "$archive.part"
    mv "$archive.part" "$archive"
fi
echo "c07a6857933c1fc60dff5448d79f39c92481c1e9db5aa628db9d0358446e0701  $archive" | shasum -a 256 -c -
if [ ! -f wine-11.0/configure ]; then
    tar xf "$archive"
fi
mkdir -p wine-build
cd wine-build
if [ ! -f Makefile ]; then
    CC="clang -arch x86_64" CXX="clang++ -arch x86_64" CFLAGS=-O1 CROSSCFLAGS=-O1 \
        ../wine-11.0/configure --build=x86_64-apple-darwin --enable-win64 --disable-tests \
        --without-freetype --without-x --without-vulkan --without-gstreamer --without-alsa \
        --without-pulse --without-cups --without-gnutls --without-pcap --without-usb \
        --without-oss --without-sane
fi
make -j8
./wine --version
