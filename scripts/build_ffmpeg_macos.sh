#!/usr/bin/env bash
set -euo pipefail

if [ $# -lt 1 ]; then
    echo "usage: $0 <install prefix>" >&2
    exit 2
fi

prefix="$1"
version="${FFMPEG_VERSION:-n8.1.4}"
snappy="${SNAPPY_VERSION:-1.2.2}"
target="${MACOSX_DEPLOYMENT_TARGET:-11.0}"
jobs="$(sysctl -n hw.ncpu)"
work="$(mktemp -d)"
deps="$work/deps"

git clone --quiet --depth 1 --branch "$snappy" https://github.com/google/snappy.git "$work/snappy"
cmake -S "$work/snappy" -B "$work/snappy-build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DSNAPPY_BUILD_TESTS=OFF -DSNAPPY_BUILD_BENCHMARKS=OFF -DBUILD_SHARED_LIBS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_OSX_DEPLOYMENT_TARGET="$target" -DCMAKE_INSTALL_PREFIX="$deps" -DCMAKE_INSTALL_LIBDIR=lib
cmake --build "$work/snappy-build" --parallel "$jobs"
cmake --install "$work/snappy-build"
ln -sf "$(xcrun --show-sdk-path)/usr/lib/libc++.tbd" "$deps/lib/libstdc++.tbd"

git clone --quiet --depth 1 --branch "$version" https://github.com/FFmpeg/FFmpeg.git "$work/ffmpeg"
cd "$work/ffmpeg"
./configure \
    --prefix="$prefix" \
    --install-name-dir='@loader_path' \
    --enable-shared \
    --disable-static \
    --disable-programs \
    --disable-doc \
    --disable-debug \
    --disable-avfilter \
    --disable-sdl2 \
    --disable-xlib \
    --disable-libxcb \
    --disable-lzma \
    --disable-vulkan \
    --disable-coreimage \
    --disable-appkit \
    --disable-metal \
    --enable-videotoolbox \
    --enable-audiotoolbox \
    --enable-avfoundation \
    --enable-libsnappy \
    --extra-cflags="-mmacosx-version-min=$target -I$deps/include" \
    --extra-ldflags="-mmacosx-version-min=$target -L$deps/lib"
make -j"$jobs"
make install
cp COPYING.LGPLv2.1 "$prefix/LICENSE.txt"
grep -q "LESSER GENERAL PUBLIC" "$prefix/LICENSE.txt"
for library in "$prefix"/lib/lib*.dylib; do
    if [ ! -L "$library" ]; then
        otool -L "$library" | tail -n +2 | awk '{print $1}' | while read -r dependency; do
            case "$dependency" in
                @loader_path/*|/usr/lib/*|/System/*) ;;
                *) echo "$library depends on $dependency, which is not part of macOS" >&2; exit 1 ;;
            esac
        done
    fi
done
rm -rf "$work"
