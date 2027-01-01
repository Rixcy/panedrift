#!/bin/bash
set -euo pipefail
src="$(dirname "$0")"
out="$src/../../build/mac"
app="$out/Panedrift.app"
contents="$app/Contents"
icons="$out/Panedrift.iconset"
mkdir -p "$icons" "$contents/MacOS" "$contents/Resources"

xcrun clang++ -arch arm64 -arch x86_64 -mmacosx-version-min=13.0 -std=c++17 -fobjc-arc \
  -Wall -Wextra -Os -framework AppKit -framework Carbon -framework ApplicationServices \
  "$src"/*.mm -o "$contents/MacOS/Panedrift"
cp "$src/Info.plist" "$contents/Info.plist"
cp "$src/../assets/mark.png" "$src/../assets/valley.jpg" "$contents/Resources/"
for size in 16 32 128 256 512; do
  sips -Z "$size" "$src/../assets/panedrift.png" --out "$icons/icon_${size}x${size}.png" >/dev/null
  sips -Z "$((2*size))" "$src/../assets/panedrift.png" --out "$icons/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "$icons" -o "$contents/Resources/Panedrift.icns"
if [[ -n ${SIGN_IDENTITY:-} ]]; then
  codesign --force --timestamp --options runtime --sign "$SIGN_IDENTITY" "$app"
else
  codesign --force --sign - "$app"
fi
codesign --verify --strict "$app"
ditto -c -k --keepParent "$app" "$out/Panedrift-mac.zip"
