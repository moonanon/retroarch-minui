#!/bin/sh
# After desktop-build.sh: packs a download: desktop-package.sh linux|windows
#   linux     build/retroarch-minui-linux-x86_64.tar.gz
#   windows   build/retroarch-minui-windows-x86_64.zip
. "$(dirname "$0")/common.sh"
system=${1:-}
case $system in
linux)   bin=retroarch name=retroarch font=otf strip="strip -s" ;;
windows) bin=retroarch.exe name=retroarch-minui.exe font=ttf strip="x86_64-w64-mingw32-strip -s" ;;
*)       die "linux or windows?" ;;
esac
[ -f "$BUILD/$system/$bin" ] || die "not built, run scripts/desktop-build.sh $system"
top=$BUILD/package-$system
d=$top/retroarch-minui
rm -rf "$top"
mkdir -p "$d/assets/minui" "$d/assets/xmb/monochrome" "$d/assets/ozone"
docker run --rm --user "$(id -u):$(id -g)" --network none -v "$BUILD/$system:/in:ro" -v "$d:/out" retroarch-minui-desktop \
	$strip -o "/out/$name" "/in/$bin"
cp "$ROOT/assets/minui/BPreplayBold.$font" "$ROOT/assets/minui/OFL-BPreplay.txt" "$d/assets/minui/"
cp "$ASSETS/xmb/monochrome/font.ttf" "$d/assets/xmb/monochrome/"
# RetroArch's own messages use these two names, with any menu.
cp "$ROOT/assets/minui/BPreplayBold.ttf" "$d/assets/ozone/regular.ttf"
cp "$ROOT/assets/minui/BPreplayBold.ttf" "$d/assets/ozone/bold.ttf"
cp "$ROOT/LICENSE" "$d/LICENSE.txt"
cp "$ROOT/desktop/SOURCES.txt" "$d/"
if [ "$system" = linux ]; then
	cp "$ROOT/desktop/retroarch-minui" "$d/"
	out=$BUILD/retroarch-minui-linux-x86_64.tar.gz
	tar czf "$out" --owner=0 --group=0 -C "$top" retroarch-minui
else
	out=$BUILD/retroarch-minui-windows-x86_64.zip
	rm -f "$out"
	(cd "$top" && zip -qrX "$out" retroarch-minui)
fi
ls -l "$out"
