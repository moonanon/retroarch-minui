#!/bin/sh
# Fetches RetroArch at the pinned commit into build/retroarch, and XMB's font, the driver's second one, into build/assets.
. "$(dirname "$0")/common.sh"
font=$ASSETS/xmb/monochrome/font.ttf
if ! echo "d3cb714e4202e783236b955653f7369c0fa38e098b11c31775e7c1c3ea5e0730  $font" | sha256sum -c --status 2>/dev/null; then
	mkdir -p "$(dirname "$font")"
	curl -sSfL -o "$font" "https://raw.githubusercontent.com/libretro/retroarch-assets/$ASSETS_COMMIT/xmb/monochrome/font.ttf"
fi
[ -e "$ASSETS/minui" ] || ln -s "$ROOT/assets/minui" "$ASSETS/minui"
src=$BUILD/retroarch
if [ "$(git -C "$src" rev-parse --verify -q HEAD 2>/dev/null)" = "$RA_COMMIT" ] && [ -d "$src/.git" ]; then
	exit 0
fi
mkdir -p "$src"
[ -d "$src/.git" ] || git init -q "$src"
git -C "$src" fetch -q --depth 1 "$RA_URL" "$RA_COMMIT"
git -C "$src" -c advice.detachedHead=false checkout -q "$RA_COMMIT"
