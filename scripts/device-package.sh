#!/bin/sh
# After device-build.sh: packs RetroArch, the fonts and the installer as build/device/retroarch-minui.zip
. "$(dirname "$0")/common.sh"
bin=$BUILD/device/out/retroarch
[ -x "$bin" ] || die "$bin is not built, run scripts/device-build.sh"
package=$BUILD/device/package
rm -rf "$package" "$BUILD/device/retroarch-minui.zip"
mkdir -p "$package/Roms/ports"
cp -r "$ROOT/paperplane/ports/." "$package/Roms/ports/"
d=$package/Roms/ports/retroarch-minui
mkdir -p "$d/assets/minui" "$d/assets/xmb/monochrome"
cp "$bin" "$d/"
cp "$ROOT/assets/minui/BPreplayBold.ttf" "$ROOT/assets/minui/OFL-BPreplay.txt" "$d/assets/minui/"
cp "$ASSETS/xmb/monochrome/font.ttf" "$d/assets/xmb/monochrome/"
cp "$ROOT/LICENSE" "$d/LICENSE.txt"
cp "$ROOT/paperplane/SOURCES.txt" "$d/"
(cd "$d" && find retroarch assets -type f | LC_ALL=C sort | xargs sha256sum >files.sha256)
(cd "$package" && zip -qrX ../retroarch-minui.zip Roms)
unzip -l "$BUILD/device/retroarch-minui.zip"
