#!/usr/bin/env bash
set -euo pipefail

if [ $# -lt 6 ]; then
    echo "usage: $0 <arm64 program> <x86_64 program> <arm64 ffmpeg prefix> <x86_64 ffmpeg prefix> <build number> <output folder>" >&2
    exit 2
fi

arm_binary="$1"
intel_binary="$2"
arm_ffmpeg="$3"
intel_ffmpeg="$4"
build="$5"
out="$6"
root="$(cd "$(dirname "$0")/.." && pwd)"
version="$(sed -n 's/^project(NyrexVJ VERSION \([0-9][0-9.]*\).*/\1/p' "$root/CMakeLists.txt" | head -n 1)"
stage="$(mktemp -d)"
app="$stage/NyrexVJ.app"

mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" "$app/Contents/Frameworks" "$out"
out="$(cd "$out" && pwd)"
lipo -create "$arm_binary" "$intel_binary" -output "$app/Contents/MacOS/NyrexVJ"
chmod 755 "$app/Contents/MacOS/NyrexVJ"
lipo -info "$app/Contents/MacOS/NyrexVJ"

for library in "$arm_ffmpeg"/lib/lib*.dylib; do
    name="$(basename "$library")"
    if [[ ! "$name" =~ ^lib[a-z]+\.[0-9]+\.dylib$ ]]; then
        continue
    fi
    if [ ! -e "$intel_ffmpeg/lib/$name" ]; then
        echo "$name is missing in the x86_64 FFmpeg build" >&2
        exit 1
    fi
    lipo -create "$library" "$intel_ffmpeg/lib/$name" -output "$app/Contents/Frameworks/$name"
done
cp "$arm_ffmpeg/LICENSE.txt" "$app/Contents/Frameworks/FFmpeg-LICENSE.txt"
ls "$app/Contents/Frameworks"

sed -e "s/@VERSION@/$version/g" -e "s/@BUILD@/$build/g" "$root/resources/macos/Info.plist.in" > "$app/Contents/Info.plist"
plutil -lint "$app/Contents/Info.plist"
cp "$root/resources/macos/nyrexvj.icns" "$app/Contents/Resources/nyrexvj.icns"
cp "$root/LICENSE" "$root/README.md" "$root/README.de.md" "$root/CHANGELOG.md" "$root/CHANGELOG.de.md" "$root/THIRD_PARTY_LICENSES.md" "$root/docs/DEPENDENCIES.md" "$app/Contents/Resources/"
cp -R "$root/integrations/mixxx" "$app/Contents/Resources/Mixxx"

identity="${MACOS_SIGN_IDENTITY:--}"
if [ "$identity" = "-" ]; then
    codesign --force --deep --sign - "$app"
else
    codesign --force --deep --options runtime --timestamp --sign "$identity" "$app"
fi
codesign --verify --deep --strict --verbose=2 "$app"

(cd "$stage" && ditto -c -k --sequesterRsrc --keepParent NyrexVJ.app "$out/NyrexVJ-macos.zip")
(cd "$out" && shasum -a 256 NyrexVJ-macos.zip > SHA256SUMS-macos.txt)
cat "$out/SHA256SUMS-macos.txt"
rm -rf "$stage"
